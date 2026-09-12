#include "CBT.hpp"
#include <ResourceHandles.hpp>
#include <filesystem>

namespace FlexKit
{   /************************************************************************************************/


	struct HEEdge
	{
		uint32_t twin;
		uint32_t next;
		uint32_t prev;
		uint32_t vert;
	};

	struct HE_Face
	{
		uint32_t begin;
		uint32_t vertexRange;
		uint16_t edgeCount;
		uint16_t level;

		uint32_t GetVertexCount()
		{
			return 1 + 2 * edgeCount;
		}
	};

	struct HEVertex
	{
		float3 point;
		float2 UV;
	};


	struct HalfEdgeVertex
	{
		float	xyz[3];
		uint4_8	rgba;
		float2	UV;
	};


	struct Bisector
	{
		uint64_t heapID;
	};

	struct BisectorNeighbors
	{
		uint32_t neighbor[3];
	};

    /************************************************************************************************/


    struct HalfEdgeMesh : NoCopy
    {
        HalfEdgeMesh(iAllocator& allocator);
		~HalfEdgeMesh();

        HalfEdgeMesh(HalfEdgeMesh&& rhs) noexcept;
        HalfEdgeMesh& operator = (HalfEdgeMesh&& rhs) noexcept;

		uint32_t		biSectorCount	= 0;
		uint			depthMax		= 0;
		uint			depth0			= 0;

        CBTBuffer       cbtBuffer;
		ResourceHandle  heBuffer;
		ResourceHandle  bisectorBuffer;
		ResourceHandle  vertexBuffer;
		ResourceHandle  indexBuffer;
		ResourceHandle  neighborBuffer;

		DescriptorRange	descriptorSet;
    };

    HalfEdgeMesh LoadHalfEdgeMesh(const std::filesystem::path& path, iAllocator&);


}   /************************************************************************************************/

