#include "CBT\CBT.hlsl"

#define KEEP 0
#define SPLIT 0x01
#define SPLITCOMMANDMASK 0x3
#define MERGE 0x08
#define MERGEEDGE 0x10
#define MERGEQUAD 0x20
#define MERGECOMMITED 0x40
#define MERGEMASK (0x08|0x10|0x20)
#define SCHEDULED 0x1 << 30

#define GROUPSIZE 64
#define ALLOCATORDEPTH 17
#define MERGEMAX 1024 * 64
//#define ALLOCATIONMAX 27
#define ALLOCATIONMAX 1024 * 128

#define SplitCounter 0
#define AllocationCounter 1
#define AllocationStart 2
#define NextListCounter 3
#define MergeCounter 4

#define INVALIDALLOCATION 0xffffffff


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

struct Plane
{
	float4 n;
	float4 o;
};

struct Frustum
{
	Plane planes[6];
};

struct AABB
{
	float3 min;
	float3 max;
};

struct Allocation
{
	uint idx;
	uint edge; // edge to patch
};

[[fk::RWStructured(id=bisectors, binding=0, set=0, type=uint64_t)]]
[[fk::RWStructured(id=neighbors, binding=1, set=0, type=Neighborset)]]
[[fk::RWStructured(id=cbt, binding=2, set=0, type=uint)]]

[[fk::RWStructured(id=counters, binding=0, type=uint)]]
[[fk::RWStructured(id=commands, binding=1, type=uint)]]

[[fk::RWStructured(id=SplitList, binding=2, type=uint)]]
[[fk::RWStructured(id=MergeList, binding=3, type=uint)]]
[[fk::RWStructured(id=allocationTable, binding=4, type=Allocation)]]

[[fk::StructuredBuffer(id=vertexBuffer, binding=0, type=HalfEdgeVertex)]]
[[fk::StructuredBuffer(id=indexes, binding=1, type=uint)]]



bool isSplit(uint32_t command)
{
	return (command & SPLITCOMMANDMASK) != 0;
}

[[fk::CBV(binding=0)]]
{
	//Frustum f;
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
	if (allocationIdx < ALLOCATIONMAX)
		SetBit(CBTBuffer, allocationIdx, 1, ALLOCATORDEPTH);

	return (allocationIdx < ALLOCATIONMAX) ? allocationIdx : INVALIDALLOCATION;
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
	{
	    uint32_t id = DecodeBitIdx(cbt, ALLOCATORDEPTH, XYZ.x);
		commands[id] = 0;
	}
}

bool Intersects(const in Frustum frustum, const in AABB aabb)
{
	int Result = 1;

	for (int I = 0; I < 6; ++I)
	{
		float px = (frustum.planes[I].n.x >= 0.0f) ? aabb.min.x : aabb.max.x;
		float py = (frustum.planes[I].n.y >= 0.0f) ? aabb.min.y : aabb.max.y;
		float pz = (frustum.planes[I].n.z >= 0.0f) ? aabb.min.z : aabb.max.z;

		float3 pV = float3(px, py, pz) - frustum.planes[I].o;
		float dP = dot(frustum.planes[I].n, pV);

		if (dP >= 0)
			return false;
	}

	return true;
}


bool Intersects(const in Frustum frustum, const in float3x3 tri)
{
	AABB aabb;
	aabb.min = float3(
		min(min(tri[0].x, tri[1].x), tri[2].x),
		min(min(tri[0].y, tri[1].y), tri[2].y),
		min(min(tri[0].z, tri[1].z), tri[2].z));

	aabb.max = float3(
		max(max(tri[0].x, tri[1].x), tri[2].x),
		max(max(tri[0].y, tri[1].y), tri[2].y),
		max(max(tri[0].z, tri[1].z), tri[2].z));
	
	return Intersects(frustum, aabb);
}


float TriangleLevelOfDetail_Perspective(in const float3x3 verts /*, in const Frustum f*/)
{
	if (verts[0].z > 0.0 && verts[1].z > 0.0 && verts[2].z > -0.0)
		return -100.0f;
	
	float3 n = cross(normalize(verts[0] - verts[1]), normalize(verts[0] - verts[2]));
	
	if (dot(n, float3(0, 0, -1)) > -0.2)
		return -100.0f;

	float4 vp0 = mul(Proj, float4(verts[0], 1));
	float4 vp1 = mul(Proj, float4(verts[1], 1));
	float4 vp2 = mul(Proj, float4(verts[2], 1));

	vp0.xyz /= vp0.w;
	vp1.xyz /= vp1.w;
	vp2.xyz /= vp2.w;
	
	bool t0 = (vp0.x > 1.0 || vp0.y > 1.0 || vp0.x < -1.0 || vp0.y < -1.0);
	bool t1 = (vp1.x > 1.0 || vp1.y > 1.0 || vp1.x < -1.0 || vp1.y < -1.0);
	bool t2 = (vp2.x > 1.0 || vp2.y > 1.0 || vp2.x < -1.0 || vp2.y < -1.0);

	if (t0 && t1 && t2)
		return -100.0f;
	
	const float3 v0 = verts[0];
	const float3 v2 = verts[2];
	
	const float3 edgeCenter = (v0 + v2) / 2;
	const float3 edgeVector = (v2 - v0);
	const float distanceToEdgeSqr = dot(edgeCenter, edgeCenter);
	const float edgeLengthSqr = dot(edgeVector, edgeVector);

	//return 16.04509354 + log2(edgeLengthSqr / distanceToEdgeSqr);
	return 12.04509354 + log2(edgeLengthSqr / distanceToEdgeSqr);
}

void Schedule(in const uint twin0, in const uint twin1)
{
	uint command0 = 0xffffffff;
	uint command1 = 0xffffffff;

	InterlockedOr(commands[twin0], SPLIT | SCHEDULED, command0);
	InterlockedOr(commands[twin1], SPLIT | SCHEDULED, command1);

	uint reserve = 0;
	reserve += (command0 & SCHEDULED) == 0;
	reserve += (command1 & SCHEDULED) == 0;
	uint idx = 0;
	InterlockedAdd(counters[SplitCounter], reserve, idx);

	if ((command0 & SCHEDULED) == 0)
		SplitList[idx++] = twin0;
	if ((command1 & SCHEDULED) == 0)
		SplitList[idx++] = twin1;
}

float3 SubtractDemote(float3 lhs_low, float3 lhs_high, float3 rhs_low, float3 rhs_high)
{
	precise float3 high = lhs_high - rhs_high;
	precise float3 low = lhs_low - rhs_low;

	return high + low;
}


float3x3 CalculateM(in const uint64_t b)
{
	const uint64_t d = (log2(b) + (63 - depth0)) - 63;
	
	static float3x3 m0 =
	    float3x3(
			1, 0, 0,
			0, 0, 1,
			0.5f, 0.5f, 0
	    );

	static float3x3 m1 =
	    float3x3(
			0, 0, 1,
			0, 1, 0,
			0.5f, 0.5f, 0
	    );

	float3x3 m =
		(d & 0x01) == 0 ?
            float3x3(
			        1, 0, 0,
			        0, 1, 0,
			        0, 0, 1) :
            float3x3(
			        1, 0, 0,
			        0, 0, 1,
			        0, 1, 0);

	const uint64_t end = (b >> d);
	const uint64_t halfEdgeID = end - (1 << depth0);

	uint64_t h = b;
	while (h != end && h > 0)
	{
		bool b = h & 0x01;
		m = mul(m, b ? m1 : m0);
		h = h / 2;
	}
	
	return m;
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

	const float3x3 m = CalculateM(b);
	const float3 o = SubtractDemote(posLow, posHigh, CameraPOSl, CameraPOSh);
                   
	const uint i0 = indexes[(3 * halfEdgeID + 0)];
	const uint i1 = indexes[(3 * halfEdgeID + 1)];
	const uint i2 = indexes[(3 * halfEdgeID + 2)];
	 
	float3 POS_WS[3];
	POS_WS[0] = mul(WT, vertexBuffer[i0].xyz);
	POS_WS[1] = mul(WT, vertexBuffer[i1].xyz);
	POS_WS[2] = mul(WT, vertexBuffer[i2].xyz);

    //POS_WS[0] = float4(vertexBuffer[i0].xyz, 1.0f);
	//POS_WS[1] = float4(vertexBuffer[i1].xyz, 1.0f);
	//POS_WS[2] = float4(vertexBuffer[i2].xyz, 1.0f);

	//const float3x3 posM =
	//	mul(m,
	//	    float3x3(
	//			mul(View, POS_WS[i0]).xyz,
	//			mul(View, POS_WS[i1]).xyz,   
    //            mul(View, POS_WS[i2]).xyz));       

	float3x3 posM =
		mul(m,
		    float3x3(
				POS_WS[0],
				POS_WS[1],
                POS_WS[2]));

	posM[0] = mul(View, float4((posM[0]) * 500.0f + o, 1));
	posM[1] = mul(View, float4((posM[1]) * 500.0f + o, 1));
	posM[2] = mul(View, float4((posM[2]) * 500.0f + o, 1));
	const float detailLevel = TriangleLevelOfDetail_Perspective(posM);

	if ((debug == 0 && d < (63 - depth0) && detailLevel > 1.0) ||
	    (debug == 0x01 && (d < (63 - depth0)))
	)
	{ // check for split-ability
		uint target0 = id;

		for (uint i = 0; i < 10; i++)
		{
			uint twin0 = neighbors[target0].twin;

			if (0xffffffff == twin0)
			{ // Edge
				int currentAllocation = 0;
				InterlockedAdd(counters[AllocationStart], 1, currentAllocation);
				if ((currentAllocation + 1) >= ALLOCATIONMAX)
					return;
				
				uint command0 = 0xffffffff;
				InterlockedOr(commands[target0], SPLIT | SCHEDULED, command0);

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
					InterlockedAdd(counters[AllocationStart], 4, currentAllocation);
					if ((currentAllocation + 2) >= ALLOCATIONMAX)
						return;

					Schedule(twin0, twin1);

					return;
				}
				else
					target0 = twin0;
			}
		}
	}
	else if (
	    debug == 0 && (d > 0 && detailLevel < -1.0f) ||
	    (d > 0 && (debug == 0x02)) ||
		(d > 0 && (debug == 0x04)))
	{
		const Neighborset ns = neighbors[id];
		const bool bit = b & 0x01;
		const uint n0 = id;
		const uint n1 = bit ? ns.prev : ns.next;
		const uint n2 = bit ? ns.next : ns.prev;

		if (n1 == INVALIDALLOCATION)
			return;

		uint64_t bs0 = bisectors[n0];
		uint64_t bs1 = bisectors[n1];

		if ((bs0 / 2 == bs1 / 2) && n0 < n1)
		{
			if (n2 == INVALIDALLOCATION)
			{
				uint index = 0xffffffff;
				InterlockedAdd(counters[MergeCounter], 1, index);

				if (index < MERGEMAX)
				{
					MergeList[4 * index + 0] = bs0 < bs1 ? n0 : n1;
					MergeList[4 * index + 1] = bs0 < bs1 ? n1 : n0;
					MergeList[4 * index + 2] = INVALIDALLOCATION;
					MergeList[4 * index + 3] = INVALIDALLOCATION;
					InterlockedOr(commands[bs0 < bs1 ? n0 : n1], MERGEEDGE | MERGE);
					InterlockedOr(commands[bs0 < bs1 ? n1 : n0], MERGE);
					return;
				}
				else
				{
					InterlockedOr(commands[n0], MERGE);
					return;
				}
				InterlockedOr(commands[n0], MERGE);
				return;
			}

			const uint64_t bs2 = bisectors[n2];
			if (uint(log2(bs2)) == uint(log2(bs0)) && 
			    (n0 < n1) && (n0 < n2))
			{
				const uint n3 = bit ? neighbors[n2].next : neighbors[n2].prev;

				if (n0 < n3 && n3 != INVALIDALLOCATION)
				{
					const uint64_t bs2 = bisectors[n2];
					const uint64_t bs3 = bisectors[n3];

					if ((bs2 / 2) == (bs3 / 2))
					{
						uint index = 0xffffffff;
						InterlockedAdd(counters[MergeCounter], 1, index);
						if (index < MERGEMAX)
						{
							MergeList[4 * index + 0] = bs0 < bs1 ? n0 : n1;
							MergeList[4 * index + 1] = bs0 < bs1 ? n1 : n0;
							MergeList[4 * index + 2] = bs2 < bs3 ? n3 : n2;
							MergeList[4 * index + 3] = bs2 < bs3 ? n2 : n3;
							InterlockedOr(commands[bs0 < bs1 ? n0 : n1], MERGEQUAD | MERGE);
							InterlockedOr(commands[bs0 < bs1 ? n1 : n0], MERGE);
							InterlockedOr(commands[n2], MERGE);
							InterlockedOr(commands[n3], MERGE);
						}
						else
							InterlockedOr(commands[n0], MERGE);
					}
					else 
					    InterlockedOr(commands[n0], MERGE);
				}
				else
					InterlockedOr(commands[n0], MERGE);
			}
			else 
				InterlockedOr(commands[n0], MERGE);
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

    uint allocation = Allocate(cbt, XYZ.x);
	Allocation a;
	a.idx	= allocation;
	a.edge	= INVALIDALLOCATION;
	allocationTable[id] = a;

	if (allocation == INVALIDALLOCATION)
		commands[id] = 0;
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
	const uint twinCommand =
		(parentNeighborSet.twin != INVALIDALLOCATION) ? commands[parentNeighborSet.twin] & SPLITCOMMANDMASK : 0;
	
	Neighborset neighborSet;
	neighborSet.next = pair;
	neighborSet.prev = twinCommand == 0 ? parentNeighborSet.twin : allocationTable[parentNeighborSet.twin].idx;
	neighborSet.twin = parentNeighborSet.prev;

    return neighborSet;
}

Neighborset EvaluateNeighborN1(in const Neighborset parentNeighborSet, in const uint pair, const uint thisIdx)
{
	Neighborset neighborSet;
	neighborSet.next = parentNeighborSet.twin != INVALIDALLOCATION ? parentNeighborSet.twin : INVALIDALLOCATION;
	neighborSet.prev = pair;
	neighborSet.twin = parentNeighborSet.next;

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

	if (command == SPLIT)
	{
		const uint64_t bisector				= bisectors[id];
		const Neighborset parentNeighbors	= neighbors[id];
		const uint64_t twinBisector			= parentNeighbors.twin != INVALIDALLOCATION ? bisectors[parentNeighbors.twin] : 0xffffffffffffffff;
		Allocation newNeighbor				= allocationTable[id];
		
		if (newNeighbor.idx == INVALIDALLOCATION)
			commands[id] = 0;

		bisectors[id]				= bisector * 2;
		bisectors[newNeighbor.idx]	= bisector * 2 + 1;

		neighbors[id] = EvaluateNeighborN0(parentNeighbors, newNeighbor.idx, id);
		Neighborset neighborSet;
		neighborSet.next = parentNeighbors.twin;
		neighborSet.prev = id;
		neighborSet.twin = parentNeighbors.next;

		neighbors[newNeighbor.idx] = neighborSet;

		allocationTable[id].edge	= parentNeighbors.next;
	    commands[newNeighbor.idx]	= SPLITCOMMANDMASK;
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
	const uint command = commands[id] & SPLIT;
	
	if (id == INVALIDALLOCATION || command == 0)
		return;

    const Allocation a = allocationTable[id];

	if (a.idx == INVALIDALLOCATION)
		return;

	if (a.edge != INVALIDALLOCATION && a.edge != id)
	{
		AdjustNeighbor(a.edge, id, a.idx);

		const uint twinCommand = commands[a.edge] & SPLIT;
		if (twinCommand != 0)
		{
			const uint twin = allocationTable[a.edge].idx;
			AdjustNeighbor(twin, id, a.idx);
		}
	}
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


[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void MergeMain(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count || XYZ.x >= MERGEMAX)
		return;

	const uint n0 = MergeList[XYZ.x * 4 + 0];
	const uint command0 = commands[n0];
	if ((command0 & (MERGEEDGE | SPLITCOMMANDMASK)) == MERGEEDGE)
	{
		const uint n1		= MergeList[XYZ.x * 4 + 1];
		const uint command1	= commands[n1];

		if ((command1 & (MERGE | SPLITCOMMANDMASK)) == MERGE)
		{
			const uint64_t b = bisectors[n0];

			bisectors[n0] = b / 2;
			bisectors[n1] = 0xffffffffffffffff;

			const uint next = neighbors[n1].twin;
			const uint prev = neighbors[n0].twin;
			const uint twin = 0xffffffff;
			neighbors[n0].next = next;
			neighbors[n0].prev = prev;
			neighbors[n0].twin = twin;

			Allocation a;
			a.idx	= n0;
			a.edge	= n1;
			allocationTable[n1] = a;
			allocationTable[n0] = a;
			Free(cbt, n1);

			commands[n0] = MERGEEDGE | MERGECOMMITED;
			commands[n1] = MERGECOMMITED;
		}
		else
		{
			commands[n0] = 0;
			commands[n1] = 0;
		}
		return;
	}
	else if ((command0 & (MERGEQUAD | SPLITCOMMANDMASK)) == MERGEQUAD)
	{
		const uint n1		= MergeList[XYZ.x * 4 + 1];
	    const uint n2		= MergeList[XYZ.x * 4 + 2];
	    const uint n3		= MergeList[XYZ.x * 4 + 3];
	    const uint command1 = commands[n1];
		const uint command2 = commands[n2];
		const uint command3 = commands[n3];

		if ((command1 & (MERGE | SPLITCOMMANDMASK)) == MERGE &&
		    (command2 & (MERGE | SPLITCOMMANDMASK)) == MERGE && 
		    (command3 & (MERGE | SPLITCOMMANDMASK)) == MERGE)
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

			Allocation a;
			a.idx	= n0;
			a.edge	= n1;
			allocationTable[n0] = a;
			allocationTable[n1] = a;

			a.idx	= n3;
			a.edge	= n2;
			allocationTable[n2] = a;
			allocationTable[n3] = a;
			
			const uint next1 = neighbors[n2].twin;
			const uint prev1 = neighbors[n3].twin;
			neighbors[n3].next = next1;
			neighbors[n3].prev = prev1;
			neighbors[n3].twin = n0;

			Free(cbt, n1);
			Free(cbt, n2);

			bisectors[n1] = 0xffffffffffffffff;
			bisectors[n2] = 0xffffffffffffffff;

			commands[n0] = MERGEQUAD | MERGECOMMITED;
			commands[n1] = MERGECOMMITED;
			commands[n2] = MERGECOMMITED;
			commands[n3] = MERGECOMMITED;
			return;
		}
		else
		{
			commands[n0] = 0;
			commands[n1] = 0;
			commands[n2] = 0;
			commands[n3] = 0;
		}
	}
	commands[n0] = 0;
}


void EvaluateParentNeighbors_EDGE(
    in const uint n0,
    in const uint n1)
{
	uint next = neighbors[n0].next;
	uint prev = neighbors[n0].prev;

	if (next != INVALIDALLOCATION)
	{
		uint p = neighbors[next].prev;

		if (p == n1 || p == n0)
			neighbors[next].prev = n0;
		else
			neighbors[next].twin = n0;
	}

	if (prev != INVALIDALLOCATION)
	{
		uint n = neighbors[prev].next;

		if (n == n0)
			neighbors[prev].next = n0;
		else
			neighbors[prev].twin = n0;
	}
}


void EvaluateParentNeighbors_QUAD(
    in const uint n0,
    in const uint n1,
    in const uint n2,
    in const uint n3)
{
	EvaluateParentNeighbors_EDGE(n0, n1);
	EvaluateParentNeighbors_EDGE(n3, n2);
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void MergeNeighborsMain_1(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count || XYZ.x >= MERGEMAX)
		return;

	const uint			n0	= MergeList[XYZ.x * 4 + 0];
	const uint			n1  = MergeList[XYZ.x * 4 + 1];
	const Neighborset	ns0	= neighbors[n0];
	const uint64_t		b	= bisectors[n0];

	const uint command0		= commands[n0];
	const uint command1		= commands[n1];
	
	if (command0 == (MERGEEDGE | MERGECOMMITED) &&
		command1 == MERGECOMMITED)
	{
		uint next = neighbors[n0].next;
		uint prev = neighbors[n0].prev;

		if(next != INVALIDALLOCATION)
		{
			const uint c = commands[next] & MERGECOMMITED;
			if (c == MERGECOMMITED)
			{
				next = allocationTable[next].idx;
				neighbors[n0].next = next;
			}
		}

		if(prev != INVALIDALLOCATION)
		{
			const uint c = commands[prev] & MERGECOMMITED;
			if (c == MERGECOMMITED)
			{
				prev = allocationTable[prev].idx;
				neighbors[n0].prev = prev;
			}
		}

		return;
	}

	const uint n2 = MergeList[XYZ.x * 4 + 2];
	const uint n3 = MergeList[XYZ.x * 4 + 3];

	if (n2 == INVALIDALLOCATION || n3 == INVALIDALLOCATION)
		return;

	const uint command2 = commands[n2];
    const uint command3 = commands[n3];

	if (command0 == (MERGEQUAD | MERGECOMMITED) &&
	    command1 == MERGECOMMITED &&
		command2 == MERGECOMMITED &&
		command3 == MERGECOMMITED)
	{
		uint next0 = neighbors[n0].next;
		uint prev0 = neighbors[n0].prev;
		uint next1 = neighbors[n3].next;
		uint prev1 = neighbors[n3].prev;
		
		if (next0 != INVALIDALLOCATION)
		{
			const uint c = commands[next0] & MERGECOMMITED;
			if (c == MERGECOMMITED)
			{
				next0 = allocationTable[next0].idx;
				neighbors[n0].next = next0;
			}
		}

		if (prev0 != INVALIDALLOCATION)
		{
			const uint c = commands[prev0] & MERGECOMMITED;
			if (c == MERGECOMMITED)
			{
				prev0 = allocationTable[prev0].idx;
				neighbors[n0].prev = prev0;
			}
		}

		if (next1 != INVALIDALLOCATION)
		{
			const uint c1 = commands[next1] & MERGECOMMITED;
			if (c1 == MERGECOMMITED)
			{
				next1 = allocationTable[next1].idx;
				neighbors[n3].next = next1;
			}
		}

		if (prev1 != INVALIDALLOCATION)
		{
			const uint c = commands[prev1] & MERGECOMMITED;
			if (c == MERGECOMMITED)
			{
				prev1 = allocationTable[prev1].idx;
				neighbors[n3].prev = prev1;
			}
		}
		
		return;
	}
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(GROUPSIZE, 1, 1)]
void MergeNeighborsMain_2(const uint3 XYZ : SV_DispatchThreadID)
{
	if (XYZ.x >= count || XYZ.x >= MERGEMAX)
		return;

	const uint n0 = MergeList[XYZ.x * 4 + 0];
	const uint n1 = MergeList[XYZ.x * 4 + 1];
	const Neighborset ns0 = neighbors[n0];
	const uint64_t b = bisectors[n0];

	const uint command0 = commands[n0];
	const uint command1 = commands[n1];
	
	if (command0 == (MERGEEDGE | MERGECOMMITED) &&
		command1 == MERGECOMMITED)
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

	if (command0 == (MERGEQUAD | MERGECOMMITED)  &&
	    command1 == MERGECOMMITED &&
		command2 == MERGECOMMITED &&
		command3 == MERGECOMMITED)
	{
		EvaluateParentNeighbors_QUAD(n0, n1, n2, n3);
		return;
	}
}
