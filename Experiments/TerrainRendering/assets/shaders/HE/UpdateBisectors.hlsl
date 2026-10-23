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
#define MERGE 0x08
#define MERGEEDGE 0x10
#define MERGEQUAD 0x20

#define SCHEDULED 0x1 << 30

#define GROUPSIZE 64
#define ALLOCATORDEPTH 16
#define MERGEMAX 1024 * 32

#define SplitCounter 0
#define AllocationCounter 1
#define AllocationStart 2
#define NextListCounter 3
#define MergeCounter 4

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
	uint debug;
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
void Free(TY CBTBuffer, uint idx)
{
	SetBit(CBTBuffer, idx, 0, ALLOCATORDEPTH);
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

	const uint64_t d = (log2(b) + (63 - depth0)) - 63;
	const uint64_t end = (b >> d);
	const uint64_t halfEdgeID = end - (1 << depth0);

	if (d < (63 - depth0) && (halfEdgeID / 4) % 2 == 0)
	{ // check for split-ability
		uint target0 = id;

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
				{ // Twin Pair
					int currentAllocation = 0;
					InterlockedAdd(counters[AllocationStart], 2, currentAllocation);
					if (currentAllocation + 2 >= 1024 * 64)
						return;
					      
					uint command0 = 0xffffffff;
					uint command1 = 0xffffffff;

					InterlockedOr(commands[twin0], MIDDLESPLIT | SCHEDULED, command0);
					InterlockedOr(commands[twin1], MIDDLESPLIT | SCHEDULED, command1);
					Schedule(command0, command1, twin0, twin1);

					return;
				}
				else
					target0 = twin0;
			}
		}
	}
	if (d > 0 && (halfEdgeID / 4) % 2 == 1)
	{
		uint64_t mask = ~0x01;
		const Neighborset ns = neighbors[id];
		bool bit = b & 0x01;

		const uint n0 = id;
		const uint n1 = bit ? ns.prev : ns.next;
		const uint n2 = bit ? ns.next : ns.prev;

		if (n1 == INVALIDALLOCATION)
			return;

		uint64_t bs0 = bisectors[n0];
		uint64_t bs1 = bisectors[n1];

		if (bs0 / 2 == bs1 / 2 && !bit)
		{
			if (n2 == INVALIDALLOCATION)
			{
				uint index = 0xffffffff;
				InterlockedAdd(counters[MergeCounter], 1, index);

				if (index < MERGEMAX)
				{
				    MergeList[4 * index + 0] = n0;
				    MergeList[4 * index + 1] = n1;
				    MergeList[4 * index + 2] = INVALIDALLOCATION;
				    MergeList[4 * index + 3] = INVALIDALLOCATION;
				    InterlockedOr(commands[n0], MERGEEDGE | MERGE);
					return;
				}
				else
				{
					InterlockedOr(commands[n0], MERGE);
					return;
				}
			}

			const uint64_t bs2 = bisectors[n2];
			if (floor(log2(bs2)) == floor(log2(bs0)) && n0 < n1 && n0 < n2)
			{
				const uint n3 = bit ? neighbors[n2].next : neighbors[n2].prev;

				if (n0 < n3 && n3 != INVALIDALLOCATION)
                {
					const uint64_t bs2 = bisectors[n2];
					const uint64_t bs3 = bisectors[n3];
					if (!bit && (bs2 / 2) == (bs3 / 2))
                    {
                        uint index = 0xffffffff;
                        InterlockedAdd(counters[MergeCounter], 1, index);
						if (index < MERGEMAX)
						{
							MergeList[4 * index + 0] = n0;
							MergeList[4 * index + 1] = n1;
							MergeList[4 * index + 2] = n2;
							MergeList[4 * index + 3] = n3;
							InterlockedOr(commands[id], MERGEQUAD);
						}
						else
							InterlockedOr(commands[n0], MERGE);
					}
				}
				else
			    	InterlockedOr(commands[n0], MERGE);
			}
		}
		else
			InterlockedOr(commands[n0], MERGE);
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
	neighborSet.next = pair; // correct neighbor pointer unknown!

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


[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void BisectMain(const uint3 XYZ : SV_DispatchThreadID) // Realize allocations, change reserves in the allocationTable into allocations
{
	if (XYZ.x >= count || XYZ.x > 1024 * 64)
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
void DecodeMain(const uint3 XYZ : SV_DispatchThreadID)
{
}

uint GetPair(in const Neighborset ns, in const uint64_t b)
{
	uint pair = 0xffffffff;
	if ((bisectors[ns.prev] / 2) == (b / 2))
	{
		pair = ns.prev;
	}
	else if ((bisectors[ns.next] / 2) == (b / 2))
	{
		pair = ns.next;
	}

	return pair;
}

void EvaluateParentNeighbors_EDGE(
    in const uint n0,
    in const uint n1)
{
	uint next = neighbors[n0].next;
	uint prev = neighbors[n0].prev;

	if (next != INVALIDALLOCATION)
	{
		if (neighbors[next].prev == n1)
			neighbors[next].prev = n0;
		else
			neighbors[next].twin = n0;
	}

	if (prev != INVALIDALLOCATION)
	{
		if (neighbors[prev].next == n0)
			neighbors[prev].next == n0;
		else if (neighbors[prev].twin == n1)
			neighbors[prev].twin = n0;
	}
}


void EvaluateParentNeighbors_QUAD(
    in const uint n0,
    in const uint n1,
    in const uint n2,
    in const uint n3)
{
	const uint next0 = neighbors[n0].next;
	const uint prev0 = neighbors[n0].prev;

	if (neighbors[next0].prev == n1)
		neighbors[next0].prev = n0;
	else
		neighbors[next0].twin = n0;

	if (prev0 != INVALIDALLOCATION && neighbors[prev0].next != n0)
		neighbors[prev0].twin = n0;

#if 1
	const uint64_t id2 = bisectors[n2];
	const uint64_t id3 = bisectors[n2];

	const uint next1 = neighbors[n2].next;
	const uint prev1 = neighbors[n2].prev;

	if (next1 != INVALIDALLOCATION)
	{
		if (neighbors[next1].prev == n3)
			neighbors[next1].prev = n2;
		else
			neighbors[next1].twin = n2;
	}
	
	if (prev1 != INVALIDALLOCATION)
	{
		if (prev1 != INVALIDALLOCATION)
		{
			if (neighbors[prev1].next == n3)  
				neighbors[prev1].next = n2;
			else if (neighbors[prev1].twin == n3)  
				neighbors[prev1].twin = n2;
		}
	}
	#endif
}


[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void MergeMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count || XYZ.x >= MERGEMAX)
		return;

	const uint n0 = MergeList[XYZ.x * 4 + 0];
    const uint n1 = MergeList[XYZ.x * 4 + 1];

	GroupMemoryBarrierWithGroupSync();
	
	const uint command0	= commands[n0];
	
	if ((command0 & (MERGEEDGE | SPLITCOMMANDMASK)) == MERGEEDGE)
	{
		const uint command1 = commands[n1];

		if ((command1 & MERGE) == MERGE)
		{
			const uint64_t b = bisectors[n0];

			bisectors[n0] = b / 2;
			bisectors[n1] = 0xffffffffffffffff;

			const uint next = neighbors[n1].twin;
			const uint prev = neighbors[n0].twin;
			const uint twin = neighbors[n0].prev;
			neighbors[n0].next = next;
			neighbors[n0].prev = prev;
			neighbors[n0].twin = twin;

			Free(cbt, n1);
		}
	}
#if 1
	else if ((command0 & (MERGEQUAD | SPLITCOMMANDMASK)) == MERGEQUAD)
	{
	    const uint n2		= MergeList[XYZ.x * 4 + 2];
	    const uint n3		= MergeList[XYZ.x * 4 + 3];
	    const uint command1 = commands[n1];
		const uint command2 = commands[n2];
		const uint command3 = commands[n3];

		if ((command1 & (MERGE | SPLITCOMMANDMASK)) == MERGE && (command2 & (MERGE | SPLITCOMMANDMASK)) == MERGE && (command3 & (MERGE | SPLITCOMMANDMASK)) == MERGE)
		{
			const uint64_t b0 = bisectors[n0];
			const uint64_t b2 = bisectors[n2];

			bisectors[n0] = b0 / 2;
			bisectors[n3] = b2 / 2;

			const uint next0 = neighbors[n1].twin;
			const uint prev0 = neighbors[n0].twin;
			neighbors[n0].next = next0;
			neighbors[n0].prev = prev0;
			neighbors[n0].twin = n3;

			const uint next1 = neighbors[n2].twin; // + 1
			const uint prev1 = neighbors[n3].twin; // + 0
			neighbors[n3].next = next1;
			neighbors[n3].prev = prev1;
			neighbors[n3].twin = n0;

			Free(cbt, n1);
			Free(cbt, n2);

			bisectors[n1] = 0xffffffffffffffff;
			bisectors[n2] = 0xffffffffffffffff;
		}
	}
#endif
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void MergeNeighborsMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count || XYZ.x >= MERGEMAX)
		return;

	const uint			n0	= MergeList[XYZ.x * 4 + 0];
	const uint			n1  = MergeList[XYZ.x * 4 + 1];
	const Neighborset	ns0	= neighbors[n0];
	const uint64_t		b	= bisectors[n0];

	GroupMemoryBarrierWithGroupSync();
	
	const uint command0		= commands[n0];
	const uint command1		= commands[n1];
	
	if ((command0 & (MERGEEDGE | SPLITCOMMANDMASK)) == MERGEEDGE && (command1 & (MERGE | SPLITCOMMANDMASK)) == MERGE)
	{
		EvaluateParentNeighbors_EDGE(n0, n1);
		return;
	}

	const uint n2 = MergeList[XYZ.x * 4 + 2];
	const uint n3 = MergeList[XYZ.x * 4 + 3];

	if (n2 == INVALIDALLOCATION || n3 == INVALIDALLOCATION)
		return;

	const uint command2 = commands[n2];
    const uint command3 = commands[n3];

	if ((command0 & (MERGEQUAD | SPLITCOMMANDMASK)) == MERGEQUAD &&
	    (command1 & (MERGE | SPLITCOMMANDMASK)) == MERGE &&
		(command2 & (MERGE | SPLITCOMMANDMASK)) == MERGE && 
		(command3 & (MERGE | SPLITCOMMANDMASK)) == MERGE)
	{
		EvaluateParentNeighbors_QUAD(n0, n1, n3, n2);
		return;
	}
}
