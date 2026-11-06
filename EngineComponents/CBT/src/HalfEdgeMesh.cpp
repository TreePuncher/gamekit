#include "HalfEdgeMesh.hpp"
#include <ModifiableShape.hpp>
#include <MeshUtilities.hpp>
#include <print>

#include "RenderSystemInterface.hpp"

namespace FlexKit
{	/************************************************************************************************/

	struct ObjModel
	{
		ModifiableShape shape;
		std::vector<float2> UVs;
	};


	ObjModel LoadObjIntoShape
    (const std::filesystem::path& p)
	{
		using namespace FlexKit;

		ObjModel out;
		ModifiableShape& shape		= out.shape;
		std::vector<float2>& UVs	= out.UVs;

		Vector<char> buffer{ SystemAllocator };
		buffer.resize(std::filesystem::file_size(p));

		bool Loaded = LoadFileIntoBuffer(p.string().c_str(), (std::byte*)buffer.data(), buffer.size());// TODO: Make Thread Safe
		if (!Loaded)
		{
			printf("Failed To Load Obj\n");
			return {};
		}


		MeshUtilityFunctions::OBJ_Tools::LoaderState	S;
		MeshUtilityFunctions::TokenList					tokenList{ SystemAllocator };

		char	current_line[512];
		uint32_t pos		= 0;
		uint32_t line_pos	= 0;
		auto size = buffer.size();
		while (pos < size)
		{
			if (buffer[pos] != '\n')
			{
				current_line[line_pos++] = buffer[pos];
			}
			else
			{
				size_t LineLength = line_pos;
				current_line[LineLength] = '\0';
				CStrToToken(MeshUtilityFunctions::ScrubLine(current_line, LineLength), LineLength, tokenList, S);
				line_pos = 0;
			}
			pos++;
		}

		std::vector<uint32_t>	faceVertexIndices;
		std::vector<uint32_t>	faceUVindices;
		shape.AddEdgeField(VertexField::TextureCoordinate);
		shape.AddEdgeField(VertexField::Count + GetTypeGUID(UVIndex));

		for (const MeshToken& token : tokenList)
		{
			std::visit(
				Overloaded{
				[&](const PointToken& point)
				{
					shape.AddVertex(point.xyz);
				},
				[&](const FaceToken& f)
				{
					const uint32_t faceIdx = shape.AddPolygon(f.vertexIds.data(), f.vertexIds.data() + f.vertexIds.size());
					auto edgeView = shape.wFaces[faceIdx].EdgeView(shape);

					for (auto&& [idx, f] : enumerate(faceVertexIndices))
					{
						auto edgeIdx = edgeView[idx].current;
						uint32_t UVidx = faceUVindices[idx];

						shape.SetEdgeFieldData(
						    VertexField::Count + GetTypeGUID(UVIndex),
						    edgeIdx,
							UVidx);
					}

					faceUVindices.clear();
					faceVertexIndices.clear();
				},
				[&](const VertexToken& vertexToken)
				{
					using std::ranges::find_if;

					auto pointRes	= find_if(vertexToken.vertex, [&](const VertexField& f) {return f.type == VertexField::Point; });
					auto UVRes		= find_if(vertexToken.vertex, [&](const VertexField& f) {return f.type == VertexField::TextureCoordinate; });

					if (UVRes != vertexToken.vertex.end())
						faceUVindices.push_back(UVRes->idx);

					if (pointRes != vertexToken.vertex.end())
						faceVertexIndices.push_back(pointRes->idx);
				},
                [&](const TextureCoordinateToken& UV)
                {
					UVs.push_back(UV.UV);
                },
				[](auto&&) {} },
				token);
		}

		return out;
	}


	/************************************************************************************************/


    HalfEdgeMesh LoadHalfEdgeMesh(std::string_view strPath, iAllocator& allocator)
    {
		const std::filesystem::path& path{ strPath };

#ifdef _DEBUG
		auto logMessage = std::format("Loading Mesh: {}!", path.string());
		FK_LOG_INFO(logMessage.c_str());
#endif

		auto&& [shape, UVs] = LoadObjIntoShape(path);

	    HalfEdgeMesh		out{ allocator };
		Vector<HEEdge>		halfEdges{ allocator };
		Vector<uint>		faceLookupBuffer{ allocator };

		auto& renderSystem = IRenderSystem::GetInstance();
		out.cbtBuffer.Initialize({ .maxDepth = 17 });

		halfEdges.reserve(shape.wEdges.size());
		for (const auto&& [idx, edge] : std::views::enumerate(shape.wEdges))
		{
			const bool isOnEdge = !shape.IsInternalVertex(edge.vertices[0]);

			auto CalculateTwinValue = [&]() -> uint32_t
				{
					return	(edge.twin & (0xffffffff >> 2)) |
						(shape.GetVertexValence(edge.vertices[0]) == 2 ? (1 << 31) : 0) |
						(isOnEdge ? (1 << 30) : 0);
				};

			HEEdge hEdge
			{
				.twin = CalculateTwinValue(),
				.next = edge.next,
				.prev = edge.prev,
				.vert = edge.vertices[0],
			};

			halfEdges.push_back(hEdge);
		}

		uint32_t edgeCount = 0;
		uint32_t vertexCount = 0;
		Vector<HE_Face> faces{ allocator };
		faces.reserve(shape.wFaces.size());

		for (const auto&& [idx, face] : enumerate(shape.wFaces))
		{
			auto faceEdgeCount = (uint16_t)face.GetEdgeCount(shape);
			faces.emplace_back(face.edgeStart, vertexCount, faceEdgeCount, (uint16_t)0);
			edgeCount += faceEdgeCount;
			vertexCount += 1 + 2 * faceEdgeCount;

			for (int i = 0; i < faceEdgeCount; i++)
				faceLookupBuffer.emplace_back((uint32_t)idx);
		}

		std::print("Half edge count: {}\n", edgeCount);
		std::print("L0 Half edge count: {}\n", edgeCount * 4);
		std::print("L1 Half edge count: {}\n", edgeCount * 16);
		std::print("L2 Half edge count: {}\n", edgeCount * 64);
		std::print("Vertex count: {}\n", vertexCount);

		Vector<HalfEdgeVertex> meshPoints{ allocator };

		Vector<Bisector>			bisectors	{ allocator };
		Vector<BisectorNeighbors>	neighbors	{ allocator };
		Vector<uint>				indexBuffer	{ allocator };
		uint32_t					counter = 0;

		const uint32_t depth0	= Min(FindMSB(shape.wEdges.size()) + 1, 63);
		const uint32_t depthMax = Min(depth0 + 8, 63);

		HashTable<uint32_t> vertexTable{ SystemAllocator };
		auto MakeVertexID = [](uint32_t v, uint16_t d)
			{
				return uint64_t{ v } << 32 | uint64_t{ d };
			};

		uint32_t* uvIdxs = shape.GetEdgeField<uint32_t>(VertexField::Count + GetTypeGUID(UVIndex));

		for (const auto&& [idx, f] : std::views::enumerate(shape.wFaces))
		{
			const float3 facePoint = shape.GetFaceCenterPoint(idx);

			auto eItr	= f.EdgeView(shape).begin();
			auto end	= f.EdgeView(shape).end();

			float2 UV{ 0, 0 };
			for (auto itr = eItr; !itr.end(); itr++)
				UV += UVs[uvIdxs[itr.current]];

			UV /= float(f.GetEdgeCount(shape));

			HalfEdgeVertex vertex{
				.xyz	= { facePoint.x, facePoint.y, facePoint.z },
				.rgba	= 0x00ff0000,
                .UV		= UV,
			};

            const uint32_t fvertexID	= (uint32_t)meshPoints.push_back(vertex);
			const uint32_t vertexID		= MakeVertexID(fvertexID, 0);

			auto GetVertex = [&](uint32_t edgeID, uint32_t vIdx)
				{
					const float3& xyz = shape.wVertices[vIdx].point;

					HalfEdgeVertex v;
					v.rgba	= 0xff00ff00;
					v.UV	= UVs[edgeID];
					memcpy(&v.xyz, &xyz, sizeof(HalfEdgeVertex::xyz));

					return meshPoints.push_back(v);
				};

			FaceIterator fItr{ &shape, f.edgeStart };
		    while (!fItr.end())
			{
				const uint64_t bisectorID = counter++;
				const uint64_t heapID = (((1 << depth0) + bisectorID));

				out.cbtBuffer.SetBit(bisectors.size(), true);

				bisectors.push_back(
					Bisector{
						.heapID = heapID,
					});

				neighbors.push_back(
					BisectorNeighbors{
						.neighbor = { fItr->twin, fItr->next, fItr->prev }
					});

				uint32_t uvIdx0				= uvIdxs[fItr.current];
				const uint64_t vertexID0	= MakeVertexID(fItr->vertices[0], uvIdx0);
				const uint32_t idx0			= *vertexTable.Find_Or(vertexID0,
					[&]
					{
						return GetVertex(uvIdx0, fItr->vertices[0]);
					});

				auto fItr1					= (fItr + 1);
				uint32_t uvIdx1				= uvIdxs[fItr1.current];
				const uint64_t vertexID1	= MakeVertexID(fItr1->vertices[0], uvIdx1);
				const uint32_t idx1			= *vertexTable.Find_Or(vertexID1,
					[&]
					{
						return GetVertex(uvIdx1, fItr1->vertices[0]);
					});

				indexBuffer.push_back(idx0);
				indexBuffer.push_back(idx1);
				indexBuffer.push_back(fvertexID);
				fItr++;
			}
		}

		out.bisectorBuffer	= renderSystem.CreateGPUResource(GPUResourceDesc::UAVResource(sizeof(Bisector) * uint32_t(1 << 17)));
		out.neighborBuffer	= renderSystem.CreateGPUResource(GPUResourceDesc::UAVResource(sizeof(BisectorNeighbors) * uint32_t(1 << 17)));


		const size_t edgeByteSize			= sizeof(HEEdge) * shape.wEdges.size();
		const size_t vertexBufferByteSize	= sizeof(HalfEdgeVertex) * meshPoints.size();
		out.heBuffer		= renderSystem.CreateGPUResource(GPUResourceDesc::StructuredResource(edgeByteSize));
		out.vertexBuffer	= renderSystem.CreateGPUResource(GPUResourceDesc::StructuredResource(vertexBufferByteSize));
		out.indexBuffer		= renderSystem.CreateGPUResource(GPUResourceDesc::StructuredResource(indexBuffer.ByteSize()));
		out.depth0			= depth0;
		out.depthMax		= depthMax;

		auto uploadCtx = renderSystem.GetImmediateCopyQueue();
		auto& ctx			= renderSystem.GetCopyContext(uploadCtx);
		auto bisectorUpload = ctx.Reserve(sizeof(Bisector) * bisectors.size());
		auto heUpload		= ctx.Reserve(edgeByteSize);
		auto vbUpload		= ctx.Reserve(vertexBufferByteSize);
		auto indexUpload	= ctx.Reserve(indexBuffer.ByteSize());
		auto neighborUpload	= ctx.Reserve(neighbors.ByteSize());

		memcpy(bisectorUpload.buffer, bisectors.data(), bisectors.ByteSize());
		memcpy(heUpload.buffer, halfEdges.data(), halfEdges.ByteSize());
		memcpy(vbUpload.buffer, meshPoints.data(), meshPoints.ByteSize());
		memcpy(indexUpload.buffer, indexBuffer.data(), indexBuffer.ByteSize());
		memcpy(neighborUpload.buffer, neighbors.data(), neighbors.ByteSize());

		ctx.CopyBuffer(out.bisectorBuffer, 0, bisectorUpload);
		ctx.CopyBuffer(out.heBuffer, 0, heUpload);
		ctx.CopyBuffer(out.vertexBuffer, 0, vbUpload);
		ctx.CopyBuffer(out.indexBuffer, 0, indexUpload);
		ctx.CopyBuffer(out.neighborBuffer, 0, neighborUpload);

		out.cbtBuffer.SumReduction();
		out.biSectorCount = bisectors.size();
		
		out.descriptorSet = renderSystem.CreateDescriptorRange(5).value();
		renderSystem.CreateRWByteBufferView(out.bisectorBuffer, out.descriptorSet[0], 8);
		renderSystem.CreateRWByteBufferView(out.neighborBuffer, out.descriptorSet[1], 12);
		renderSystem.CreateRWByteBufferView(out.cbtBuffer.GetBuffer(), out.descriptorSet[2], 4);
		renderSystem.CreateBufferView(out.vertexBuffer, out.descriptorSet[3]);
		renderSystem.CreateBufferView(out.indexBuffer, out.descriptorSet[4]);

        return out;
    }
    

	/************************************************************************************************/


    HalfEdgeMesh::HalfEdgeMesh(iAllocator& allocator) : 
        cbtBuffer(allocator)
	{
	    
	}

	HalfEdgeMesh::~HalfEdgeMesh()
	{
		auto& renderSystem = IRenderSystem::GetInstance();

		if (heBuffer)
		{
		    renderSystem.ReleaseResource(heBuffer);
		    renderSystem.ReleaseResource(bisectorBuffer);
		    renderSystem.ReleaseResource(vertexBuffer);
		    renderSystem.ReleaseResource(indexBuffer);
		    renderSystem.ReleaseDescriptorRange(descriptorSet, renderSystem.GetCurrentCounter());

			heBuffer		= InvalidHandle;
			bisectorBuffer	= InvalidHandle;
			vertexBuffer	= InvalidHandle;
			indexBuffer		= InvalidHandle;

			descriptorSet = DescriptorRange{};
		}
	}


	/************************************************************************************************/


    HalfEdgeMesh::HalfEdgeMesh(HalfEdgeMesh&& rhs) noexcept : 
        cbtBuffer		{ std::move(rhs.cbtBuffer) },
        heBuffer		{ std::exchange(rhs.heBuffer, InvalidHandle) } ,
		biSectorCount	{ std::exchange(rhs.biSectorCount, 0) },
		depthMax		{ std::exchange(rhs.depthMax, 0) },
		depth0			{ std::exchange(rhs.depth0, 0) },

		bisectorBuffer	{ std::exchange(rhs.bisectorBuffer, INVALIDHANDLE) },
		vertexBuffer	{ std::exchange(rhs.vertexBuffer,	INVALIDHANDLE) },
		indexBuffer		{ std::exchange(rhs.indexBuffer,	INVALIDHANDLE) },
		neighborBuffer	{ std::exchange(rhs.neighborBuffer, INVALIDHANDLE) },

		descriptorSet	{ std::exchange(rhs.descriptorSet, DescriptorRange{}) }
	{
		int x = 0;
	}


	/************************************************************************************************/


    HalfEdgeMesh& HalfEdgeMesh::operator = (HalfEdgeMesh&& rhs) noexcept
    {
        cbtBuffer   = std::move(rhs.cbtBuffer);
        heBuffer    = std::exchange(rhs.heBuffer, InvalidHandle);

		biSectorCount	= std::exchange(rhs.biSectorCount, 0);
		depthMax		= std::exchange(rhs.depthMax, 0);
		depth0			= std::exchange(rhs.depth0, 0);

		bisectorBuffer	= std::exchange(rhs.bisectorBuffer, INVALIDHANDLE);
		vertexBuffer	= std::exchange(rhs.vertexBuffer, INVALIDHANDLE);
		indexBuffer		= std::exchange(rhs.indexBuffer, INVALIDHANDLE);
		neighborBuffer	= std::exchange(rhs.neighborBuffer, INVALIDHANDLE);

		descriptorSet	= std::exchange(rhs.descriptorSet, {});

        return *this;
    }


}	/************************************************************************************************/
