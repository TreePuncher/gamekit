#include "EditorUSDImport.hpp"

#include <boost/core/enable_if.hpp>
#include <filesystem>

#undef emit

#include <pxr/base/tf/type.h>
#include <pxr/base/tf/debug.h>
#include <pxr/base/tf/diagnosticbase.h>
#include "pxr/base/tf/envSetting.h"
#include <pxr/base/plug/registry.h>

#include <pxr/usd/ar/asset.h>
#include <pxr/usd/ar/defineResolver.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/base/plug/plugin.h>

#include <pxr/usd/usdgeom/metrics.h>
#include <pxr/usd/usdGeom/xformCommonAPI.h>
#include <pxr/usd/usdgeom/primvar.h>
#include <pxr/usd/usdgeom/primvarsAPI.h>

#include <pxr/usd/usdSkel/skeleton.h>

#include <print>
#include <tuple>

#include "EditorProject.hpp"
#include "EditorMeshResource.hpp"
#include "EditorSceneEntityComponents.hpp"
#include "EditorSceneResource.hpp"

#include "EditorUSDParserInterface.hpp"

#include <MathUtilities.hpp>
#include <fmt/printf.h>
#include <fmt/format.h>
#include <ThreadUtilities.hpp>


#include "ui_EditorImportSceneDialog.h"
#include <QtWidgets/QComboBox.h>

#include "EditorMeshResource.hpp"
#include "EditorMeshResourceViewer.hpp"
#include "EditorResourcePickerDialog.hpp"


/************************************************************************************************/


enum class EImportAction : uint32_t {
	Import,
	Update,
	Ignore
};

/************************************************************************************************/


template <> struct fmt::formatter<FlexKit::float4x4> {

	constexpr auto parse(format_parse_context& ctx)
		-> format_parse_context::iterator
	{
		return ctx.begin();
	}

	auto format(const FlexKit::float4x4& m, format_context& ctx) const
		->format_context::iterator
	{
		return fmt::format_to(ctx.out(),
			"|[ {:f}, {:f}, {:f}, {:f} ]|\n"
			"|[ {:f}, {:f}, {:f}, {:f} ]|\n"
			"|[ {:f}, {:f}, {:f}, {:f} ]|\n"
			"|[ {:f}, {:f}, {:f}, {:f} ]|",
			m(0, 0), m(0, 1), m(0, 2), m(0, 3),
			m(1, 0), m(1, 1), m(1, 2), m(1, 3),
			m(2, 0), m(2, 1), m(2, 2), m(2, 3),
			m(3, 0), m(3, 1), m(3, 2), m(3, 3)
		);
	}
};

FlexKit::float4x4 PXRmatrix2Float4x4(const pxr::GfMatrix4d& rhs)
{
	FlexKit::float4x4 out;

	for (int i = 0; i < rhs.numRows; i++)
	{
		auto r0 = rhs.GetRow(i);
		out(i, 0) = r0[0];
		out(i, 1) = r0[1];
		out(i, 2) = r0[2];
		out(i, 3) = r0[3];
	}

	return out;
}

pxr::GfMatrix4d Float4x42PXRmatrix(const FlexKit::float4x4& rhs)
{
	pxr::GfMatrix4d out;

	for (int i = 0; i < rhs.RowCount(); i++)
	{
		pxr::GfVec4d row;
		row[0] = rhs(i, 0);
		row[1] = rhs(i, 0);
		row[2] = rhs(i, 0);
		row[3] = rhs(i, 0);

		out.SetRow(i, row);
	}

	return out;
}


/************************************************************************************************/


PrimitiveParserInterface_* GetPrimitiveParser(const std::string& name)
{
	if (auto res = PrimitiveParserInterface_::parsers.find(name); res != PrimitiveParserInterface_::parsers.end())
		return res->second;
	else
		return nullptr;
}


/************************************************************************************************/


struct USDParseContext
{
	USDParseContext(
		EditorProject&			IN_project,
		const std::string&		IN_filePath,
		FlexKit::ThreadManager&	IN_threads) :
			project		{ IN_project },
			threads		{ IN_threads },
			pendingWork	{ IN_threads },
			filePath	{ IN_filePath } {}

	std::vector<FlexKit::SceneObject> scenes;
	FlexKit::ThreadManager& threads;
	FlexKit::WorkBarrier	pendingWork;
	EditorProject&			project;
	std::string				filePath;

	struct ResourceImportTask
	{
		std::string		path;
		EImportAction	task;
	};

	std::vector<ResourceImportTask> modelsToImport;

	bool enableLoadingMeshes = true;

	void AddMeshLoadTask(std::string path)
	{
		if (enableLoadingMeshes)
		{
			modelsToImport.emplace_back(path, EImportAction::Import);
		}
	}

	void AddTask(std::function<void (FlexKit::iAllocator& allocator)> task)
	{
		auto& workItem = FlexKit::CreateWorkItem(task);
		pendingWork.AddWork(workItem);
		PushToLocalQueue(workItem);
	}
};


/************************************************************************************************/


struct USDMeshSource : public FlexKit::Serializable<USDMeshSource, FlexKit::IMeshResourceSource, GetCRCGUID(USDMeshSource)>
{
	virtual ~USDMeshSource() {}

	[[nodiscard]] virtual uint64_t GetTimeStamp() const override
	{
		return 0;
	}

	virtual void NotifyOnChange(std::function<void (FlexKit::IResourceSource&)> fn) noexcept override
	{
	}

	[[nodiscard]] virtual std::vector<FlexKit::MeshDesc> GetLODS() const noexcept
	{
		if (auto usdStage = pxr::UsdStage::Open(sourceUSDFile); usdStage)
		{
			pxr::TfToken upAxis = pxr::UsdGeomGetStageUpAxis(usdStage);
			float4x4 axisConversion = float4x4::Identity();

			if (upAxis == "Z")
				axisConversion = float4x4{
                    1.0f, 0.0f, 0.0f, 0.0f, 
				    0.0f, 0.0f, 1.0f, 0.0f, 
                    0.0f, -1.0f, 0.0f, 0.0f, 
                    0.0f, 0.0f, 0.0f, 1.0f };

			std::print("Loading Geom Primitive{}\n", assetPath);

			pxr::UsdPrim prim = usdStage->GetPrimAtPath(pxr::SdfPath{ assetPath });

			auto&& attributes = prim.GetAttributes();
			for (auto& attribute : attributes)
				fmt::print("\t{} : {}\n", attribute.GetName().GetString(), attribute.GetTypeName().GetCPPTypeName());

			pxr::UsdGeomPrimvarsAPI primvarsApi{ prim };

			auto pointsAttrib			= prim.GetAttribute(pxr::TfToken{ "points" });
			auto UVMapAttrib			= primvarsApi.GetPrimvar(pxr::TfToken{"primvars:UVMap"});
			auto normalsAttrib			= prim.GetAttribute(pxr::TfToken{ "normals" });
			auto faceVertexCountsAttrib	= prim.GetAttribute(pxr::TfToken{ "faceVertexCounts" });
			auto faceIndicesAttrib		= prim.GetAttribute(pxr::TfToken{ "faceVertexIndices" });
			auto normalInterpolation	= UVMapAttrib.GetInterpolation().GetString();

			pxr::VtArray<pxr::GfVec3f>	points;
			pxr::VtArray<pxr::GfVec2f>	UVMaps;
			pxr::VtArray<pxr::GfVec3f>	normals;
			pxr::VtArray<int>			faceSizes;
			pxr::VtArray<int>			faceIndexes;

			pointsAttrib.Get(&points);
			UVMapAttrib.Get(&UVMaps);
			normalsAttrib.Get(&normals);
			faceVertexCountsAttrib.Get(&faceSizes);
			faceIndicesAttrib.Get(&faceIndexes);

			typedef uint32_t (*getPrimvarIndex)(pxr::VtArray<int>&, uint32_t, uint32_t);

			auto GetPrimVarIndex = [&]() -> getPrimvarIndex {
				if (normalInterpolation == "constant")
				{
					return [](pxr::VtArray<int>& indices, uint32_t vertexIdx, uint32_t faceIdx) -> uint32_t{
						return faceIdx;
					};
				}
				else {
					return [](pxr::VtArray<int>& indices, uint32_t vertexIdx, uint32_t faceIdx) -> uint32_t {
						return faceIdx;
					};
				}
			}();

			std::vector<FlexKit::MeshDesc> lods;

			FlexKit::AABB aabb;
			for (auto& p : points) 
				aabb += axisConversion * float4{ p[0], p[1], p[2], 1.0f };

			FlexKit::MeshDesc mesh{ .tokens{ FlexKit::SystemAllocator }};

			mesh.faceCount = (uint32_t)faceIndexes.size();

			for (auto& p : points)
				mesh.tokens.emplace_back(FlexKit::PointToken{ .xyz = axisConversion * float4{ p[0], p[1], p[2], 1.0f }});

			for (auto& uv : UVMaps)
				mesh.tokens.emplace_back(FlexKit::TextureCoordinateToken{  .UV{ uv[0], uv[1] }, .index = 0 });

			for (auto& n : normals)
				mesh.tokens.emplace_back(FlexKit::NormalToken{ .normal = axisConversion * float4{ n[0], n[1], n[2], 0.0f }});

			uint32_t indexCounter = 0;
			for (auto&& [faceIdx, f] : std::ranges::views::enumerate(faceSizes))
			{
				FlexKit::FaceToken faceToken;

				for (uint32_t cIndex = 0; cIndex < f; cIndex++) {
					FlexKit::VertexIndexList index;

					index.push_back(
						FlexKit::VertexField{
							.idx	= (uint32_t)faceIndexes[indexCounter],
							.type	= FlexKit::VertexField::Point
					});

					if (!normals.empty())
						index.push_back(
							FlexKit::VertexField{
								.idx	= GetPrimVarIndex(faceIndexes, indexCounter, faceIdx),
								.type	= FlexKit::VertexField::Normal
						});

					if (!UVMaps.empty())
						index.push_back(
							FlexKit::VertexField{
								.idx	= (uint32_t)faceIndexes[indexCounter],
								.type	= FlexKit::VertexField::TextureCoordinate
						});

					mesh.tokens.emplace_back(FlexKit::VertexToken{index});
					faceToken.vertexIds.push_back((uint32_t)faceIndexes[indexCounter]);
					indexCounter++;
				}

				mesh.tokens.emplace_back(faceToken);
			}

			lods.push_back(mesh);
			return lods;
		}
		else
			return {};
	}

	void Serialize(auto& archive)
	{
		archive& sourceUSDFile;
		archive& assetPath;
		archive& assetDate;
	}

	std::string	sourceUSDFile;
	std::string	assetPath;
	uint64_t	assetDate;
};


struct MeshParser : PrimitiveParserInterface<MeshParser>
{
	~MeshParser() override = default;

	void ParseObject(USDParseContext& ctx, pxr::UsdPrim& primitive) final
	{
		auto& path = primitive.GetPath().GetString();
		fmt::print("Mesh Found: {}\nAttributes:\n", primitive.GetName().GetString());

		auto meshSource		= std::make_shared<USDMeshSource>();
		auto meshResource	= std::make_shared<FlexKit::EditorMeshResource>();

		meshSource->assetDate 		= std::chrono::system_clock::now().time_since_epoch().count();
		meshSource->assetPath 		= path;
		meshSource->sourceUSDFile	= ctx.filePath;

		meshResource->SetResourceID(path);
		meshResource->meshSource = meshSource;
		meshResource->SetResourceGUID(rand());
		ctx.project.AddResource(std::static_pointer_cast<FlexKit::iResource>(meshResource));
	}

	const char* GetTypeName() const final
	{
		return "Mesh";
	}
};


/************************************************************************************************/


EditorUSDImporter::EditorUSDImporter(EditorProject& IN_project, class FlexKit::ThreadManager& IN_threads) :
	project{ IN_project },
	threads{ IN_threads }
{
	auto& plugRegistry	= pxr::PlugRegistry::GetInstance();
	const std::string pluginLocation = std::filesystem::current_path().string() + R"(\usd\plugInfo.json)";
	plugRegistry.RegisterPlugins(pluginLocation);

#define _DEBUGPIXPLUGS 0

#ifdef _DEBUGPIXPLUGS
	auto plugs = plugRegistry.GetAllPlugins();
	for (const pxr::PlugPluginPtr& p : plugs)
	{
	    auto name = p->GetName();
		std::print("{}\n", name);
	}
#endif
}


/************************************************************************************************/


struct ImportOptions
{
	bool importAnimations	= true;
	bool importDeformers	= true;
	bool importMeshes		= true;
	bool importMaterials	= true;
	bool importScenes		= true;
	bool importTextures		= true;
};


/************************************************************************************************/


class EditorUSDImportDialog : public QDialog
{
public:
	EditorUSDImportDialog(std::string IN_fileDir, EditorProject& IN_project, FlexKit::ThreadManager& IN_threads) :
		fileDir	{ std::move(IN_fileDir) },
		project	{ IN_project },
		threads { IN_threads }
	{
		ui.setupUi(this);
		ui.importButton->setEnabled(false);

		setAttribute(Qt::WA_DeleteOnClose, true);

		connect(ui.cancelButton, &QPushButton::clicked, this, &EditorUSDImportDialog::close);
		connect(ui.importButton, &QPushButton::clicked, this, &EditorUSDImportDialog::OnImport);

		pxr::TfErrorMark errors;

		if (usdStage = pxr::UsdStage::Open(fileDir); usdStage)
		{
			std::vector<std::string>			resourcePaths;
			std::map<std::string, std::string>	prototypeMap;

			fmt::print("Printing Prototypes : \n");
			for (auto& protoType : usdStage->GetPrototypes())
			{
				fmt::print("ProtoType Name: {}\n", protoType.GetName().GetString());
				fmt::print("Path: {}\n", protoType.GetChildren().front().GetPath().GetString());
			}

			for (auto&& child : usdStage->GetPseudoRoot().GetChildren())
			{
				auto FindAssetInfo = [](this auto& self, const pxr::UsdPrim& prim) -> pxr::VtDictionary
					{
						if (!prim.IsValid())
							return {};

						auto assetInfo = prim.GetAssetInfo();
						if (assetInfo.size() == 0)
							return self(prim.GetParent());
						else
							return assetInfo;
					};


				auto GetInstanceLocalPath = [](this auto& self, const pxr::UsdPrim& prim) -> std::string
					{
						if (prim.GetParent().GetParent().IsInPrototype())
							return self(prim.GetParent()) + "/" + prim.GetName().GetString();
						else
							return "";
					};


				auto processChild = [&](this auto& self,  auto&& prim) -> void
					{
						const auto name = prim.GetName();
						fmt::print("Name: {}, type: {}\n", name.GetString(), prim.GetTypeName().GetString());
						fmt::print("Path {}\n", prim.GetPath().GetString());
						fmt::print("Asset Info: \nCount: {}\n", prim.GetAssetInfo().size());

						if (prim.IsInstanceProxy())
							fmt::print("Is Instance Proxy\n");

						pxr::VtDictionary dictionary = prim.GetAssetInfo();
						for (auto&& [first, second] : dictionary)
						{
							fmt::print("[{}, {}]", second.GetType().GetTypeName(), first);
							if (second.GetTypeName() == "string")
								fmt::print(":= {}\n", second.Get<std::string>());
							else if (second.GetTypeName() == "SdfAssetPath")
								fmt::print(":= {}\n", second.Get<pxr::SdfAssetPath>().GetAssetPath());
							else
								fmt::print("\n");
						}

						fmt::print("Relations: {}\n", prim.GetRelationships().size());
						for (pxr::UsdRelationship& relationship : prim.GetRelationships())
							fmt::print("path: {}\n", relationship.GetPath().GetString());

						if (prim.GetTypeName() == "Mesh")
						{
							pxr::UsdPrim p = prim;

							for (auto& scheme : p.GetAppliedSchemas())
								fmt::print("Scheme: {}", scheme.GetString());

							if (prim.IsInstanceProxy())
							{
								pxr::UsdPrim instancePrototype	= prim.GetPrimInPrototype();
								if (instancePrototype.IsValid())
								{
									const std::string path			= instancePrototype.GetPath().GetAsString();
									const std::string prototypeName = instancePrototype.GetName().GetString();

									pxr::VtDictionary assetInfo = FindAssetInfo(prim);

									fmt::print("Prototype Found: {}\n", prototypeName);
									if (auto res = assetInfo.find("identifier"); res != assetInfo.end())
									{
										auto&& [first, second] = *res;
										auto path = second.Get<pxr::SdfAssetPath>().GetAssetPath();

										auto instancePath = "@." + path + "@<" + GetInstanceLocalPath(instancePrototype) + ">";
										resourcePaths.emplace_back(instancePath);
									}

									if (auto res = std::ranges::find(resourcePaths, instancePrototype.GetName().GetString()); res == resourcePaths.end())
										resourcePaths.emplace_back(prototypeName);
								}
							}
							else
							{
								fmt::print("Adding Mesh Path to work list: {}\n", prim.GetPath().GetString());
								resourcePaths.emplace_back(prim.GetPath().GetString());
							}
						}
						else
						{
							fmt::print("Primitive type: {}\n", prim.GetTypeName().GetString());
						}

						if (!prim.IsInPrototype())
							for (auto&& childPrim : prim.GetFilteredChildren(pxr::UsdTraverseInstanceProxies()))
								self(childPrim);
					};

					processChild(child);
			}

			//if(auto parent = prim.GetParent(); parent.IsValid())
			//	fmt::print("Parent: {}\n", parent.GetName().GetString());
			//
			//std::string typeName = prim.GetTypeName().GetString();
			//if (auto parser = GetPrimitiveParser(typeName); parser)
			//	parser->ParseObject(context, prim);
			//else
			//{
			//	if (prim.GetAttributes().size())
			//	{
			//		fmt::print("No parser found, dumping attributes!\n");
			//		fmt::print("Primitive Attributes:\n");
			//
			//		for (auto&& attribute : prim.GetAttributes())
			//			fmt::print("\tattribute: {}, type: {}\n", attribute.GetName().GetString(), attribute.GetTypeName().GetCPPTypeName());
			//	}
			//}

			std::ranges::sort(resourcePaths);
			auto [first, last] = std::ranges::unique(resourcePaths);
			resourcePaths.erase(first, last);

			ui.resourceImportList->setRowCount(resourcePaths.size());

			for (auto&& [idx, path] : enumerate(resourcePaths))
			{
				QTableWidgetItem*	newItem = new QTableWidgetItem{ QString{ path.c_str() } };
				QComboBox*			comboBox = new QComboBox{};

				comboBox->addItems({ "Import", "Update", "Ignore" });
				comboBox->setCurrentIndex(0);

				ui.resourceImportList->setCellWidget(idx, 0, comboBox);
				ui.resourceImportList->setItem(idx, 1, newItem);
			}

			ui.importButton->setEnabled(true);
		}
		else
		{
			if (!errors.IsClean())
			{
				for (pxr::TfError const& error : errors)
				{
					std::print("{}\n", error.GetDiagnosticCodeAsString());
				}
			}

			close();
			return;
		}

		show();
	}


	void OnImport()
	{
		hide();

		ImportOptions options;
		options.importAnimations	= ui.importAnimations->isChecked();
		options.importDeformers		= ui.importDeformers->isChecked();
		options.importMaterials		= ui.importMaterials->isChecked();
		options.importMeshes		= ui.importMeshes->isChecked();
		options.importScenes		= ui.importScenes->isChecked();
		options.importTextures		= ui.importTextures->isChecked();

		EditorTask_ptr task = std::make_shared<EditorTask>();
		task->SetDescription("Loading USD file");
		task->SetName("import");

		PostTask([task, this, options](auto& threadLocalAllocator, auto thisTask) mutable
			{
				USDParseContext context{ project, fileDir, threads };
				FlexKit::WorkBarrier barrier{ threads };

				int32_t rows = ui.resourceImportList->rowCount();
				for (int32_t i = 0; i < rows; i++) {
					QComboBox*			importAction = static_cast<QComboBox*>(ui.resourceImportList->cellWidget(i, 0));
					QTableWidgetItem*	resourcePathItem = static_cast<QTableWidgetItem*>(ui.resourceImportList->item(i, 1));


					const EImportAction action = (EImportAction)importAction->currentIndex();
					const std::string resourceString = resourcePathItem->data(0).toString().toStdString();

					pxr::UsdPrim prim = usdStage->GetPrimAtPath(pxr::SdfPath{ resourceString });
					auto typeName = prim.GetTypeName();

					MeshParser meshParser;
					meshParser.ParseObject(context, prim);
				}

				barrier.Wait();
				close();
			});
	}

	std::string				fileDir;
	EditorProject&			project;
	FlexKit::ThreadManager& threads;
	pxr::UsdStageRefPtr		usdStage;
	Ui_ImportglTFDialog		ui;
};


/************************************************************************************************/


bool EditorUSDImporter::Import(const std::string& fileDir)
{
	pxr::TfType type = pxr::TfType::Find<pxr::ArResolver>();
	auto name = type.GetTypeName();

	if (!pxr::UsdStage::IsSupportedFile(fileDir))
		return false;

	new EditorUSDImportDialog{ fileDir, project, threads };

	return true;
}


/**********************************************************************

Copyright (c) 2019-2024 Robert May

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**********************************************************************/
