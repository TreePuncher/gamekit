#pragma once

#include <Geometry.hpp>
#include <MeshUtilities.hpp>
#include <Serialization.hpp>
#include <chrono>
#include <cstdint>

#include "EditorAnimationResource.hpp"
#include "EditorResource.hpp"
#include "EditorMetaData.hpp"
#include "EditorResourceIDs.hpp"

using FlexKit::float2;
using FlexKit::float3;
using FlexKit::float4;
using FlexKit::float4x4;
using FlexKit::uint4_16;
using FlexKit::uint4_32;
using FlexKit::iAllocator;

using FlexKit::MeshUtilityFunctions::IndexList;
using FlexKit::MeshUtilityFunctions::CombinedVertexBuffer;

namespace FlexKit
{   /************************************************************************************************/


	struct MeshSkinDeformer
	{
		struct BoneWeights
		{
			const char*				name;
			std::vector<float>		weights = std::vector<float>	{ 4 };
			std::vector<size_t>		indices = std::vector<size_t>	{ 4 };
		};

		std::vector<BoneWeights>	bones;
		std::vector<uint4_16>		indices;

		size_t						size;
	};

	struct MeshDesc
	{
		bool UV         = false;
		bool Normals    = false;
		bool Tangents   = false;
		bool Weights    = false;

		float3			MinV    = float3(0, 0, 0);
		float3			MaxV    = float3(0, 0, 0);
		float			R       = 0;

		MeshSkinDeformer                   skin;
		SkeletonResource_ptr               skeleton;

		MeshUtilityFunctions::TokenList     tokens;
		size_t                              faceCount;
	};


	/************************************************************************************************/


	using MeshKDBTree_ptr = std::shared_ptr<FlexKit::MeshUtilityFunctions::MeshKDBTree>;


	struct SubMeshResource
	{
		uint32_t    BaseIndex   = 0;
		uint32_t    IndexCount  = 0;
		AABB        aabb        = AABB{};
	};


	struct EditorLOD
	{
		static_vector<SubMesh, 32>                          submeshes;
		static_vector<std::shared_ptr<VertexBufferView>>    buffers;

		size_t IndexCount       = 0;
		size_t IndexBuffer_Idx  = 0;
	};


	/************************************************************************************************/


	template<class Archive>
	void Serialize(Archive& ar, FlexKit::AABB& aabb)
	{
		ar& aabb.Min;
		ar& aabb.Max;
	}


	template<class Archive>
	void Serialize(Archive& ar, TextureCoordinateToken& texcord)
	{
		ar& texcord.UV;
		ar& texcord.index;
	}


	void Serialize(auto& arc, FlexKit::MeshUtilityFunctions::MeshKDBTree::KDBNode& unoptimizedMesh)
	{
		arc& unoptimizedMesh.left;
		arc& unoptimizedMesh.right;

		arc& unoptimizedMesh.aabb;

		arc& unoptimizedMesh.begin;
		arc& unoptimizedMesh.end;
	}


	void Serialize(auto& ar, FlexKit::MeshUtilityFunctions::MeshKDBTree& meshKDBTree)
	{
		ar& meshKDBTree.mesh;
		ar& meshKDBTree.leafNodes;
		ar& meshKDBTree.root;
	}


	template<class Archive>
	void Serialize(Archive& ar, SubMesh& sm)
	{
		ar& sm.BaseIndex;
		ar& sm.IndexCount;
		ar& sm.aabb;
	}


	template<class Archive>
	void Serialize(Archive& ar, EditorLOD& lod)
	{
		ar& lod.submeshes;
		ar& lod.buffers;

		ar& lod.IndexCount;
		ar& lod.IndexBuffer_Idx;
	}


	/************************************************************************************************/


	struct IMeshResourceSource : public FlexKit::IResourceSource
	{
		virtual ~IMeshResourceSource() = default;

		virtual uint64_t				GetTimeStamp()	const { return 0; }
		virtual void					NotifyOnChange(std::function<void (FlexKit::IResourceSource&)>) noexcept {}
		virtual std::vector<MeshDesc>	GetLODS()		const noexcept = 0;
	};


	struct EditorMeshResourceDescription {
		std::string objectPath	= std::format("{}", rand());
		std::string	ID			= "";
		float4x4	transform	= FlexKit::float4x4::Identity();
		uint64_t	TriMeshID	= INVALIDHANDLE;
	};


	class EditorMeshResource :
		public Serializable<EditorMeshResource, iResource, GetTypeGUID(MeshResource)>
	{
	public:
		EditorMeshResource() = default;
		EditorMeshResource(EditorMeshResourceDescription& desc);

		ResourceBlob CreateBlob() const override;

				ResourceID_t	GetResourceTypeID()	const noexcept override { return MeshResourceTypeID; }
		const	std::string&	GetResourceID()		const noexcept override { return ID; }
				uint64_t		GetResourceGUID()	const noexcept override { return TriMeshID; }

		void SetResourceID		(const std::string& newID)	noexcept final { ID = newID; }
		void SetResourceGUID	(uint64_t newGUID)			noexcept final { TriMeshID = newGUID; }

		void MarkDirty() { dirtyFlag = true; }


		/*
		std::optional<VertexBufferView*> GetBuffer(VERTEXBUFFER_TYPE type) const
		{
			for (auto buffer : buffers)
				if (buffer && buffer->GetBufferType() == type)
					return buffer;

			return {};
		}

		size_t GetIndexBufferIndex() const
		{
			for (size_t I = 0; I < buffers.size(); I++)
				if (buffers[I] && buffers[I]->GetBufferType() == VERTEXBUFFER_TYPE::VERTEXBUFFER_TYPE_INDEX)
					return I;

			return -1;
		}
		*/


		struct SubDivInfo
		{
			size_t  numVertices;
			size_t  numFaces;
			int*	numVertsPerFace;
			int*	IndicesPerFace;

			template<class Archive>
			void serialize(Archive& ar, const unsigned int version)
			{
				ar& numVertices;
				ar& numFaces;
			}
		};

		void SetBakeTransform(const float4x4& IN_ransform)
		{
			return;
		/*
			for (auto view : buffers)
			{
				if (view)
				{
					switch (view->GetBufferType())
					{
						case VERTEXBUFFER_TYPE::VERTEXBUFFER_TYPE_NORMAL:
						case VERTEXBUFFER_TYPE::VERTEXBUFFER_TYPE_TANGENT:
						{
							auto proxy = view->CreateTypedProxy<float3>();
							TransformBuffer(
								proxy,
								[&](auto V) -> float3
								{
									return V;
									//return (transform * float4(V, 0)).xyz().normal(); // TODO: Handle scaling correctly
								});
						}	break;
						case VERTEXBUFFER_TYPE::VERTEXBUFFER_TYPE_POSITION:
						{	struct Vertex
							{
								float pos[3];
							};
							auto proxy = view->CreateTypedProxy<Vertex>();
							TransformBuffer(
								proxy,
								[&](auto V)
								{
									Vertex V_out;

									const float3 pos = float3::Load(V.pos);
									auto new_v = (transform * float4(pos, 1)).xyz();
									V_out.pos[0] = new_v.x;
									V_out.pos[1] = new_v.y;
									V_out.pos[2] = new_v.z;

									return V_out;
								});
						}	break;
					}
				}
			}
		*/
		}


		void Serialize(auto& ar)
		{
			ar& objectPath;
			ar& ID;
			ar& TriMeshID;
			ar& meshSource;

			if (!FlexKit::BlobExists(objectPath))
				objectPath = "";

			SaveCache();
		}

		// Internal use only
		void LoadCache();
		void UnloadCache();
		void SaveCache();

		struct  MeshAABB // Bounding
		{
			float3 Offset;
			float3 Min, Max;
			float  r;
		};

		struct MorphTargetBuffer
		{
			std::string			name;
			std::vector<char>	buffer;

			void Serialize(auto& ar)
			{
				ar& name;
				ar& buffer;
			}
		};

		struct MeshResourceData // On request
		{
			std::chrono::system_clock::time_point cacheObjectBuildTime;

			// Visibility Information
			AABB							AABB;
			BoundingSphere					BS;
			MeshAABB						Info;

			std::vector<MeshKDBTree_ptr>	kdbTrees;
			std::vector<EditorLOD>			LODs;
			std::vector<SubDivInfo>			subDivs;
			std::vector<MorphTargetBuffer>	morphTargetBuffers;
			ResourceBlob	CreateBlob(const uint64_t TriMeshId, const std::string& ID) const;

			void Serialize(auto& ar)
			{
				uint32_t version = 0x01;
				ar& version;

				FK_ASSERT(version == 0x01, "Mesh resource version mismatch!");

				ar& Info.Offset;
				ar& Info.Min;
				ar& Info.Max;
				ar& Info.r;

				ar& kdbTrees;
				ar& AABB;
				ar& BS;

				ar& LODs;
				ar& subDivs;

				ar& morphTargetBuffers;
			}
		};

		MeshResourceData& Object();

		enum class State
		{
			Unloaded,
			loaded,
		};

		State									state		= State::Unloaded;
		std::string 							objectPath	= std::format("{}", rand());
		std::string								ID			= "";
		float4x4								transform	= FlexKit::float4x4::Identity();
		uint64_t								TriMeshID	= INVALIDHANDLE;
		bool									dirtyFlag	= true;
		std::unique_ptr<MeshResourceData>		data; // Internal
		std::shared_ptr<IMeshResourceSource>	meshSource;

		static	std::unique_ptr<MeshResourceData> CreateMeshResource(const std::span<MeshDesc>& lodLevels, EditorMeshResource& parentResource);
	};


	using EditorMeshResource_ptr	= std::shared_ptr<EditorMeshResource>;
	using GeometryList				= std::vector<EditorMeshResource_ptr>;


	/************************************************************************************************/




	/************************************************************************************************/
}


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

