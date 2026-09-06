[[fk::BeginRootSignatureDef(id=rootsig1)]]
[[fk::RootFlags(ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT)]]
[[fk::DescriptorSet(SRVTexture(num=unbounded))]]

struct Bisector
{
	uint64_t heapID;
};

struct BisectorNeighbors
{
	uint32_t neighbor[3];
};

struct HEEdge
{
	uint32_t twin;
	uint32_t next;
	uint32_t prev;
	uint32_t vert;
};

struct HalfEdgeVertex
{
	float3			xyz;
	uint8_t4_packed rgba;
	float2			UV;
};

[[fk::StructuredBuffer(id=bisectors, binding=0, type=Bisector)]]
[[fk::StructuredBuffer(id=halfedges, binding=1, type=HEEdge)]]
[[fk::StructuredBuffer(id=vertexBuffer, binding=2, type=HalfEdgeVertex)]]
[[fk::StructuredBuffer(id=cbt, binding=3, type=uint)]]
[[fk::StructuredBuffer(id=indexes, binding=4, type=uint)]]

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

[[fk::PushConstants(num=27)]] 
{
    float4x4	WT;
    uint		depth0;
    uint		depthMax;
    float3		posHigh;
    float3		posLow;
    uint		bisectorCount;

};

float3 SubtractDemote(float3 lhs_low, float3 lhs_high, float3 rhs_low, float3 rhs_high)
{
	precise float3 high = lhs_high - rhs_high;
	precise float3 low = lhs_low - rhs_low;

	return high + low;
}

struct VMain_out
{
	float4 position : SV_POSITION;
	float3 color : COLOR;
};

uint Depth(in uint64_t maxDepth, uint Bit)
{
	return maxDepth - log2(Bit + 1);
}

[[fk::RootSignature(id=rootsig1)]]
VMain_out DrawHEVMain(uint ID : SV_VertexID)
{
	static float3 colors[] =
	{
		float3(1, 0, 0),
	    float3(0, 1, 0),
	    float3(0, 0, 1),
	    float3(1, 1, 0),
	    float3(0, 1, 1),
	    float3(1, 1, 1),
	    float3(1, 0, 1),
	};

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


	uint64_t b = bisectors[ID / 3].heapID;

#if 0
	uint d	= log2(b);
	uint t = d - MAXD;
	uint64_t halfEdgeID = (b >> t) - (1 << MAXD);
	uint64_t end = (b >> t);
#else 
	const uint		d			= (log2(b) + (depthMax - depth0)) - depthMax;
	const uint64_t	end			= (b >> d);
	const uint64_t	halfEdgeID	= end - (1 << depth0);
#endif


	uint i0 = indexes[(3 * halfEdgeID + 0)];
	uint i1 = indexes[(3 * halfEdgeID + 1)];
	uint i2 = indexes[(3 * halfEdgeID + 2)];

	float3x3 m = 
	    float3x3(
			1, 0, 0, 
			0, 1, 0, 
			0, 0, 1);

	uint64_t h = b;
	while (h != end && h > 0)
	{
		bool b = h & 0x01;
		m = mul(m, b ? m1 : m0);
		h = h / 2;
	}

	float3x3 posM =
		mul(m,
		    float3x3(
				vertexBuffer[i0].xyz,
				vertexBuffer[i1].xyz,
				vertexBuffer[i2].xyz));


	const float3 posHigh	= float3(0, 0, 0);
	const float3 posLow		= float3(0, 0, 0);

	const float3 finalPos	= (posM[ID % 3]);
	//float3 o = SubtractDemote(posLow, posHigh, CameraPOSl, CameraPOSh);
	const float3 POS_WS = mul(WT, float4(finalPos, 1));
	const float3 POS_RS = float4(POS_WS - CameraPOSh, 1);

	VMain_out OUT;
	OUT.position = mul(PV, float4(POS_RS, 1));
	OUT.color = colors[(ID / 3) % 7];
	return OUT;
}

float4 DrawHEPMain(VMain_out IN) : SV_TARGET
{
	return float4(IN.color, 1);
}
