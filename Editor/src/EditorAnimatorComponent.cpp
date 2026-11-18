#include "PCH.hpp"
#include <AnimationComponents.hpp>

#include "EditorAnimatorComponent.hpp"
#include "EditorInspectorView.hpp"
#include "EditorProject.hpp"
#include "EditorViewport.hpp"


/************************************************************************************************/


FlexKit::Blob EntityAnimatorComponent::GetBlob()
{
	FlexKit::Blob blob;

	FlexKit::AnimatorBlobHeader header;

	header.blockType		= FlexKit::EntityComponentBlock;
	header.componentID		= FlexKit::AnimatorComponentID;
	header.blockSize		= sizeof(header) + inputs.size() * sizeof(FlexKit::AnimatorBlobInputState);

	header.inputCount		= inputs.size();
	header.scriptResource	= scriptResource;
	header.stateCount		= 0;

	const auto end = inputs.size();
	for (size_t I = 0; I < end; I++)
	{
		FlexKit::AnimatorBlobInputState input;

		memcpy(input.data, inputs[I].defaultValue, sizeof(input.data));
		strncpy_s(input.name, inputs[I].stringID.c_str(), 32);
		input.type = (uint32_t)inputs[I].type;

		blob += input;
	}


	return FlexKit::Blob{ header } + blob;
}


/************************************************************************************************/



struct SkeletonEditorCompoment : public IEditorComponent
{
	EditorViewport&	viewport;
	EditorProject&	project;

	SkeletonEditorCompoment(EditorProject& IN_project, EditorViewport& IN_viewport)
		: viewport	{ IN_viewport }
		, project	{ IN_project } {}


	FlexKit::ComponentViewBase* Construct(FlexKit::GameObject& gameObject, ComponentConstructionContext& ctx, bool remote)
	{
		if (remote)
			return nullptr;
		else if (gameObject.hasView(FlexKit::BrushComponentID) && !gameObject.hasView(FlexKit::SkeletonComponentID) && FlexKit::GetBrush(gameObject)->meshes.size())
			return &gameObject.AddView<FlexKit::SkeletonView>(-1u);
		else
			return gameObject.GetView(FlexKit::SkeletonComponentID);
	}


	void Inspect(ComponentViewPanelContext& panelCtx, FlexKit::GameObject&, FlexKit::ComponentViewBase& component, bool remoteObject) override
	{
		panelCtx.PushVerticalLayout("Skeleton", true);
		panelCtx.AddText("TODO: ME!");
		panelCtx.Pop();
	}


	inline static const std::string name = "Skeleton";


	const std::string&		ComponentName() const noexcept { return name; }
	FlexKit::ComponentID	ComponentID()	const noexcept { return FlexKit::SkeletonComponentID; }


	static bool Register(EditorProject& project, EditorViewport& viewport)
	{
		static SkeletonEditorCompoment component{ project, viewport };
		EditorInspectorView::AddComponent(component);

		return true;
	}
};



/**********************************************************************

Copyright (c) 2021 - 2022 Robert May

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
