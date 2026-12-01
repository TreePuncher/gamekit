#include "Transforms.hpp"
#include "TriggerSlotIDs.hpp"

#include <any>
#include <iostream>

#include "RenderSystemInterface.hpp"
#include <DirectXMath.h>


namespace FlexKit
{	/************************************************************************************************/


	LT_Entry LT_Entry::Zero()
	{
		LT_Entry zero;
		zero.T = float4::Zero();
		zero.R = Quaternion::Identity();
		zero.S = float3{ 1, 1, 1 };

		return zero;
	}


	/************************************************************************************************/


	SceneNodes::~SceneNodes()
	{
		Release();
	}

	void SceneNodes::Release()
	{
		Nodes.Release();
		LT.Release();
		WT.Release();
		Flags.Release();
		Indexes.Release();
	}

	size_t SceneNodes::_AddNode()
	{
		const auto idx0 = Nodes.emplace_back();
		const auto idx1 = LT.emplace_back();
		const auto idx2 = WT.emplace_back(double4x4::Identity());
		const auto idx3 = Flags.emplace_back();

		FK_ASSERT((idx0 == idx1) && (idx2 == idx3) && (idx1 == idx2));

		return idx0;
	}

	size_t SceneNodes::size() const { return Nodes.size(); }


	/************************************************************************************************/


	float4x4 XMMatrixToFloat4x4(const DirectX::XMMATRIX* const M)
	{
		float4x4 Mout;
		memcpy(&Mout, M, sizeof(Mout));
		return Mout;
	}

	DirectX::XMMATRIX Float4x4ToXMMATIRX(const float4x4& M)
	{
		DirectX::XMMATRIX Mout;
		memcpy(&Mout, &M, sizeof(Mout));
		return Mout;
	}

	float4x4 XMMatrixToFloat4x4(const DirectX::XMMATRIX& M)
	{
		float4x4 Mout;
		memcpy(&Mout, &M, sizeof(Mout));
		return Mout;
	}


#if 0
	float4x4 Inverse(const float4x4& m) noexcept
	{
		const float4x4 MI = XMMatrixToFloat4x4(DirectX::XMMatrixInverse(nullptr, Float4x4ToXMMATIRX(m)));

		return MI;
	}
#endif

	double4x4 GetLT_Internal(uint32_t);


	/************************************************************************************************/


	size_t CalculateNodeBufferSize(size_t BufferSize)
	{
		size_t PerNodeFootPrint = sizeof(LT_Entry) + sizeof(double4x4) + sizeof(Node) + sizeof(uint16_t);
		return (BufferSize - sizeof(SceneNodes)) / PerNodeFootPrint;
	}

	
	/************************************************************************************************/


	inline uint16_t	_SNHandleToIndex(NodeHandle Node) 
	{
		if (Node == InvalidHandle)
			return 0;

		return SceneNodeTable.Indexes[Node]; 
	}


	/************************************************************************************************/


	inline void		_SNSetHandleIndex(NodeHandle Node, uint16_t index)
	{ 
		SceneNodeTable.Indexes[Node] = index; 
	}


	/************************************************************************************************/


	void InitiateSceneNodeBuffer(iAllocator* persistent)
	{
		SceneNodeTable.Nodes    = { persistent, 2048 };
		SceneNodeTable.LT       = { persistent, 2048 };
		SceneNodeTable.WT       = { persistent, 2048 };
		SceneNodeTable.Flags    = { persistent, 2048 };

		SceneNodeTable.Nodes.reserve(1024);
		SceneNodeTable.LT.reserve(1024);
		SceneNodeTable.WT.reserve(1024);
		SceneNodeTable.Flags.reserve(1024);

		SceneNodeTable.Indexes.Initiate( persistent );

		SceneNodeTable.root = GetZeroedNode();
	}


	/************************************************************************************************/


	void PushAllChildren(size_t CurrentNode, Vector<size_t>& Out)
	{
		for (size_t I = 1; I < SceneNodeTable.size(); ++I)
		{
			auto ParentIndex = _SNHandleToIndex(SceneNodeTable.Nodes[I].parent);
			if(ParentIndex == CurrentNode)
			{
				Out.push_back(I);
				PushAllChildren(I, Out);
			}
		}
	}

	void SwapNodeEntryies(size_t LHS, size_t RHS)
	{
		LT_Entry	Local_Temp = SceneNodeTable.LT[LHS];
		double4x4	World_Temp = SceneNodeTable.WT[LHS];
		Node		Node_Temp  = SceneNodeTable.Nodes[LHS];
		char		Flags_Temp = SceneNodeTable.Flags[LHS];

		SceneNodeTable.LT[LHS]		= SceneNodeTable.LT		[RHS];
		SceneNodeTable.WT[LHS]		= SceneNodeTable.WT		[RHS];
		SceneNodeTable.Nodes[LHS]	= SceneNodeTable.Nodes	[RHS];
		SceneNodeTable.Flags[LHS]	= SceneNodeTable.Flags	[RHS];

		SceneNodeTable.LT[RHS]		= Local_Temp;
		SceneNodeTable.WT[RHS]		= World_Temp;
		SceneNodeTable.Nodes[RHS]	= Node_Temp;
		SceneNodeTable.Flags[RHS]	= Flags_Temp;
	}

	size_t FindFreeIndex()
	{
				size_t FreeIndex	= -1;
		const	size_t end			= SceneNodeTable.Flags.size();

		for (size_t I = 0; I < end; ++I)
		{
			if (SceneNodeTable.Flags[I] & SceneNodes::FREE)
				return I;
		}

		return -1;
	}

	void SortNodes(StackAllocator* Temp)
	{
		#ifdef _DEBUG
			std::cout << "Node Usage Before\n";
			for (size_t I = 0; I < SceneNodeTable.size(); ++I)
				if (SceneNodeTable.Flags[I] & SceneNodes::FREE)
					std::cout << "Node: " << I << " Unused\n";
				else
					std::cout << "Node: " << I << " Used\n";
		#endif

		// Find Order
		if (0 > 1)
		{
			Vector<size_t> Out{ *Temp, SceneNodeTable.LT.size() - 1 };

			for (size_t I = 1; I < SceneNodeTable.LT.size(); ++I)// First Node Is Always Root
			{
				if (SceneNodeTable.Flags[I] & SceneNodes::FREE) {
					size_t II = I + 1;
					for (; II < SceneNodeTable.LT.size(); ++II)
						if (!(SceneNodeTable.Flags[II] & SceneNodes::FREE))
							break;
					
					SwapNodeEntryies(I, II);

					SceneNodeTable.Nodes[I];

					SceneNodeTable.Indexes[NodeHandle(I)]   = (uint16_t)I;
					SceneNodeTable.Indexes[NodeHandle(II)]  = (uint16_t)II;
					//NewLength--;
					int x = 0;
				}
				if(SceneNodeTable.Nodes[I].parent == NodeHandle(-1))
					continue;

				size_t ParentIndex = _SNHandleToIndex(SceneNodeTable.Nodes[I].parent);
				if (ParentIndex > I)
				{					
					SwapNodeEntryies(ParentIndex, I);
					SceneNodeTable.Indexes[NodeHandle(ParentIndex)]	= (uint16_t)I;
					SceneNodeTable.Indexes[NodeHandle(I)]			= (uint16_t)ParentIndex;
				}
			}

#ifdef _DEBUG
			std::cout << "Node Usage After\n";
			for (size_t I = 0; I < SceneNodeTable.size(); ++I)
				if (SceneNodeTable.Flags[I] & SceneNodes::FREE)
					std::cout << "Node: " << I << " Unused\n";
				else
					std::cout << "Node: " << I << " Used\n";
#endif
		}
	}


	/************************************************************************************************/

	// TODO: Search an optional Free List
	NodeHandle GetNewNode()
	{
		uint nodeIdx = (uint)SceneNodeTable._AddNode();

		SceneNodeTable.Flags[nodeIdx] = SceneNodes::DIRTY;
		const auto handle = SceneNodeTable.Indexes.GetNewHandle();

		SceneNodeTable.Indexes[handle]          = nodeIdx;
		auto& node  = SceneNodeTable.Nodes[nodeIdx];
		node.handle	= handle;
		node.parent = SceneNodeTable.root;

		return handle;
	}


	/************************************************************************************************/


	void SwapNodes(NodeHandle lhs, NodeHandle rhs)
	{
		auto lhs_Index = _SNHandleToIndex(lhs);
		auto rhs_Index = _SNHandleToIndex(rhs);
		SwapNodeEntryies(lhs_Index, rhs_Index);

		_SNSetHandleIndex(lhs, rhs_Index);
		_SNSetHandleIndex(rhs, lhs_Index);
	}

	
	/************************************************************************************************/


	void ReleaseNode(NodeHandle handle)
	{
		if (handle == InvalidHandle)
			return;

		SceneNodeTable.Flags[_SNHandleToIndex(handle)] = SceneNodes::FREE;
		SceneNodeTable.Nodes[_SNHandleToIndex(handle)].parent = NodeHandle(-1);
		_SNSetHandleIndex(handle, -1);
	}

	
	/************************************************************************************************/


	NodeHandle GetParentNode(NodeHandle handle)
	{
		if (handle == InvalidHandle)
			return FlexKit::InvalidHandle;

		const auto idx  = SceneNodeTable.Indexes[handle];
		const auto node = SceneNodeTable.Nodes[idx];

		return node.parent;
	}


	/************************************************************************************************/


	void SetParentNode(NodeHandle parent, NodeHandle node)
	{
		auto parentIndex	= _SNHandleToIndex(parent);
		auto childIndex		= _SNHandleToIndex(node);

		if (childIndex < parentIndex)
			SwapNodes(parent, node);

		Node& parentTopology	= SceneNodeTable.Nodes[parentIndex];
		Node& nodeTopology		= SceneNodeTable.Nodes[childIndex];
		
		if (parentTopology.childrenFirst == InvalidHandle)
		{
			parentTopology.childrenFirst	= node;
			parentTopology.childrenLast		= node;
		}
		else
		{
			Node& lastNode = SceneNodeTable.Nodes[SceneNodeTable.Indexes[parentTopology.childrenLast]];
			lastNode.next = node;
			parentTopology.childrenLast = node;
		}

		nodeTopology.parent = parent;

		SetFlag(node, SceneNodes::DIRTY);
	}


	/************************************************************************************************/


	double3 GetPositionW(NodeHandle node)
	{
		double4x4 wt = GetWT(node);

		return GetTranslation(wt);
	}


	/************************************************************************************************/


	double3 GetPositionL(NodeHandle Node)
	{
		auto Local = GetLocal(Node);

		return float3{ Local.T };
	}


	/************************************************************************************************/


	void SetPositionW(NodeHandle node, double3 in) // Sets Position in World Space
	{
		double4x4 wt		= GetWT(node);
		double4x4 parentWT	= GetWT(GetParentNode(node));

		wt[0,3] = in.x;
		wt[1,3] = in.y;
		wt[2,3] = in.z;

		auto tmp = Inverse(parentWT) * wt;

		double3 lPosition = double3{
					tmp[0, 3],
					tmp[1, 3],
					tmp[2, 3] };

		// Set New Local Position
		LT_Entry Local = GetLocal(node);

		Local.T = lPosition;

		SetWT(node, wt);
		SetLocal(node, &Local);
		SetFlag(node, SceneNodes::DIRTY);
	}


	/************************************************************************************************/


	void SetPositionL(NodeHandle Node, double3 V)
	{
		auto Local = GetLocal(Node);
		Local.T = V;
		SetLocal	(Node, &Local);
		SetFlag		(Node, SceneNodes::DIRTY);
	}


	/************************************************************************************************/


	double3 LocalToGlobal(NodeHandle Node, double3 POS)
	{
		double4x4 WT = GetWT(Node);
		return (WT * double4{ POS, 1 }).xyz();
	}


	/************************************************************************************************/


	LT_Entry GetLocal(NodeHandle Node){ 
		return SceneNodeTable.LT[_SNHandleToIndex(Node)];
	}


	/************************************************************************************************/


	float3 GetLocalScale(NodeHandle Node)
	{
		float3 L_s{ GetLocal(Node).S };
		return L_s;
	}


	/************************************************************************************************/


	double4x4 GetWT(NodeHandle node)
	{
		if (node == InvalidHandle)
			return double4x4::Identity();
		else if (!GetFlag(node, SceneNodes::DIRTY))
		{
			auto index	= _SNHandleToIndex(node);
			auto WT		= SceneNodeTable.WT[index];
			return WT;
		}
		else
		{
			auto parent		= GetParentNode(node);
			auto parentWT	= GetWT(parent);

			auto idx		= _SNHandleToIndex(node);
			auto WT			= parentWT * GetLT_Internal(idx);

			SetWT(node, WT);
			SetFlag(node, SceneNodes::UPDATED);

			return WT;
		}
	}


	/************************************************************************************************/


	double4x4 GetLT(NodeHandle node)
	{
		auto idx = _SNHandleToIndex(node);
		
		LT_Entry TRS = SceneNodeTable.LT[idx];
		
	    return 
			(double4x4)Quaternion2Matrix(TRS.R) *
			(double4x4)ScaleMatrix(TRS.S) *
			TranslationMatrix(TRS.T);
	}


	/************************************************************************************************/


	double4x4 GetLT_Internal(uint32_t idx)
	{
		const auto	index	= _SNHandleToIndex(idx);
		LT_Entry	TRS		= SceneNodeTable.LT[idx];
		bool sf				= (SceneNodeTable.Flags[idx] & SceneNodes::SCALE) != 0;

		return
				TranslationMatrix(TRS.T) *
				ScaleMatrix(sf ? TRS.S : float3{ 1.0f, 1.0f, 1.0f }) *
				Quaternion2Matrix(TRS.R);
	}


	/************************************************************************************************/

	void SetScale(NodeHandle Node, float3 XYZ)
	{
		LT_Entry Local(GetLocal(Node));

		Local.S = XYZ;

		SetLocal(Node, &Local, SceneNodes::SCALE);
	}


	/************************************************************************************************/


	void SetWT(NodeHandle node, const double4x4& in)
	{
		SceneNodeTable.WT[_SNHandleToIndex(node)] = in;
		SetFlag(node, SceneNodes::DIRTY);
	}


	/************************************************************************************************/


	void SetLocal(NodeHandle node, LT_Entry* __restrict In, uint32_t extraFlags)
	{
		auto& lt = SceneNodeTable.LT[_SNHandleToIndex(node)];
		lt = *In;
		SetFlag(node, SceneNodes::StateFlags::DIRTY | extraFlags);
	}


	/************************************************************************************************/


	bool GetFlag(NodeHandle Node, size_t m)
	{
		auto index	= _SNHandleToIndex(Node);
		auto F		= SceneNodeTable.Flags[index];
		return (F & m) != 0;
	}


	/************************************************************************************************/


	uint32_t GetFlags(NodeHandle Node)
	{
		auto index  = _SNHandleToIndex(Node);
		auto F      = SceneNodeTable.Flags[index];
		return F;
	}


	/************************************************************************************************/


	Quaternion GetOrientation(NodeHandle node)
	{
		float4x4 WT = (float4x4)GetWT(node);
		return Matrix2Quat(WT);
	}

	Quaternion GetOrientationLocal(NodeHandle node)
	{
		auto local = GetLocal(node);

		return local.R;
	}


	/************************************************************************************************/


	void SetOrientation(NodeHandle node, const Quaternion& in)
	{
		float4x4 wt = (float4x4)GetWT(FlexKit::GetParentNode(node));
		LT_Entry Local(GetLocal(node));

		const auto tmp2 = Matrix2Quat(wt).Conjugate();

		Local.R = tmp2 * in;

		SetLocal(node, &Local);
		SetFlag(node, SceneNodes::DIRTY);
	}

	
	/************************************************************************************************/


	void SetOrientationL(NodeHandle node, const Quaternion& in)
	{
		LT_Entry Local(GetLocal(node));
		Local.R = in;
		SetLocal(node, &Local);
		SetFlag(node, SceneNodes::DIRTY);
	}


	/************************************************************************************************/


	bool UpdateTransforms()
	{
		SceneNodeTable.WT[0] = double4x4::Identity();// Making sure root is Identity

		SceneNodeTable.Flags[0] = SceneNodes::CLEAR;

		size_t Unused_Nodes = 0;

		for (size_t itr = 1; itr < SceneNodeTable.size(); ++itr)
		{
			const auto flag         = SceneNodeTable.Flags[itr];
			const auto parentFlag   = SceneNodeTable.Flags[_SNHandleToIndex(SceneNodeTable.Nodes[itr].parent)];
			const auto scaleFlag    = flag & SceneNodes::SCALE;

			if((flag & SceneNodes::DIRTY) || (parentFlag & SceneNodes::UPDATED))
			{
				LT_Entry TRS = GetLocal(SceneNodeTable.Nodes[itr].handle);

				const auto newFlag          = scaleFlag | SceneNodes::UPDATED;
				SceneNodeTable.Flags[itr]   = newFlag;

				bool sf = (SceneNodeTable.Flags[itr] & SceneNodes::StateFlags::SCALE) != 0;
				
				double3 pos_l = TRS.T.xyz();

				const double4x4 R = (double4x4)Quaternion2Matrix(TRS.R);
				const double4x4 T = TranslationMatrix(pos_l);
				const double4x4 LT = T * R * ScaleMatrix(sf ? TRS.S : float3{ 1.0f, 1.0f, 1.0f }); 


				auto ParentIndex = _SNHandleToIndex(SceneNodeTable.Nodes[itr].parent);

				auto PT = SceneNodeTable.WT[ParentIndex];
				auto WT = PT * LT;

				SceneNodeTable.WT[itr]	= WT;
			}
			else
				SceneNodeTable.Flags[itr] = scaleFlag;

			Unused_Nodes += (SceneNodeTable.Flags[itr] & SceneNodes::FREE);
		}

		SceneNodeTable.WT[0] = double4x4::Identity(); // Making sure root is Identity 
		return ((float(Unused_Nodes) / float(SceneNodeTable.size())) > 0.25f);
	}


	/************************************************************************************************/


	void UpdateNode(NodeHandle node)
	{
		static_vector<NodeHandle> stack;

		stack.push_back(node);

		const auto root = SceneNodeTable.root;
		for(NodeHandle itr = node; itr != root;)
		{
			auto parent = GetParentNode(itr);
			stack.push_back(parent);
			itr = parent;
		}

		double4x4 transform = double4x4::Identity();

		for (auto itr = stack.rbegin(); itr != stack.rend(); itr++)
		{
			const double4x4 parent = GetWT(*itr);
			transform = parent * transform;
		}

		SetWT(node, transform);
	}


	/************************************************************************************************/


	SceneNodeComponent::~SceneNodeComponent()
	{
		SceneNodeTable.Release();
	}
	

    NodeHandle SceneNodeComponent::CreateZeroedNode()
	{
		return FlexKit::GetZeroedNode();
	}


	NodeHandle SceneNodeComponent::CreateNode()
	{
		return FlexKit::GetNewNode();
	}


	NodeHandle SceneNodeComponent::GetRoot()
	{
		return NodeHandle{ 0 };
	}


	/************************************************************************************************/


	void SceneNodeComponent::FreeComponentView(void* _ptr)
	{
		static_cast<SceneNodeView*>(_ptr)->Release();
	}


	/************************************************************************************************/


	SceneNodeView::SceneNodeView(GameObject& gameObject, const float3 XYZ) :
		node{ GetComponent().CreateNode() }
	{
		auto& triggerView = gameObject.AddView<TriggerView>();
		triggerView->CreateTrigger(ParentChangeSignalID);
		triggerView->CreateTrigger(TranslationSignalID);
		triggerView->CreateTrigger(SetOrientationmSignalID);
		triggerView->CreateTrigger(SetTransformSignalID);

		triggers = triggerView.handle;

		SetPosition(XYZ);
	}


	/************************************************************************************************/


	SceneNodeView::SceneNodeView(GameObject& gameObject, NodeHandle IN_Node) :
		node{ IN_Node }
	{
		auto& triggerView = gameObject.AddView<TriggerView>();
		triggerView->CreateTrigger(ParentChangeSignalID);
		triggerView->CreateTrigger(TranslationSignalID);
		triggerView->CreateTrigger(SetOrientationmSignalID);
		triggerView->CreateTrigger(SetTransformSignalID);

		triggers = triggerView.handle;
	}


	/************************************************************************************************/


	void SceneNodeView::Release()
	{
		if (node != InvalidHandle)
			ReleaseNode(node);

		node = InvalidHandle;
	}


	/************************************************************************************************/


	SceneNodeView::SceneNodeView(SceneNodeView&& rhs)
	{
		node			= rhs.node;
		triggers		= rhs.triggers;
		triggerEnable	= rhs.triggerEnable;

		rhs.node			= InvalidHandle;
		rhs.triggers		= InvalidHandle;
		rhs.triggerEnable	= false;
	}


	/************************************************************************************************/


	SceneNodeView& SceneNodeView::operator = (SceneNodeView&& rhs)
	{
		node			= rhs.node;
		triggers		= rhs.triggers;
		triggerEnable	= rhs.triggerEnable;

		rhs.node			= InvalidHandle;
		rhs.triggers		= InvalidHandle;
		rhs.triggerEnable	= false;

		return *this;
	}


	/************************************************************************************************/


	SceneNodeView::operator NodeHandle () const noexcept { return node; }


	/************************************************************************************************/


	NodeHandle SceneNodeView::GetParentNode() const
	{
		return FlexKit::GetParentNode(node);
	}


	/************************************************************************************************/


	void SceneNodeView::SetParentNode(NodeHandle parent) noexcept
	{
		FlexKit::SetParentNode(parent, node);

		if (triggerEnable)
		    TriggerComponent::GetComponent()[triggers].Trigger(ParentChangeSignalID, &parent, GetTypeGUID(NodeHandle));
	}


	void SceneNodeView::Yaw(float r) noexcept
	{
		FlexKit::Yaw(node, r);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetOrientationmSignalID, &r, GetTypeGUID(float));
	}


	void SceneNodeView::Roll(float r) noexcept
	{
		FlexKit::Roll(node, r);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetOrientationmSignalID, &r, GetTypeGUID(float));
	}


	void SceneNodeView::Pitch(float r) noexcept
	{
		FlexKit::Pitch(node, r);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetOrientationmSignalID, &r, GetTypeGUID(float));
	}

	void SceneNodeView::Rotate(const Quaternion& q) noexcept
	{
		FlexKit::Rotate(node, q);

		if (triggerEnable)
		{
			auto t = q;
			TriggerComponent::GetComponent()[triggers].Trigger(RotateSignalID, (void*)&t, GetTypeGUID(float));
		}
	}


	void SceneNodeView::Scale(float3 xyz) noexcept
	{
		FlexKit::Scale(node, xyz);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetScaleSignalID);
	}


	void SceneNodeView::TranslateLocal(double3 xyz) noexcept
	{
		FlexKit::TranslateLocal(node, xyz);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(TranslationSignalID);
	}


	void SceneNodeView::TranslateWorld(double3 xyz) noexcept
	{
		FlexKit::TranslateWorld(node, xyz);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(TranslationSignalID, {});
	}


	void SceneNodeView::ToggleScaling(bool scalable) noexcept
	{
		SetFlag(node, SceneNodes::SCALE);
	}


	double3	SceneNodeView::GetPosition() const noexcept
	{
		return FlexKit::GetPositionW(node);
	}


	double3	SceneNodeView::GetPositionL() const noexcept
	{
		return FlexKit::GetPositionL(node);
	}


	float3	SceneNodeView::GetScale() const noexcept
	{
		return GetLocalScale(node);
	}


	Quaternion SceneNodeView::GetOrientation() const noexcept
	{

		return FlexKit::GetOrientation(node);
	}


	Quaternion SceneNodeView::GetOrientationL() const noexcept
	{

		return FlexKit::GetOrientationLocal(node);
	}


	double4x4 SceneNodeView::GetWT() const noexcept
	{
		return FlexKit::GetWT(node);
	}


	void SceneNodeView::SetScale(float3 scale) noexcept
	{
		FlexKit::SetScale(node, scale);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetScaleSignalID);
	}


	void SceneNodeView::SetPosition(const double3 xyz) noexcept
	{
		FlexKit::SetPositionW(node, xyz);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(TranslationSignalID);
	}


	void SceneNodeView::SetPositionL(const double3 xyz) noexcept
	{
		FlexKit::SetPositionL(node, xyz);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(TranslationSignalID);
	}


	void SceneNodeView::SetOrientation(const Quaternion q) noexcept
	{
		FlexKit::SetOrientation(node, q);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetOrientationmSignalID, (void*)&q, GetTypeGUID(Quaternion));
	}


	void SceneNodeView::SetOrientationL(const Quaternion q) noexcept
	{
		FlexKit::SetOrientationL(node, q);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetOrientationmSignalID, (void*)&q, GetTypeGUID(Quaternion));
	}


	void SceneNodeView::SetWT(const double4x4& wt) noexcept
	{
		FlexKit::SetWT(node, wt);

		if (triggerEnable)
			TriggerComponent::GetComponent()[triggers].Trigger(SetTransformSignalID, (void*)&wt, GetTypeGUID(float4x4));
	}


	/************************************************************************************************/


	NodeHandle ZeroNode(NodeHandle node)
	{
		FlexKit::LT_Entry LT;
		LT.S = float3{ 1, 1, 1 };
		LT.R = Quaternion::Identity();
		LT.T = double4::Zero();
		SetLocal(node, &LT);

		SetWT(node, double4x4::Identity());

		auto& nodeInfo = SceneNodeTable.Nodes[_SNHandleToIndex(node)];
		nodeInfo.Scaleflag		= false;
		nodeInfo.parent			= InvalidHandle;
		nodeInfo.childrenFirst	= InvalidHandle;
		nodeInfo.childrenLast	= InvalidHandle;
		nodeInfo.next			= InvalidHandle;

		return node;
	}


	/************************************************************************************************/


	NodeHandle	GetZeroedNode()
	{
		return ZeroNode(GetNewNode());
	}


	/************************************************************************************************/


	void SetFlag(NodeHandle node, uint32_t f)
	{
		auto index = _SNHandleToIndex(node);
		SceneNodeTable.Flags[index] = SceneNodeTable.Flags[index] | f;
	}


	/************************************************************************************************/


	void Scale(NodeHandle node, float3 XYZ)
	{
		LT_Entry Local(GetLocal(node));

		Local.S *= XYZ;

		SetLocal(node, &Local);
	}


	/************************************************************************************************/


	void TranslateLocal(NodeHandle node, double3 XYZ)
	{
		LT_Entry Local(GetLocal(node));

		Local.T += double4{ XYZ, 0 };

		SetLocal(node, &Local);
	}


	/************************************************************************************************/


	void TranslateWorld(NodeHandle Node, double3 XYZ)
	{
		double4x4 WT = GetWT(GetParentNode(Node));

		auto v = Inverse(WT) * double4{ XYZ, 1.0f };
		TranslateLocal(Node, v.xyz());
	}


	/************************************************************************************************/


	void Yaw(NodeHandle Node, float r)
	{
		Quaternion q{ 0, RadToDegree(r), 0 };
		LT_Entry Local(GetLocal(Node));

		Local.R = q * Local.R;
		Local.R = Local.R.normal();

		SetLocal(Node, &Local);
	}


	/************************************************************************************************/


	void Pitch(NodeHandle node, float r)
	{
		Quaternion q{ RadToDegree(r), 0, 0 };
		LT_Entry Local(GetLocal(node));

		Local.R = q * Local.R;
		Local.R = Local.R.normal();

		SetLocal(node, &Local);
	}


	/************************************************************************************************/


	void Roll(NodeHandle node, float r)
	{
		Quaternion q{ 0, 0, RadToDegree(r) };
		LT_Entry Local(GetLocal(node));

		Local.R = q * Local.R;

		SetLocal(node, &Local);
	}


	/************************************************************************************************/


	void Rotate(NodeHandle node, Quaternion q)
	{
		LT_Entry Local(GetLocal(node));

		Local.R = (q * Local.R).normal();

		SetLocal(node, &Local);
	}


	/************************************************************************************************/


	void Translate(GameObject& go, const double3& xyz)
	{
		Apply(go,
			[&](SceneNodeView& node)
			{
				node.TranslateWorld(xyz);
			});
	}


	/************************************************************************************************/

	double3 GetLocalPosition(GameObject& go)
	{
		return Apply(go, 
			[&](SceneNodeView& node)
			{	return node.GetPositionL(); }, 
			[]
			{ return double3{ 0, 0, 0 }; });
	}


	/************************************************************************************************/


	double3 GetWorldPosition(GameObject& go)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{	return node.GetPosition(); },
			[]
			{ return double3{ 0, 0, 0 }; });
	}


	/************************************************************************************************/


	void SetWorldPosition(GameObject& go, const double3 pos)
	{
		return Apply(go,
			[&](SceneNodeView& view)
			{   SetPositionW(view.node, pos); });
	}


	/************************************************************************************************/


	void SetLocalPosition(GameObject& go, const double3 pos)
	{
		return Apply(go,
			[&](SceneNodeView& view)
			{   SetPositionL(view.node, pos); });
	}


	/************************************************************************************************/


	float3 GetScale(GameObject& go)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{ return node.GetScale(); },
			[]
			{ return float3{ 1, 1, 1 }; });
	}

	float3 GetScale(NodeHandle node)
	{
		const float4x4 WT				= (float4x4)GetWT(node);
		const Quaternion Q				= Matrix2Quat(WT);
		const float4x4 InverseRotation	= Quaternion2Matrix(Q.Inverse());
		const float4x4 scaleMatrix		= InverseRotation * WT;

		return { scaleMatrix[0][0], scaleMatrix[1][1], scaleMatrix[2][2] };
	}


	/************************************************************************************************/


	void ClearParent(GameObject& go)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.SetParentNode(node.GetComponent().GetRoot());
			}
		);
	}


	/************************************************************************************************/


	NodeHandle GetParentNode(GameObject& go)
	{
		return Apply(go,
			[&](const SceneNodeView& node) -> NodeHandle
			{
				return node.GetParentNode();
			},
			[]() -> NodeHandle
			{
				return InvalidHandle;
			}
		);
	}

	void SetParentNode(GameObject& go, NodeHandle node)
	{
		return Apply(go,
			[&](SceneNodeView& nodeView)
			{
				nodeView.SetParentNode(node);
			});
	}


	/************************************************************************************************/


	void EnableScale(GameObject& go, bool scale)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.ToggleScaling(scale);
			});
	}


	/************************************************************************************************/


	void SetScale(GameObject& go, float3 scale)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.SetScale(scale);
			});
	}


	/************************************************************************************************/


	void Pitch(GameObject& go, float theta)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.Pitch(theta);
			}
		);
	}


	/************************************************************************************************/


	void Yaw(GameObject& go, float theta)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.Yaw(theta);
			}
		);
	}


	/************************************************************************************************/


	void Roll(GameObject& go, float theta)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.Roll(theta);
			}
		);
	}


	/************************************************************************************************/

	
    void Rotate(GameObject& go, const Quaternion& q)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.Rotate(q);
			}
		);
	}


	/************************************************************************************************/


	void Scale(GameObject& go, const float3& s)
	{
		return Apply(go,
			[&](SceneNodeView& node)
			{
				return node.Scale(s);
			}
		);
	}


	/************************************************************************************************/


	Quaternion GetOrientation(GameObject& go)
	{
		return Apply(go,
			[&](const SceneNodeView& node)
			{ return node.GetOrientation(); },
			[]
			{ return Quaternion{ 0, 0, 0, 1 }; });
	}

	Quaternion	GetOrientationLocal(GameObject& go)
	{
		return Apply(go,
			[&](const SceneNodeView& node)
			{ return node.GetOrientationL(); },
			[]
			{ return Quaternion{ 0, 0, 0, 1 }; });
	}


	/************************************************************************************************/


	NodeHandle GetSceneNode(GameObject& go)
	{
		return Apply(
			go,
			[](SceneNodeView& node)
			{
				return node.node;
			},
			[]
			{
				return NodeHandle(InvalidHandle);
			});
	}


	/************************************************************************************************/


	double4x4 GetWT(GameObject& go)
	{
		return GetWT(GetSceneNode(go));
	}


	/************************************************************************************************/


	void SetWT(GameObject& go, const double4x4 newMatrix)
	{
		auto* sceneNodeView		= go.GetView<SceneNodeView>();
		if (!sceneNodeView)
			return;

		const auto node			= sceneNodeView->node;
		const auto parentWT		= GetWT(FlexKit::GetParentNode(node));

		auto PI			= Inverse(parentWT);
		auto localT		= newMatrix * PI.Transpose();

		LT_Entry local	= GetLocal(node);
		local.R			= Matrix2Quat((float4x4)localT);
		local.T			= GetTranslation(localT);

		SetLocal(node, &local);
		SetFlag(node, SceneNodes::StateFlags::UPDATED);

		if(sceneNodeView->triggerEnable)
			Trigger(go, SetTransformSignalID, (void*)&newMatrix, GetTypeGUID(float4x4));
	}


	/************************************************************************************************/


	void SetOrientation(GameObject& go, const Quaternion q)
	{
		return Apply(go,
			[&](SceneNodeView& view)
			{ SetOrientation(view.node, q); });
	}


	/************************************************************************************************/


	void SetOrientationLocal(GameObject& go, const Quaternion q)
	{
		return Apply(go,
			[&](SceneNodeView& view)
			{ SetOrientation(view.node, q); });
	}



}   /************************************************************************************************/



/**********************************************************************

Copyright (c) 2015 - 2023 Robert May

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
