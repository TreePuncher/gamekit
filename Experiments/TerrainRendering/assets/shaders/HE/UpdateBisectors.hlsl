#include "CBT\CBT.hlsl"

[[fk::BeginRootSignatureDef(id=rootsig1)]]
[[fk::DescriptorSet(UAVStructured(num=3) SRVStructured(num=2))]]

struct HalfEdgeVertex
{
	float3			xyz;
	uint8_t4_packed rgba;
	float2			UV;
};

[[fk::RWStructured(id=counters, binding=0, type=uint)]]
[[fk::RWStructured(id=commands, binding=1, type=uint)]]
[[fk::RWStructured(id=SplitList, binding=2, type=uint)]]
[[fk::RWStructured(id=MergeList, binding=3, type=uint)]]
[[fk::RWStructured(id=allocationTable, binding=4, type=uint3)]]
[[fk::RWStructured(id=NextList, binding=5, type=uint)]]

[[fk::RWStructured(id=bisectors, binding=0, set=0, type=uint64_t)]]
[[fk::RWStructured(id=neighbors, binding=1, set=0, type=uint3)]]
[[fk::RWStructured(id=cbt, binding=2, set=0, type=uint)]]

[[fk::StructuredBuffer(id=vertexBuffer, binding=2, set=0, type=HalfEdgeVertex)]]
[[fk::StructuredBuffer(id=indexes, binding=3, set=0, type=uint3)]]

#define KEEP 0
#define MIDDLESPLIT 1
#define RIGHTSPLIT 3
#define LEFTSPLIT 5
#define DOUBLESPLIT 7
#define SPLITCOMMANDMASK 0b00000111

#define SCHEDULED 0x1 << 30
#define MERGE -1

#define GROUPSIZE 64

#define SplitCounter 0
#define AllocationCounter 1
#define AllocationStart 2
#define NextListCounter 3

#define INVALIDALLOCATION 0xffffffff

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
uint32_t Allocate(TY CBTBuffer, uint idx)
{
	const uint allocationIdx = DecodeIthZeroBitID(CBTBuffer, 14, idx);
	SetBit(CBTBuffer, allocationIdx, 1, 14);
	return allocationIdx;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ResetCommands(uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x < 32)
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
void ClassifyMain(uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count)
		return;
	
	uint32_t id = DecodeBitIdx(cbt, 14, XYZ.x);
	uint64_t b = bisectors[id];

	const uint d					= (log2(b) + (depthMax - depth0)) - depthMax;
	const uint64_t end				= (b >> d);
	const uint64_t bisectorID		= end - (1 << depth0);
	const uint bisectorNeighbors	= neighbors[id];

	if (id == 0 && d < 2)
	{
		if (bisectorNeighbors.x == 0xffffffff)
		{
			InterlockedOr(commands[id], MIDDLESPLIT | SCHEDULED);
		}
		else
		{
			const uint3 twinNeighbors = neighbors[bisectorNeighbors.x];
			if (twinNeighbors.y == id) // Left Split
			{
				InterlockedOr(commands[id], MIDDLESPLIT | SCHEDULED);
				InterlockedOr(commands[bisectorNeighbors.x], RIGHTSPLIT);
			}
			else if (twinNeighbors.x == id) // Right Split
			{
				InterlockedOr(commands[id], MIDDLESPLIT | SCHEDULED);
				InterlockedOr(commands[bisectorNeighbors.x], LEFTSPLIT);
			}
		}

		uint idx = 0;
		InterlockedAdd(counters[SplitCounter], 1, idx);
		SplitList[idx] = id;

		const uint maxAllocation = 3 * d + 4;
	}
}


void AllocateForSplit(uint id, uint command)
{
	if ((command & SPLITCOMMANDMASK) == MIDDLESPLIT)
	{
		const uint alloc = Reserve(cbt, 1);
		uint3 allocations;
		allocations.x = alloc; //Allocate(cbt, alloc);
		allocations.y = 0xffffffff;
		allocations.z = 0xffffffff;
		allocationTable[id] = allocations;
	}
	if ((command & SPLITCOMMANDMASK) == LEFTSPLIT)
	{
		const uint alloc = Reserve(cbt, 2);

		uint3 allocations;
		allocations.x = alloc + 0;//Allocate(cbt, alloc + 0);
		allocations.y = alloc + 1;//Allocate(cbt, alloc + 1);
		allocations.z = 0xffffffff;
		//allocationTable[id] = allocations;
	}
	if ((command & SPLITCOMMANDMASK) == RIGHTSPLIT)
	{
		const uint alloc = Reserve(cbt, 2);

		uint3 allocations;
		allocations.x = alloc + 0; //Allocate(cbt, alloc + 0);
		allocations.y = alloc + 1; //Allocate(cbt, alloc + 1);
		allocations.z = 0xffffffff;
		allocationTable[id] = allocations;
	}
	if ((command & SPLITCOMMANDMASK) == DOUBLESPLIT)
	{
		const uint alloc = Reserve(cbt, 3);

		uint3 allocations;
		allocations.x = alloc + 0;
		allocations.y = alloc + 1;
		allocations.z = alloc + 2;
	    //allocationTable[id] = allocations;
	}
}


[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void ReserveMain(uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x < count)
	{
		const uint id = SplitList[XYZ.x];
		const uint command = commands[id];
		const uint3 bisectorNeighbors = neighbors[id];

		AllocateForSplit(id, command);

		if (bisectorNeighbors.x == INVALIDALLOCATION)
		{
			uint idx;
			InterlockedAdd(counters[NextListCounter], 1, idx);
			NextList[idx] = id;
			return;
		}

		uint neighborCommand = commands[bisectorNeighbors.x];
		bool neighborScheduled = neighborCommand & SCHEDULED;
		if (neighborScheduled == false)
		{
			uint prior = 0;
			InterlockedOr(commands[bisectorNeighbors.x], SCHEDULED, prior);

			if ((prior & SCHEDULED) == false)
			{
				AllocateForSplit(bisectorNeighbors.x, neighborCommand);
				uint idx = 0;
				InterlockedAdd(counters[NextListCounter], 2, idx);
				NextList[idx + 0] = id;
				NextList[idx + 1] = bisectorNeighbors.x;
			}
		}

	}
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void BisectMain(uint3 XYZ : SV_DispatchThreadID) // Realize allocations, change reserves i nthe allocationTable into allocations
{
	if (XYZ.x < count)
	{
		const uint32_t id	= NextList[XYZ.x];
		const uint command	= commands[id] & SPLITCOMMANDMASK;

		if (command == MIDDLESPLIT)
		{
			const uint bisector				= bisectors[id];
			const uint3 bisectorNeighbors	= neighbors[id];
			const uint3 reserve				= allocationTable[id];
			const uint newNeighbor			= Allocate(cbt, reserve.x);

			bisectors[id]			= bisector * 2;
			bisectors[newNeighbor]	= bisector * 2 + 1;
			neighbors[id]			= uint3(bisectorNeighbors.z, bisectorNeighbors.x, newNeighbor);
			neighbors[newNeighbor]	= uint3(bisectorNeighbors.y, id, bisectorNeighbors.x);

			allocationTable[id] = uint3(newNeighbor, INVALIDALLOCATION, INVALIDALLOCATION);
		}
		else if (command == RIGHTSPLIT)
		{
			const uint bisector				= bisectors[id];
			const uint3 bisectorNeighbors	= neighbors[id];
			const uint3 reserve				= allocationTable[id];
			const uint neighbor0			= Allocate(cbt, reserve.x);
			const uint neighbor1			= Allocate(cbt, reserve.y);

			bisectors[id]			= bisector * 2;
			bisectors[neighbor0]	= (bisector * 2 + 1) * 2 + 0;
			bisectors[neighbor1]	= (bisector * 2 + 1) * 2 + 1;
			//neighbors[id]			= uint3(bisectorNeighbors.z, bisectorNeighbors.x, neighbor0);
			//neighbors[neighbor0]	= uint3(bisectorNeighbors.y, id, bisectorNeighbors.x);

			allocationTable[id] = uint3(neighbor0, neighbor1, INVALIDALLOCATION);
		}
	}
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void NeighborUpdateMain(uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x < count)
	{
		const uint id					= NextList[XYZ.x];
		const uint3 alloc				= allocationTable[id];
		const uint3 bisectorNeighbors	= neighbors[alloc.x];
		
		if (bisectorNeighbors.x != INVALIDALLOCATION)
		{
			const uint3 n0 = neighbors[bisectorNeighbors.x];
			if (n0.x == id)
			{
				neighbors[bisectorNeighbors.x].x = alloc.x;
			}
			if (n0.y == id)
			{
				neighbors[bisectorNeighbors.x].y = alloc.x;
			}
			if (n0.z == id)
			{
				neighbors[bisectorNeighbors.x].z = alloc.x;
			}
		}
		if (bisectorNeighbors.y != INVALIDALLOCATION)
		{
			const uint3 n1 = neighbors[bisectorNeighbors.y];
			if (n1.x == id)
			{
				neighbors[bisectorNeighbors.y].x = alloc.x;
			}
			if (n1.y == id)
			{
				neighbors[bisectorNeighbors.y].y = alloc.x;
			}
			if (n1.z == id)
			{
				neighbors[bisectorNeighbors.y].y = alloc.x;
			}
		}
		if (bisectorNeighbors.z != INVALIDALLOCATION)
		{
			const uint3 n2 = neighbors[bisectorNeighbors.z];
			//if (n0.x == id)
			//{
			//	neighbors[n].x = alloc.x;
			//}
			//if (n0.y == id)
			//{
			//	neighbors[n].y = alloc.x;
			//}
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

