#include "PCH.hpp"
#include "EditorResource.hpp"
#include "EditorMaterialResource.hpp"
#include "Materials.hpp"
#include <QColorDialog.h>


/************************************************************************************************/


FlexKit::ResourceBlob MaterialResource::CreateBlob() const
{
	return {};
}


/************************************************************************************************/


const std::string& MaterialResource::GetResourceID() const noexcept
{
	return id;
}


/************************************************************************************************/


uint64_t MaterialResource::GetResourceGUID() const noexcept
{
	return guid;
}


/************************************************************************************************/


ResourceID_t MaterialResource::GetResourceTypeID() const noexcept
{
	return GetTypeGUID(MaterialResource);
}


/************************************************************************************************/


void MaterialResource::SetResourceID(const std::string& IN_id)	noexcept
{
	id = IN_id;
}


/************************************************************************************************/


void MaterialResource::SetResourceGUID(uint64_t IN_guid) noexcept
{
	guid = IN_guid;
}


/************************************************************************************************/


struct MaterialEditorComponent final : public IEditorComponent
{
	void Inspect(ComponentViewPanelContext& panelCtx, FlexKit::GameObject&, FlexKit::ComponentViewBase& component, bool remoteObject)
	{
		auto& materials = FlexKit::MaterialComponent::GetComponent();
		auto& material	= static_cast<FlexKit::MaterialView&>(component);
		auto materialHandle = material.handle;

		panelCtx.AddHeader("Material");

		auto passes			= material.GetPasses();
		auto subMaterials	= material.HasSubMaterials();

		panelCtx.AddText("Passes");

		if (passes.size())
		{
			panelCtx.PushVerticalLayout();
			for (auto& pass : passes)
				panelCtx.AddText(std::string{} + std::format("{}", pass.to_uint()));

			panelCtx.Pop();
		}

		if (subMaterials)
		{
			panelCtx.PushVerticalLayout();
			for (auto& m : material.GetSubMaterials())
				panelCtx.AddText(std::string{} + std::format("{}", m.to_uint()));

			panelCtx.Pop();
		}


		if (subMaterials)
		{
			panelCtx.PushVerticalLayout();
			for (auto& m : material.GetSubMaterials())
				panelCtx.AddText(std::string{} + std::format("{}", m.to_uint()));

			panelCtx.Pop();
		}
		auto ViewProperties =
			[&](auto& material)
			{
				auto propertyCount = material.GetPropertyCount();
				for (uint32_t itr = 0; itr < propertyCount; itr++)
				{
					FlexKit::MaterialProperty property = material.GetPropertyByIdx(itr);
                    std::visit(
						Overloaded{
                        [&](const float& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}", p));
                        },
                        [&](FlexKit::float2& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}, {}", p[0], p[1]));
                        },
                        [&](FlexKit::float3& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}, {}, {}", p[0], p[1], p[2]));
                        },
                        [&](FlexKit::float4& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}, {}, {}, {}", p[0], p[1], p[2], p[3]));
                        },
                        [&](uint& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}", p));
                        },
                        [&](FlexKit::uint2& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}, {}", p[0], p[1]));
                        },
                        [&](FlexKit::uint3& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}, {}, {}", p[0], p[1], p[2]));
                        },
                        [&](FlexKit::uint4& p)
                        {
                          panelCtx.AddText("Property: " + std::format("{}, {}, {}, {}", p[0], p[1], p[2], p[3]));
                        },
                        [&, parent = panelCtx.inspector->parentWidget(), writeHandle = materialHandle, readHandle = material.handle](FlexKit::RGB& p) mutable
                        {
							    struct sharedValues
							    {
								    FlexKit::MaterialHandle writeHandle;
								    FlexKit::MaterialHandle readHandle;
								    uint32_t propertyIdx;
							    };
							    auto shared = std::make_shared<sharedValues>(sharedValues{
								    .writeHandle	= materialHandle,
								    .readHandle		= material.handle,
								    .propertyIdx	= itr
							    });

                              panelCtx.AddText("Property: " + std::format("{}, {}, {}", p[0], p[1], p[2]));
                              panelCtx.AddColorPicker(
	                              [&, itr, shared]() -> FlexKit::float4
	                              {
									  auto prop = FlexKit::MaterialComponent::GetComponent().GetRef(shared->readHandle).GetPropertyByIdx(shared->propertyIdx);
									  auto rgba = std::get<FlexKit::RGB>(prop.value);
	                                  return {
										      (float)(rgba.x) / 255.0f,
										      (float)(rgba.y) / 255.0f,
											  (float)(rgba.z) / 255.0f,
											  1.0f,
									      };
	                              },
	                              [&, itr, parent, property, shared](ColorWidget* picker)
	                              {
									  auto prop = FlexKit::MaterialComponent::GetComponent().GetRef(shared->readHandle).GetPropertyByIdx(shared->propertyIdx);
									  auto rgb	= std::get<FlexKit::RGB>(prop.value);

									  QColorDialog* colorDialog =
										  new QColorDialog{
											  QColor{
												  (int)(rgb.x),
												  (int)(rgb.y),
												  (int)(rgb.z),
												  0xff },
												  parent };

									  colorDialog->connect(
										  colorDialog,
										  &QColorDialog::currentColorChanged,
										  [handle = materialHandle, ID = property.ID, shared](const QColor& color) mutable
										  {
											  FlexKit::int3 rgb_int;
											  color.getRgb(&rgb_int.x, &rgb_int.y, &rgb_int.z);

											  FlexKit::RGB rgb{
												 rgb_int.x & 0xf,
												 rgb_int.y & 0xf,
												 rgb_int.z & 0xf };

											  shared->readHandle	= shared->writeHandle;
											  shared->propertyIdx	= FlexKit::MaterialComponent::GetComponent().SetProperty(shared->writeHandle, ID, rgb);
										  });

									  colorDialog->connect(
										  colorDialog,
										  &QDialog::rejected,
										  [rgb, shared, ID = property.ID]()
										  {
											  FlexKit::MaterialComponent::GetComponent().SetProperty(shared->writeHandle, ID, rgb);
										  });

									  colorDialog->setVisible(true);
	                              }
                              );
                        },
						[&, parent = panelCtx.inspector->parentWidget(), writeHandle = materialHandle, readHandle = material.handle](FlexKit::RGBA& p)
						{
							struct sharedValues
							{
								FlexKit::MaterialHandle writeHandle;
								FlexKit::MaterialHandle readHandle;
								uint32_t propertyIdx;
							};
							auto shared = std::make_shared<sharedValues>(sharedValues{
								.writeHandle	= materialHandle,
								.readHandle		= material.handle,
								.propertyIdx	= itr
								});

							panelCtx.AddText("Property: " + std::format("RGBA: {}, {}, {}, {}", p[0], p[1], p[2], p[3]));
							panelCtx.AddColorPicker(
								[&, itr, shared]() -> FlexKit::float4
								{
									auto prop = FlexKit::MaterialComponent::GetComponent().GetRef(shared->readHandle).GetPropertyByIdx(shared->propertyIdx);
									auto rgba = std::get<FlexKit::RGBA>(prop.value);
									return {
											(float)(rgba.x) / 255.0f,
											(float)(rgba.y) / 255.0f,
											(float)(rgba.z) / 255.0f,
											(float)(rgba.w) / 255.0f,
									};
								},
								[&, itr, parent, property, shared](ColorWidget* picker)
								{
									auto prop = FlexKit::MaterialComponent::GetComponent().GetRef(shared->readHandle).GetPropertyByIdx(shared->propertyIdx);
									auto rgba = std::get<FlexKit::RGBA>(prop.value);

									QColorDialog* colorDialog =
										new QColorDialog{
											QColor{
												(int)(rgba.x),
												(int)(rgba.y),
												(int)(rgba.z),
												(int)(rgba.w) },
												parent };

									colorDialog->connect(
										colorDialog,
										&QColorDialog::currentColorChanged,
										[handle = materialHandle, ID = property.ID, shared](const QColor& color) mutable
										{
											FlexKit::int4 rgb_int;
											color.getRgb(&rgb_int.x, &rgb_int.y, &rgb_int.z, &rgb_int.w);

											FlexKit::RGBA rgba{
											   rgb_int.x & 0xff,
											   rgb_int.y & 0xff,
											   rgb_int.z & 0xff,
											   rgb_int.w & 0xff,
											};
											
										    shared->readHandle = shared->writeHandle;
											shared->propertyIdx = FlexKit::MaterialComponent::GetComponent().SetProperty(shared->writeHandle, ID, rgba);
										});

									colorDialog->connect(
										colorDialog,
										&QDialog::rejected,
										[rgba, shared, ID = property.ID]()
										{
											FlexKit::MaterialComponent::GetComponent().SetProperty(shared->writeHandle, ID, rgba);
										});

									colorDialog->setVisible(true);
								}
							);
						},
				        [&](auto&&) {}
				        }, 
				    property.value);
				}
			};
		
		auto materialData = material.GetData_ref();
		ViewProperties(materialData);

		if (materialData.parent != FlexKit::InvalidHandle)
		{
			const auto& parent = materials[materialData.parent];
			ViewProperties(parent);
		}

		panelCtx.AddText("Pass Count" + std::format("{}", passes.size()));
		panelCtx.AddButton("Add Pass", [&]() {});
	}


	FlexKit::ComponentViewBase* Construct(FlexKit::GameObject& gameObject, ComponentConstructionContext& ctx, bool constructRemote)
	{
		if (constructRemote)
			return nullptr;

		auto& materialComponentView = gameObject.AddView<FlexKit::MaterialView>(FlexKit::MaterialComponent::GetComponent().CreateMaterial());
		FlexKit::SetMaterialHandle(gameObject, FlexKit::GetMaterialHandle(gameObject));

		return &materialComponentView;
	}


	inline static const std::string name = "Material";
	const std::string&		ComponentName()	const noexcept { return name; }
	FlexKit::ComponentID	ComponentID()	const noexcept { return FlexKit::MaterialComponentID; }

	static bool Register()
	{
		static MaterialEditorComponent materialComponent;
		EditorInspectorView::AddComponent(materialComponent);

		return true;
	}

	inline static bool _registered = Register();
};



/**********************************************************************

Copyright (c) 2015 - 2022 Robert May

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
