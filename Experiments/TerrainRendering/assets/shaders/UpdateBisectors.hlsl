#include "CBT\CBT.hlsl"

[[fk::BeginRootSignatureDef(id=rootsig1)]]
[[fk::DescriptorSet(UAVStructured(num=3) SRVStructured(num=2))]]

struct HalfEdgeVertex
{
	float3			xyz;
	uint8_t4_packed rgba;
	float2			UV;
};

struct Neighborset
{
	uint twin;
	uint next;
	uint prev;
};

[[fk::RWStructured(id=counters, binding=0, type=uint)]]
[[fk::RWStructured(id=commands, binding=1, type=uint)]]

[[fk::RWStructured(id=SplitList, binding=2, type=uint)]]
[[fk::RWStructured(id=MergeList, binding=3, type=uint)]]
[[fk::RWStructured(id=allocationTable, binding=4, type=uint)]]

[[fk::RWStructured(id=bisectors, binding=0, set=0, type=uint64_t)]]
[[fk::RWStructured(id=neighbors, binding=1, set=0, type=Neighborset)]]
[[fk::RWStructured(id=cbt, binding=2, set=0, type=uint)]]

[[fk::StructuredBuffer(id=vertexBuffer, binding=2, set=0, type=HalfEdgeVertex)]]
[[fk::StructuredBuffer(id=indexes, binding=3, set=0, type=uint3)]]

#define KEEP 0
#define MIDDLESPLIT 0x01 << 0
#define RIGHTSPLIT 0x03
#define LEFTSPLIT 0x05
#define DOUBLESPLIT (RIGHTSPLIT | LEFTSPLIT)
#define SPLITCOMMANDMASK 0b00000111

#define SCHEDULED 0x1 << 30
#define MERGE -1

#define GROUPSIZE 64
#define ALLOCATORDEPTH 16

#define SplitCounter 0
#define AllocationCounter 1
#define AllocationStart 2
#define NextListCounter 3

#define INVALIDALLOCATION 0xffffffff


bool isSplit(uint32_t command)
{
	return (command & SPLITCOMMANDMASK) != 0;
}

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
	uint count;
	uint depth0;
	uint depthMax;
	uint pad;
	float4x4 WT;
	float3 posHigh;
	float3 posLow;
};

template<typename TY>
uint32_t Reserve(TY CBTBuffer, uint count)
{
	uint32_t allocations = counters[AllocationCounter];
	if (((1 << ALLOCATORDEPTH) - 1) > allocations + count)
	{
		uint alloc = INVALIDALLOCATION;
		InterlockedAdd(counters[AllocationCounter], count, alloc);

		return alloc;
	}

	return INVALIDALLOCATION;
}


template<typename TY>
uint32_t Allocate(TY CBTBuffer, uint idx)
{
	const uint allocationIdx = DecodeIthZeroBitID(CBTBuffer, ALLOCATORDEPTH, idx);
	SetBit(CBTBuffer, allocationIdx, 1, ALLOCATORDEPTH);

	return allocationIdx;
}

template<typename TY>
uint32_t AllocateReserve(TY CBTBuffer, const uint idx)
{
	const uint allocationIdx = DecodeIthZeroBitID(CBTBuffer, ALLOCATORDEPTH, idx);
	SetBit(CBTBuffer, allocationIdx, 1, ALLOCATORDEPTH);
	return allocationIdx;
}

template<typename TY>
uint32_t ReserveToAllocation(TY CBTBuffer, const uint idx)
{
	const uint allocationIdx = DecodeIthZeroBitID(CBTBuffer, ALLOCATORDEPTH, idx);
	return allocationIdx;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ResetCommands(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x < GROUPSIZE)
	{
		if (XYZ.x == AllocationStart)
		{
			counters[AllocationStart] = GetHeapValue(cbt, ALLOCATORDEPTH, 1);
		}
		else
			counters[XYZ.x] = 0;
	}
	
	if (XYZ.x < count)
		commands[XYZ.x] = 0;
}


void Schedule(in const uint command0, in const uint command1, in const uint target0, in const uint target1)
{
	uint reserve = 0;
	reserve += (command0 & SCHEDULED) == 0;
	reserve += (command1 & SCHEDULED) == 0;
	uint idx = 0;
	InterlockedAdd(counters[SplitCounter], reserve, idx);

	if ((command0 & SCHEDULED) == 0)
		SplitList[idx++] = target0;
	if ((command1 & SCHEDULED) == 0)
		SplitList[idx++] = target1;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ClassifyMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count)
		return;
	
	uint32_t id = DecodeBitIdx(cbt, ALLOCATORDEPTH, XYZ.x);
	uint64_t b	= bisectors[id];

	const uint64_t d			= (log2(b) + (63 - depth0)) - 63;
	const uint64_t end			= (b >> d);
	const uint64_t halfEdgeID	= end - (1 << depth0);

	uint target0 = id;
	if (d < 2)
	{ // check for split-ability

		for (uint i = 0; i < 10; i++)
		{
			uint twin0 = neighbors[target0].twin;

			if (0xffffffff == twin0)
			{	// Edge
				int currentAllocation = 0;
				InterlockedAdd(counters[AllocationStart], 1, currentAllocation);
				if (currentAllocation + 1 >= 1024 * 64)
					return;
				
				uint command0 = 0xffffffff;
				InterlockedOr(commands[target0], MIDDLESPLIT | SCHEDULED, command0);

				uint idx = 0;
				if (0 == (command0 & SCHEDULED))
				    InterlockedAdd(counters[SplitCounter], 1, idx);

				if ((command0 & SCHEDULED) == 0)
					SplitList[idx] = target0;

				return;
			}
			else
			{
				const uint twin1 = neighbors[twin0].twin;

				if (twin1 == target0)
				{	// Twin Pair
					int currentAllocation = 0;
					InterlockedAdd(counters[AllocationStart], 2, currentAllocation);
					if (currentAllocation + 2 >= 1024 * 64)
						return;
					      
					uint command0 = 0xffffffff;
					uint command1 = 0xffffffff;

					InterlockedOr(commands[twin0], MIDDLESPLIT | SCHEDULED, command0);
					InterlockedOr(commands[twin1], MIDDLESPLIT | SCHEDULED, command1);
					Schedule(command0, command1, twin0, twin1);

					return;;
				}
				else
					target0 = twin0;
			}
		}
	}
}


[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ReserveMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count)
		return;

	const uint id = SplitList[XYZ.x];

	if (id == INVALIDALLOCATION)
		return;

	allocationTable[id] = Allocate(cbt, XYZ.x);
}

Neighborset EmptyNeighborset()
{
	Neighborset neighborSet;
	neighborSet.twin = INVALIDALLOCATION;
	neighborSet.next = INVALIDALLOCATION;
	neighborSet.prev = INVALIDALLOCATION;

	return neighborSet;
}

// Note that neighbor winding flips every other depth level
Neighborset EvaluateNeighborN0(in const Neighborset parentNeighborSet, in const uint pair, in const uint thisIdx)
{
	Neighborset neighborSet;
	neighborSet.twin = parentNeighborSet.prev;
	neighborSet.next = pair;					
	 // correct neighbor pointer unknown!

	if (parentNeighborSet.twin != INVALIDALLOCATION)
	{
		neighborSet.prev = allocationTable[parentNeighborSet.twin];
	}
    else
		neighborSet.prev = INVALIDALLOCATION;

    return neighborSet;
}

Neighborset EvaluateNeighborN1(in const Neighborset parentNeighborSet, in const uint pair, const uint thisIdx)
{
	Neighborset neighborSet;
	neighborSet.twin = parentNeighborSet.next;
	neighborSet.next = parentNeighborSet.twin; // correct neighbor pointer unknown! 
	neighborSet.prev = pair;

	return neighborSet;
}

Neighborset CalculateNeighborTwinN0(Neighborset staleNeighborSet, uint newPair)
{
	return EmptyNeighborset();
}

Neighborset CalculateNeighborTwinN1(Neighborset staleNeighborSet, uint newPair)
{
	return EmptyNeighborset();
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void BisectMain(uint3 XYZ : SV_DispatchThreadID) // Realize allocations, change reserves in the allocationTable into allocations
{
	if (XYZ.x >= count)
		return;

	const uint32_t id = SplitList[XYZ.x];

	if (id == INVALIDALLOCATION)
		return;

	const uint command	= commands[id] & SPLITCOMMANDMASK;

	if (id == INVALIDALLOCATION)
		return;

	if (command == MIDDLESPLIT)
	{
		const uint64_t bisector				= bisectors[id];
		const Neighborset parentNeighbors	= neighbors[id];
		const uint newNeighbor				= allocationTable[id];

		bisectors[id]			= bisector * 2;
		bisectors[newNeighbor]	= bisector * 2 + 1;
		neighbors[id]			= EvaluateNeighborN0(parentNeighbors, newNeighbor, id);
		neighbors[newNeighbor]	= EvaluateNeighborN1(parentNeighbors, id, newNeighbor);
	}
}

void AdjustNeighbor(in const uint neighborID, in const uint staleID, in const uint thisID)
{
	const Neighborset N_ns = neighbors[neighborID];

	if (N_ns.prev == staleID)
		neighbors[neighborID].prev = thisID;
        
	if (N_ns.next == staleID)         
		neighbors[neighborID].next = thisID;

	if (N_ns.twin == staleID)         
		neighbors[neighborID].twin = thisID;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void NeighborUpdateMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count)
		return;

    const uint id = SplitList[XYZ.x];
	
	if (id == INVALIDALLOCATION)
		return;

    const uint a = allocationTable[id];

	if (a == INVALIDALLOCATION)
		return;

    Neighborset ns = neighbors[a];
    if (ns.twin != INVALIDALLOCATION && ns.twin != id)
        AdjustNeighbor(ns.twin, id, a);
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void DecodeMain(uint3 XYZ : SV_DispatchThreadID)
{
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void MergeMain(uint3 XYZ : SV_DispatchThreadID)
{
}

