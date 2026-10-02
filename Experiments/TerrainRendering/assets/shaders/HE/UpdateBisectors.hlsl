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
[[fk::RWStructured(id=allocationTable, binding=4, type=uint3)]]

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
	if (((1 << 14) - 1) > allocations + count)
	{
		uint alloc = INVALIDALLOCATION;
		InterlockedAdd(counters[AllocationCounter], count, alloc);

		return alloc;
	}

	return INVALIDALLOCATION;
}

template<typename TY>
uint32_t Allocate(TY CBTBuffer, const uint idx)
{
	const uint allocationIdx = DecodeIthZeroBitID(CBTBuffer, 14, idx);
	SetBit(CBTBuffer, allocationIdx, 1, 14);
	return allocationIdx;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ResetCommands(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x < GROUPSIZE)
	{
		if (XYZ.x == AllocationStart)
			counters[AllocationStart] = GetHeapValue(cbt, 14, 1);
		else
			counters[XYZ.x] = 0;
	}
	
	if (XYZ.x < count)
		commands[XYZ.x] = 0;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ClassifyMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count)
		return;
	
	uint32_t id = DecodeBitIdx(cbt, 14, XYZ.x);
	uint64_t b = bisectors[id];

    const uint        d                 = (log2(b) + (depthMax - depth0)) - depthMax;
    const uint64_t    end               = (b >> d);
    const uint64_t    bisectorID        = end - (1 << depth0);
    const Neighborset bisectorNeighbors = neighbors[id];

	uint c = 0;
	uint thisCommand	= 0xffffffff;
	uint twinCommand	= 0xffffffff;

    if (id == 0 && d < 42)
    {
        InterlockedOr(commands[id], MIDDLESPLIT | SCHEDULED, thisCommand);

        // Check for twin
        if (bisectorNeighbors.twin != 0xffffffff)
        {	
            const Neighborset twinNeighbors = neighbors[bisectorNeighbors.twin];
            if (twinNeighbors.next == id) // Right Split
				InterlockedOr(commands[bisectorNeighbors.twin], RIGHTSPLIT | SCHEDULED, twinCommand);
            else if (twinNeighbors.prev == id) // Left Split
				InterlockedOr(commands[bisectorNeighbors.twin], LEFTSPLIT | SCHEDULED, twinCommand);
		}
    }
		
	uint reserve = 0;
	reserve += (thisCommand & SCHEDULED) == 0;
	reserve += (twinCommand & SCHEDULED) == 0;
	uint idx = 0;
	InterlockedAdd(counters[SplitCounter], reserve, idx);

	if ((thisCommand & SCHEDULED) == 0)
		SplitList[idx++] = id;
	if ((twinCommand & SCHEDULED) == 0)
		SplitList[idx++] = bisectorNeighbors.twin;

	const uint maxAllocation = 3 * d + 4;
}


void AllocateForSplit(const uint id, const uint command)
{
	if ((command & SPLITCOMMANDMASK) == MIDDLESPLIT)
	{
		const uint reserve = Reserve(cbt, 1);
		uint3 allocations;
		allocations.x = reserve;
		allocations.y = 0xffffffff;
		allocations.z = 0xffffffff;
		allocationTable[id] = allocations;
	}
	if ((command & SPLITCOMMANDMASK) == LEFTSPLIT || (command & SPLITCOMMANDMASK) == RIGHTSPLIT)
	{
		const uint reserve = Reserve(cbt, 2);

		uint3 allocations;
		allocations.x = reserve + 0;
		allocations.y = reserve + 1;
		allocations.z = 0xffffffff;
		allocationTable[id] = allocations;
	}
	if ((command & SPLITCOMMANDMASK) == DOUBLESPLIT)
	{
		const uint reserve = Reserve(cbt, 3);

		uint3 allocations;
		allocations.x = reserve + 0;
		allocations.y = reserve + 1;
		allocations.z = reserve + 2;
	    allocationTable[id] = allocations;
	}
}


[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ReserveMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count)
		return;

	const uint id					= SplitList[XYZ.x];

	if (id == INVALIDALLOCATION)
		return;

	const uint command				= commands[id];

	AllocateForSplit(id, command);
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
	neighborSet.prev = parentNeighborSet.twin; // correct neighbor pointer unknown!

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
		const uint3 reserve					= allocationTable[id];
		const uint newNeighbor				= Allocate(cbt, reserve.x);

		bisectors[id]			= bisector * 2;
		bisectors[newNeighbor]	= bisector * 2 + 1;
		neighbors[id]			= EvaluateNeighborN0(parentNeighbors, newNeighbor, id);
		neighbors[newNeighbor]	= EvaluateNeighborN1(parentNeighbors, id, newNeighbor);

		allocationTable[id] = uint3(newNeighbor, INVALIDALLOCATION, INVALIDALLOCATION);
	}
	else if (command == RIGHTSPLIT)
    {
        const uint64_t    bisector        = bisectors[id];
        const Neighborset parentNeighbors = neighbors[id];
        const uint3       reserve         = allocationTable[id];
        const uint        neighbor0       = Allocate(cbt, reserve.x);
        const uint        neighbor1       = Allocate(cbt, reserve.y);

        bisectors[id]        = (bisector * 2 + 0);
        bisectors[neighbor0] = (bisector * 2 + 1) * 2 + 0;
        bisectors[neighbor1] = (bisector * 2 + 1) * 2 + 1;

        Neighborset ns0		= EvaluateNeighborN0(parentNeighbors, neighbor0, id);
        Neighborset ns1		= EvaluateNeighborN1(parentNeighbors, id, neighbor0);

        neighbors[id]        = ns0;
        neighbors[neighbor0] = EvaluateNeighborN0(ns1, neighbor1, neighbor0);
        neighbors[neighbor1] = EvaluateNeighborN1(ns1, neighbor0, neighbor1);

        allocationTable[id] = uint3(neighbor0, neighbor1, INVALIDALLOCATION);
	}
	else if (command == LEFTSPLIT)
	{
		const uint64_t	  bisector		  = bisectors[id];
        const Neighborset parentNeighbors = neighbors[id];
        const uint3       reserve         = allocationTable[id];
        const uint        neighbor0       = Allocate(cbt, reserve.x);
        const uint        neighbor1       = Allocate(cbt, reserve.y);
		
        bisectors[id]        = (bisector * 2 + 1);
        bisectors[neighbor0] = (bisector * 2 + 0) * 2 + 0;
        bisectors[neighbor1] = (bisector * 2 + 0) * 2 + 1;
        neighbors[id]        = EmptyNeighborset();
        neighbors[neighbor0] = EmptyNeighborset();
		neighbors[neighbor1] = EmptyNeighborset();
		allocationTable[id]  = uint3(INVALIDALLOCATION, INVALIDALLOCATION, INVALIDALLOCATION);
	}
	else if (command == DOUBLESPLIT)
	{
		return;
		const uint64_t    bisector		  = bisectors[id];
        const Neighborset parentNeighbors = neighbors[id];
        const uint3       reserve         = allocationTable[id];
        const uint        neighbor0       = Allocate(cbt, reserve.x);
        const uint        neighbor1       = Allocate(cbt, reserve.y);
        const uint        neighbor2       = Allocate(cbt, reserve.z);

        bisectors[id]        = (bisector * 2 + 0) * 2 + 0;
        bisectors[neighbor0] = (bisector * 2 + 0) * 2 + 1;
        bisectors[neighbor1] = (bisector * 2 + 1) * 2 + 0;
        bisectors[neighbor2] = (bisector * 2 + 1) * 2 + 1;
        neighbors[id]        = EmptyNeighborset();
        neighbors[neighbor0] = EmptyNeighborset();
        neighbors[neighbor1] = EmptyNeighborset();
		neighbors[neighbor2] = EmptyNeighborset();
        allocationTable[id]  = uint3(neighbor0, neighbor1, neighbor2);
	}
}

void UpdateNeighboars(in const uint id, in const uint parent)
{
	if (id == INVALIDALLOCATION)
		return;

	const Neighborset bisectorNeighbors = neighbors[id];
	
	if (bisectorNeighbors.twin != INVALIDALLOCATION)
	{
		const Neighborset n = neighbors[bisectorNeighbors.twin];
		if (n.twin == parent)
			neighbors[bisectorNeighbors.twin].twin = id;
		if (n.next == parent)
			neighbors[bisectorNeighbors.twin].next = id;
		if (n.prev == parent)
			neighbors[bisectorNeighbors.twin].prev = id;
	}
	if (bisectorNeighbors.next != INVALIDALLOCATION)
	{
		const Neighborset n = neighbors[bisectorNeighbors.next];
		if (n.twin == parent)
			neighbors[bisectorNeighbors.next].twin = id;
		if (n.next == parent)
			neighbors[bisectorNeighbors.next].next = id;
		if (n.prev == parent)
			neighbors[bisectorNeighbors.next].prev = id;
	}
	if (bisectorNeighbors.prev != INVALIDALLOCATION)
	{
		const Neighborset n = neighbors[bisectorNeighbors.prev];
		if (n.twin == parent)
			neighbors[bisectorNeighbors.prev].twin = id;
		if (n.next == parent)
			neighbors[bisectorNeighbors.prev].next = id;
		if (n.prev == parent)
			neighbors[bisectorNeighbors.prev].prev = id;
	}
}

void Adjust(uint c, uint ID, uint thisID)
{
    
}

void AdjustNeighbor(in const uint neighborID, in const uint staleID, in const uint thisID)
{
	const Neighborset N_ns = neighbors[neighborID];

	if (N_ns.prev == staleID)
		neighbors[neighborID].prev = thisID;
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

    const uint3 allocations = allocationTable[id];

    for (uint i = 0; i < 3; i++)
    {
        const uint a = allocations[i];
		if (a == INVALIDALLOCATION)
			return;

        Neighborset ns = neighbors[a];
        if (ns.twin != INVALIDALLOCATION && ns.twin != id)
        {
            uint c = commands[ns.twin];
            if (isSplit(c))
            {
				InterlockedAdd(counters[10], 1);

                switch (c & SPLITCOMMANDMASK)
                {
                case MIDDLESPLIT:
                    InterlockedAdd(counters[10], 2);
                    break;
                case LEFTSPLIT:
                    InterlockedAdd(counters[10], 4);
                    break;
                case RIGHTSPLIT:
                    {
                        InterlockedAdd(counters[10], 1);
                    }
                    break;
                case DOUBLESPLIT:
                    InterlockedAdd(counters[10], 5);
                    break;
                }
            }
            else
                AdjustNeighbor(ns.twin, id, a);
        }
		if (ns.next != INVALIDALLOCATION && ns.next != id)
		{
			uint c = commands[ns.next];
			if (isSplit(c))
			{
				InterlockedAdd(counters[10], 1);

				switch (c & SPLITCOMMANDMASK)
				{
					case MIDDLESPLIT:
						AdjustNeighbor(ns.next, id, a);
						break;
					case LEFTSPLIT:
						InterlockedAdd(counters[10], 6);

						break;
					case RIGHTSPLIT:
                    {
                        AdjustNeighbor(allocationTable[ns.next][0], id, a);
                    }	break;
					case DOUBLESPLIT:
						InterlockedAdd(counters[10], 7);
						break;
				}
			}
			else
				AdjustNeighbor(ns.next, id, allocations.x);
		}
		if (ns.prev != INVALIDALLOCATION && ns.prev != id)
		{
			uint c = commands[ns.prev];
			if (isSplit(c))
			{
				InterlockedAdd(counters[10], 1);

				switch (c & SPLITCOMMANDMASK)
				{
					case MIDDLESPLIT:
						InterlockedAdd(counters[10], 5);

						break;
					case LEFTSPLIT:
						InterlockedAdd(counters[10], 6);

						break;
					case RIGHTSPLIT:
                    {
						AdjustNeighbor(allocationTable[ns.prev][0], id, a);
					}
					break;
					case DOUBLESPLIT:
						InterlockedAdd(counters[10], 7);
						break;
				}
			}
			else
				AdjustNeighbor(ns.prev, id, a);
		}
	}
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

