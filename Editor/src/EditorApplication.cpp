#include "PCH.hpp"
#include "angelscript.h"
#include "EditorApplication.hpp"
#include "EditorColliderComponent.hpp"
#include "EditorGameplayComponents.hpp"
#include "EditorMeshResourceViewer.hpp"
#include "EditorTextureResources.hpp"
#include "EditorTextureImporter.hpp"
#include "EditorTaskManager.hpp"
#include "EditorGLTFImport.hpp"
#include "EditorUSDImport.hpp"
#include "EditorInspectors.hpp"

#include <stb_image_write.h>
#include <filesystem>
#include <QKeySequence>
#include <TextureUtilities.hpp>
#include <dxBackend.hpp>
#include <QStyleFactory>


/************************************************************************************************/
// Forward Declarations

using namespace std::chrono_literals;
using namespace FlexKit;

void ReleaseUndoStack();


/************************************************************************************************/


class GameResExporter : public iEditorExporter
{
public:
	GameResExporter(EditorProject& IN_project) :
		project{ IN_project }{}

	bool Export(const std::string& fileDir, const FlexKit::ResourceList& resourceList) override
	{
		return FlexKit::ExportGameRes(fileDir, resourceList);
	}

	std::string GetFileTypeName() override
	{
		return "gameresource";
	}

	std::string GetFileExt() override
	{
		return "gameres";
	}

	EditorProject& project;
};


/************************************************************************************************/


struct SceneReference
{
	std::shared_ptr<ViewportScene>	scene;
	std::atomic_int					ref_count = 1;

	static void Register(asIScriptEngine* engine);

	static SceneReference*  Factory();

	static void AddRef  (SceneReference*);
	static void Release (SceneReference*);

	static bool IsValid(SceneReference rhs);
	static bool RayCast(float x, float y, float z, SceneReference scene);
};


/************************************************************************************************/


class EditorProjectScriptConnector
{
public:
	EditorProjectScriptConnector(EditorViewport* viewport, SelectionContext& ctx, EditorProject& project);

	void Register(EditorScriptEngine& engine);

	EditorProject&      project;
	SelectionContext&   ctx;
	EditorViewport*     viewport = nullptr;

private:

	int GetResourceCount()
	{
		return project.resources.size();
	}


	void			CreateTexture2DResource (FlexKit::TextureBuffer* buffer, uint32_t resourceID, std::string* resourceName, std::string* format);


	SceneReference* GetEditorScene()
	{
		auto&& scene = viewport->GetScene();

		auto ref    = SceneReference::Factory();
		ref->scene  = scene;

		return ref;
	}
};


/************************************************************************************************/


struct TextureResourceViewer : public IResourceViewer
{
	TextureResourceViewer(EditorRenderer& IN_renderer, QWidget* parent_widget) :
		IResourceViewer	{ TextureResourceTypeID	},
		renderer		{ IN_renderer			},
		parent			{ parent_widget			} {}


	virtual ~TextureResourceViewer() {}

	EditorRenderer&		renderer;
	QWidget*			parent;

	void operator () (FlexKit::Resource_ptr resource) override
	{
		auto textureResource	= std::static_pointer_cast<FlexKit::TextureResource>(resource);
		textureResource->MakeLoaded();

		void* textureBuffer		= textureResource->MIPlevels[0].buffer;
		const auto WH			= textureResource->WH;

		FlexKit::TextureBuffer  uploadBuffer{ WH, (std::byte*)textureBuffer, textureResource->MIPlevels[0].bufferSize, 16, nullptr };

		auto& renderSystem	= renderer.framework.GetRenderSystem();
		auto queue			= renderSystem.GetImmediateCopyQueue();
		auto texture		= FlexKit::MoveTextureBufferToVRAM(renderSystem, queue, &uploadBuffer, FlexKit::DeviceFormat::R32G32B32A32_FLOAT);

		auto docklet		= new QDockWidget{ parent };
		auto textureViewer	= new TextureViewer(renderer, parent, texture);

		docklet->setWidget(textureViewer);
		docklet->setFloating(true);
		docklet->show();
	}
};


/************************************************************************************************/


struct SceneResourceViewer : public IResourceViewer
{
	SceneResourceViewer(EditorRenderer& IN_renderer, EditorProject& IN_project, EditorMainWindow& IN_mainWindow) :
		IResourceViewer	{ SceneResourceTypeID	},
		project			{ IN_project			},
		renderer		{ IN_renderer			},
		mainWindow		{ IN_mainWindow			} {}

	void operator () (FlexKit::Resource_ptr resource) override
	{
		if (auto res = std::ranges::find_if(project.scenes, [&](auto res) { return res->resource == resource; });  res != std::end(project.scenes))
			mainWindow.Get3DView().SetScene(*res, project);
	}

	EditorProject&		project;
	EditorRenderer&		renderer;
	EditorMainWindow&	mainWindow;
};


/************************************************************************************************/


inline FlexKit::EngineMemory memory = CreateEngineMemory();

EditorApplication::EditorApplication(QApplication& IN_qtApp, const EditorOptions& ops) :
	qtApp				{ IN_qtApp },
	fkApplication		{
		&memory,
		{	.GPUdebugMode	= ops.enableAPIDebugging,
			.GPUValidation	= ops.enableAPIDebugging,
			.GPUSyncQueues	= ops.enableAPIDebugging, 
		.CreateRenderSystem = CreateDX } },

	editorRenderer		{ fkApplication.PushState<EditorRenderer>(fkApplication, IN_qtApp) },

	mainWindow			{ editorRenderer, *scripts, project, qtApp	},
	scripts				{ std::make_unique<EditorScriptEngine>()	},
	
    gltfImporter		{ std::make_unique<::EditorGLTFImporter>(project, fkApplication.GetCore().Threads) },
	usdImporter			{ std::make_unique<::EditorUSDImporter>(project, fkApplication.GetCore().Threads) },
	textureImporter		{ std::make_unique<EditorTextureImporter>(project, editorRenderer) },

	gameResExporter		{ std::make_unique<GameResExporter>( project ) },
	projectConnector	{ std::make_unique<EditorProjectScriptConnector>(&mainWindow.Get3DView(), mainWindow.GetSelectionCtx(), project) },
	settings			{ "MonotoneZombie", "Flex" },
	components			{ project },

	taskManager			{ std::make_unique<EditorTaskManager>(fkApplication.GetCore().Threads) }
{
	QApplication::setApplicationName("Flex");
	QApplication::setOrganizationName("MonotoneZombie");

	project.onHeaderAdded.Connect(components.onHeaderAdded);

	if (!ops.skipPrevious)
	{
		auto previousProj = settings.value("project_directory", QDir::currentPath()).toString().toStdString();

		if (std::filesystem::exists(previousProj)) //previousPath != std::filesystem::current_path()
		{
			currentProjectFile = previousProj;
			project.LoadProject(previousProj);
			currentProject = &project;
		}
	}

	// Handle default project location
	if(currentProject == nullptr)
	{
		auto currentPath = std::filesystem::current_path().string();

		if (auto defaultProject = currentPath + "/project/flex.proj";  std::filesystem::exists(defaultProject))
		{
			currentProjectFile = defaultProject;
			project.LoadProject(defaultProject);
		}
		else 
		{
			currentProjectFile = currentPath + "/project/flex.proj";// Create a new project directory
			project.CreateProjectFileStructure(currentPath + "/project");
		}

		settings.setValue("project_directory", QVariant{ QString::fromStdString(currentProjectFile) });
		currentProject = &project;
	}

	SceneBrushEditorComponent::Register(project, mainWindow.Get3DView());

	RegisterCSGInspector(mainWindow.Get3DView());
	RegisterRigidBodyInspector(mainWindow.Get3DView(), project);
	RegisterColliderInspector(mainWindow.Get3DView(), project);
	RegisterPortalComponent(project);

	qApp->setStyle(QStyleFactory::create("fusion"));

	mainWindow.AddFileAction(
		"New Project",
		[&]()
		{
			const auto saveText			= std::string{ "Create Project" };
			const auto fileMenuText		= std::string{ "Files (*.proj)" };
			const auto fileDir			= QFileDialog::getExistingDirectory(nullptr, saveText.c_str(), settings.value("project_directory").toString());

			auto newProjectFileDirectory = fileDir.toStdString();
			if(std::filesystem::exists(newProjectFileDirectory + R"(\flex.proj)"))
				project.LoadProject(currentProjectFile);
			else
				project.CreateProjectFileStructure(newProjectFileDirectory);

			currentProjectFile = newProjectFileDirectory + R"(\flex.proj)";
			settings.setValue("project_directory", QString{ currentProjectFile.c_str() });
		});

	mainWindow.AddFileAction(
		"Save",
		[&]()
		{
			if(auto& scene = mainWindow.Get3DView().GetScene(); scene)
				scene->Update();

			if(!currentProjectFile.length())
			{
				const auto saveText		= std::string{ "Save Project" };
				const auto fileMenuText	= std::string{ "Files (*.proj)" };
				const auto fileDir		= QFileDialog::getSaveFileName(nullptr, saveText.c_str(), QString{ currentProjectFile.c_str() }, fileMenuText.c_str());

				currentProjectFile = fileDir.toStdString();
			}

			project.SaveProject(currentProjectFile);
		});

	mainWindow.AddFileAction(
		"Load",
		[&]()
		{
			const auto loadText		= std::string{ "Load Project" };
			const auto fileMenuText	= std::string{ "Files (*.proj)" };
			const auto fileDir		= QFileDialog::getOpenFileName(nullptr, loadText.c_str(), QDir::currentPath(), fileMenuText.c_str());
			currentProjectFile		= fileDir.toStdString();

			project.LoadProject(currentProjectFile);
		});

	mainWindow.AddBuildAction(
		"Create CMakeLists.txt",
		[&]()
		{
			project.RegenerateCMake();
		});

	mainWindow.AddBuildAction(
		"Reconfigure CMake",
		[&]()
		{
			project.ReconfigureCMake();
		});

	mainWindow.AddBuildAction(
		"Build Debug",
		[&]()
		{
			project.BuildDebug();
		});

	mainWindow.SetupMenus();
	mainWindow.AddImporter(gltfImporter.get());
	mainWindow.AddImporter(usdImporter.get());
	mainWindow.AddImporter(textureImporter.get());
	mainWindow.AddExporter(gameResExporter.get());

	projectConnector->Register(*scripts);
	scripts->LoadModules();

	auto quitAction = mainWindow.GetFileMenu()->addAction("Quit");
	quitAction->setShortcut(QKeySequence::Quit);
	
	mainWindow.connect(quitAction, &QAction::triggered, &mainWindow, &EditorMainWindow::Close, Qt::QueuedConnection);

	ResourceBrowserWidget::AddResourceViewer(std::make_unique<TextureResourceViewer>(editorRenderer, &mainWindow));
	ResourceBrowserWidget::AddResourceViewer(std::make_unique<MeshResourceViewer>(&mainWindow));
	ResourceBrowserWidget::AddResourceViewer(std::make_unique<SceneResourceViewer>(editorRenderer, project, mainWindow));

	// connect script gadgets
	for (auto& gadget : scripts->GetGadgets())
		mainWindow.RegisterGadget(&gadget);


	SetLoadFailureHandler(
		[&](AssetIdentifier identifier) -> AssetHandle
		{
			auto loadAsset = [&](iResource* resource)  -> FlexKit::AssetHandle
			{
				auto blob = resource->CreateBlob();
				AddAssetBuffer((FlexKit::Resource*)blob.buffer);

				blob.buffer = nullptr;

				return LoadGameAsset(resource->GetResourceGUID());
			};

			return std::visit(
				Overloaded{
					[&, loadAsset](FlexKit::GUID_t guid) -> AssetHandle
					{
						for (auto& res : project.resources)
							if (res->resource->GetResourceGUID() == guid)
								return loadAsset(res->resource.get());

						return INVALIDHANDLE;
					},
					[&, loadAsset](const char* string) -> AssetHandle
					{
						const std::string_view ID{ string };

						for (auto& res : project.resources)
							if (res->resource->GetResourceID() == ID)
								return loadAsset(res->resource.get());

						return INVALIDHANDLE;
					},
					[](auto) -> AssetHandle { return INVALIDHANDLE; }
				}, identifier);
		});

	mainWindow.AddSceneOutliner();
	mainWindow.AddInspector();
	mainWindow.AddResourceList();
}


/************************************************************************************************/


EditorApplication::~EditorApplication()
{
	mainWindow.GetSelectionCtx().Clear();
	ReleaseUndoStack();
	mainWindow.Release();

	fkApplication.PopState();
	fkApplication.Release();
}


EditorProject* EditorApplication::GetCurrentProject()
{
	return currentProject;
}


/************************************************************************************************/


void SceneReference::Register(asIScriptEngine* engine)
{
	int c = engine->RegisterObjectType("Scene", 0, asOBJ_REF);	assert(c >= 0);

	// Life Cycle behaviors
	c = engine->RegisterObjectBehaviour("Scene", asBEHAVE_ADDREF,     "void f()",	asFunctionPtr(SceneReference::AddRef),    asCALL_CDECL_OBJLAST);	assert(c >= 0);
	c = engine->RegisterObjectBehaviour("Scene", asBEHAVE_RELEASE,    "void f()",	asFunctionPtr(SceneReference::Release),   asCALL_CDECL_OBJLAST);	assert(c >= 0);

	// Methods
	c = engine->RegisterObjectMethod("Scene", "bool RayCast(float, float, float)",	asFunctionPtr(SceneReference::RayCast),     asCALL_CDECL_OBJLAST);	assert(c >= 0);
	c = engine->RegisterObjectMethod("Scene", "bool IsValid()",						asFunctionPtr(SceneReference::IsValid),     asCALL_CDECL_OBJLAST);	assert(c >= 0);
}

SceneReference* SceneReference::Factory()
{
	return new SceneReference{};
}

void SceneReference::AddRef(SceneReference* ref)
{
	ref->ref_count++;
}

void SceneReference::Release(SceneReference* ref)
{
	ref->ref_count--;

	if (!ref->ref_count)
		delete ref;
}

bool SceneReference::IsValid(SceneReference rhs)
{
	return rhs.scene != nullptr;
}

bool SceneReference::RayCast(float x, float y, float z, SceneReference scene)
{
	return false;
}


/************************************************************************************************/



EditorProjectScriptConnector::EditorProjectScriptConnector(EditorViewport* IN_viewport, SelectionContext& IN_ctx, EditorProject& IN_project) :
	ctx         { IN_ctx },
	project     { IN_project },
	viewport    { IN_viewport }
{
}

void CreateTextureBufferDefault(void* _ptr)
{
	new(_ptr) FlexKit::TextureBuffer({ 4, 4 }, 4, FlexKit::SystemAllocator);
}

void CreateTextureBuffer(uint32_t width, uint32_t height, uint32_t format, void* _ptr)
{
	new(_ptr) FlexKit::TextureBuffer({width, height}, format, FlexKit::SystemAllocator);
}

void ReleaseTextureBuffer(void* _ptr)
{
	((FlexKit::TextureBuffer*)_ptr)->FlexKit::TextureBuffer::~TextureBuffer();
}

void OpAssignTextureBuffer(FlexKit::TextureBuffer* rhs, FlexKit::TextureBuffer* lhs)
{
	*lhs = *rhs;
}

void WritePixel(uint32_t x, uint32_t y, float r, float g, float b, float a, FlexKit::TextureBuffer* buffer)
{
	struct RGBA
	{
		uint8_t r;
		uint8_t g;
		uint8_t b;
		uint8_t a;
	};

	FlexKit::TextureBufferView<RGBA> view(*buffer);
	view[FlexKit::uint2{x, y}] = RGBA{
		(uint8_t)r,
		(uint8_t)g,
		(uint8_t)b,
		(uint8_t)a
	};
}


/************************************************************************************************/


void DoNothing(void* lhs, void* rhs)
{

}


void EditorProjectScriptConnector::Register(EditorScriptEngine& engine)
{
	auto scriptEngine = engine.GetScriptEngine();
	scriptEngine->RegisterGlobalFunction("int GetResourceCount()", asMETHOD(EditorProjectScriptConnector, GetResourceCount), asCALL_THISCALL_ASGLOBAL, this);


	// Register TextureBuffer type
	auto c = scriptEngine->RegisterObjectType("TextureBuffer", sizeof(FlexKit::TextureBuffer), asOBJ_VALUE | asGetTypeTraits<FlexKit::TextureBuffer>());                                               assert(c >= 0);
	c = scriptEngine->RegisterObjectBehaviour("TextureBuffer", asBEHAVE_CONSTRUCT,  "void f()",                                     asFunctionPtr(CreateTextureBufferDefault),  asCALL_CDECL_OBJLAST); assert(c >= 0);
	c = scriptEngine->RegisterObjectBehaviour("TextureBuffer", asBEHAVE_CONSTRUCT,  "void f(uint width, uint height, uint format)", asFunctionPtr(CreateTextureBuffer),         asCALL_CDECL_OBJLAST); assert(c >= 0);
	c = scriptEngine->RegisterObjectBehaviour("TextureBuffer", asBEHAVE_DESTRUCT,   "void f()",                                     asFunctionPtr(ReleaseTextureBuffer),        asCALL_CDECL_OBJLAST); assert(c >= 0);
	c = scriptEngine->RegisterObjectMethod("TextureBuffer", "void WritePixel(uint x, uint y, float, float, float, float)",          asFunctionPtr(WritePixel),                  asCALL_CDECL_OBJLAST); assert(c >= 0);
	c = scriptEngine->RegisterObjectMethod("TextureBuffer", "void opAssign(const TextureBuffer& in)",                               asFunctionPtr(OpAssignTextureBuffer),       asCALL_CDECL_OBJLAST); assert(c >= 0);

	SceneReference::Register(scriptEngine);

	// Register Global project functions
	c = scriptEngine->RegisterGlobalFunction(
		"void Create2DTextureResource(const TextureBuffer& in, uint ResourceID, string resourceName, string format)",
		asMETHOD(EditorProjectScriptConnector, CreateTexture2DResource), asCALL_THISCALL_ASGLOBAL, this);       assert(c >= 0);

	c = scriptEngine->RegisterGlobalFunction(
		"Scene@ GetViewportScene()",
		asMETHOD(EditorProjectScriptConnector, EditorProjectScriptConnector::GetEditorScene), asCALL_THISCALL_ASGLOBAL, this);    assert(c >= 0);
}


/************************************************************************************************/


void EditorProjectScriptConnector::CreateTexture2DResource(FlexKit::TextureBuffer* buffer, uint32_t resourceID, std::string* resourceName, std::string* format)
{
	auto newResource	= FlexKit::CreateTextureResource(*buffer, *format);
	auto texture		= std::static_pointer_cast<FlexKit::TextureResource>(newResource);

	texture->SetResourceID(*resourceName);
	texture->SetResourceGUID(resourceID);

	project.AddResource(newResource);
}



/**********************************************************************

Copyright (c) 2025 Robert May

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
