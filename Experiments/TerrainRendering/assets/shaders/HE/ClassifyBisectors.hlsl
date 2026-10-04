#include "CBT\CBT.hlsl"

[[fk::BeginRootSignatureDef(id=rootsig1)]]

struct HalfEdgeVertex
{
	float3			xyz;
	uint8_t4_packed rgba;
	float2			UV;
};

[[fk::StructuredBuffer(id=bisectors, binding=0, type=uint64_t)]]
[[fk::StructuredBuffer(id=neighbors, binding=1, type=uint3)]]
[[fk::StructuredBuffer(id=vertexBuffer, binding=2, type=HalfEdgeVertex)]]
[[fk::StructuredBuffer(id=indexes, binding=3, type=uint3)]]
[[fk::StructuredBuffer(id=cbt, binding= 4, type=uint)]]

[[fk::RWStructured(id=action, binding=0, type=uint)]]

#define NONE 0
#define SPLIT 1
#define COLLAPSE 1

[[fk::CBV(binding=0)]]
{
	float4x4 View;
	float4x4 ViewI;
	float4x4 Proj;
	float4x4 PV; // Projection x View
	float4x4 PVI;
        
	float4 CameraPOS;
	float4 CameraPOSh;
	float4 CameraPOSl;

	float MinZ;
	float MaxZ;
	float AspectRatio;
	float FOV;
	    
	float3 TLCorner_VS;
	float3 TRCorner_VS;

	float3 BLCorner_VS;
	float3 BRCorner_VS;
};

[[fk::PushConstants(num=28)]] 
{
	uint bisectorCount;
	uint depth0;
	uint depthMax;
	uint pad;
	float4x4 WT;
	float3 posHigh;
	float3 posLow;
};

[[fk::RootSignature(id=rootsig1)]]
[numThreads(32, 1, 1)]
void ResetCommands(uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x < bisectorCount)
		action[XYZ.x] = 0;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(32, 1, 1)]
void ClassifyMain(uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x < bisectorCount)
	{
		uint32_t id = DecodeBitIdx(cbt, 14, XYZ.x);
		uint64_t b	= bisectors[id];

		const uint d = (log2(b) + (depthMax - depth0)) - depthMax;
		const uint64_t end = (b >> d);
		const uint64_t bisectorID = end - (1 << depth0);
		
		
		if (d < 3)
		{
			const uint twin = neighbors[id].x;

			if (twin != 0xffffffff)
			{
				uint3 twinNeighbor = neighbors[twin];
				if (twinNeighbor.x == bisectorID)
					InterlockedOr(action[twin], 0x1);
				else if (twinNeighbor.y == bisectorID)
					InterlockedOr(action[twin], 0x3);
				else if (twinNeighbor.z == bisectorID)
					InterlockedOr(action[twin], 0x5);
			}
		}
	}
}

[[fk::RootSignature(id = rootsig1)]]
[numThreads(32, 1, 1)]
void Allocate(uint3 XYZ : SV_DispatchThreadID)
{
}
