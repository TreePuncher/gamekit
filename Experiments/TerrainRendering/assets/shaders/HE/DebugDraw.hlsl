#include "CBT\CBT.hlsl"
#define ALLOCATORDEPTH 17
#define MERGECOMMANDMASK (0x20|0x10|0x08)
#define SPLITCOMMANDMASK 0x07
#define MERGECOMMITED 0x40

[[fk::BeginRootSignatureDef(id=rootsig1)]]
[[fk::RootFlags(ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT)]]
[[fk::DescriptorSet(SRVTexture(num=unbounded))]]


struct Neighborset
{
	uint twin;
	uint next;
	uint prev;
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

[[fk::Texture2D(id=texture0, binding=0, set=0, type=float3)]]
[[fk::StructuredBuffer(id=bisectors, binding=0, type=uint64_t)]]
[[fk::StructuredBuffer(id=vertexBuffer, binding=1, type=HalfEdgeVertex)]]
[[fk::StructuredBuffer(id=indexes, binding=2, type=uint)]]
[[fk::StructuredBuffer(id=cbt, binding=3, type=uint)]]
[[fk::StructuredBuffer(id=commands, binding=4, type=uint)]]
[[fk::StructuredBuffer(id=neighbors, binding=5, type=Neighborset)]]

sampler defaultSampler : register(s0);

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
    float4x4 WT;
    float4 posHigh;
    float4 posLow;
    uint depth0;
    uint depthMax;
    uint bisectorCount;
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
	float4 color : COLOR;
	float3 n : NORMAL;
	float3 d : DISTANCE;
	float2 uv : TEXCOORD;
};

uint Depth(in uint64_t maxDepth, uint Bit)
{
	return maxDepth - log2(Bit + 1);
}

void CreateWireframeArgs(float4 xyz0, float4 xyz1, float4 xyz2, out float3 d)
{
	float2 WIN_SCALE = float2(1920, 1080);
	
	const float2 p0 = WIN_SCALE * xyz0.xy / xyz0.w;
	const float2 p1 = WIN_SCALE * xyz1.xy / xyz1.w;
	const float2 p2 = WIN_SCALE * xyz2.xy / xyz2.w;
	
	const float2 v0 = p2 - p1;
	const float2 v1 = p2 - p0;
	const float2 v2 = p1 - p0;
	
	const float area = abs(v1.x * v2.y - v1.y * v2.x);
	
	d[0] = area / length(v0);
	d[1] = area / length(v1);
	d[2] = area / length(v2);
}

float TriangleLevelOfDetail_Perspective(in const float3x3 verts /*, in const Frustum f*/)
{
	if (verts[0].z < 0.0 && verts[1].z < 0.0 && verts[2].z < 0.0)
		return -100.0f;
	
	float3 n = cross(normalize(verts[0] - verts[1]), normalize(verts[0] - verts[2]));
	
	if (dot(n, float3(0, 0, -1)) > 0.25f)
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

	if(t0 && t1 && t2)
		return -100.0f;
	
	const float3 v0 = verts[0];
	const float3 v2 = verts[2];
	
	const float3 edgeCenter = (v0 + v2) / 2;
	const float3 edgeVector = (v2 - v0);
	const float distanceToEdgeSqr = dot(edgeCenter, edgeCenter);
	const float edgeLengthSqr = dot(edgeVector, edgeVector);

	//return 16.04509354 + log2(edgeLengthSqr / distanceToEdgeSqr);
	return 12 + log2(edgeLengthSqr / distanceToEdgeSqr);
}

[[fk::RootSignature(id=rootsig1)]]
VMain_out DrawHEVMain(uint vertexID : SV_VertexID)
{
	static float3 colors[] =
	{
		float3(.5, 0, 0),
	    float3(0, .5, 0),
	    float3(0, 0, .5),
	    float3(.5, .5, 0),
	    float3(0, .5, .5),
	    float3(.5, .5, .5),
	    float3(.5, 0, .5),
	    float3(0.5, 0.25, 0.5),
	    float3(0.5, 0.25, 0.25),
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


	const uint primitiveID	= vertexID / 3;
	const uint cornerID		= vertexID % 3;
	const uint32_t id		= DecodeBitIdx(cbt, ALLOCATORDEPTH, primitiveID);
	uint64_t b				= bisectors[id];

	if (b == 0)
	{
		VMain_out OUT;
		OUT.position	= float4(1, 1, 1, 1);
		OUT.color		= float4(0, 0, 0, 0);
		return OUT;
	}

	const uint		d			= clamp((log2(b) + (63 - depth0)) - 63, 0, 63);
	const uint64_t	end			= (b >> d);
	const uint64_t	halfEdgeID	= end - (1 << depth0);

	//if (halfEdgeID == 0xffffffff)
	//if (halfEdgeID > 23)
	//{
	//	VMain_out OUT;
	//	OUT.position	= float4(0, 0, 0, halfEdgeID);
	//	OUT.color		= float4(0, 0, 0, d);
	//	return OUT;
	//}

	uint i0 = indexes[(3 * halfEdgeID + 0)];
	uint i1 = indexes[(3 * halfEdgeID + 1)];
	uint i2 = indexes[(3 * halfEdgeID + 2)];
	 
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

	uint64_t h = b;
	while (h != end && h > 0)
	{
		bool b = h & 0x01;
		m = mul(m, b ? m1 : m0);
		h = h / 2;
	}

	const float3 o = SubtractDemote(posLow, posHigh, CameraPOSl, CameraPOSh);
	
	float3x3 posVS = float3x3(
				mul(WT, float4(vertexBuffer[i0].xyz.xyz, 1)).xyz,
				mul(WT, float4(vertexBuffer[i1].xyz.xyz, 1)).xyz,
				mul(WT, float4(vertexBuffer[i2].xyz.xyz, 1)).xyz);

	posVS = float3x3(
				mul(View, float4(posVS[0] + o, 1)).xyz,
				mul(View, float4(posVS[1] + o, 1)).xyz,
				mul(View, float4(posVS[2] + o, 1)).xyz);
	
	
	float3x3 posM = mul(m, posVS);

	const float3 finalPos = (posM[cornerID]);

	const float3 n0 = normalize(posM[0]);
	const float3 n1 = normalize(posM[1]);
	const float3 n2 = normalize(posM[2]);

	const float a0 = 3.14159 * (0.5f + 0.5f * dot(n0, float3(0, 1, 0)));
	const float a1 = 3.14159 * (0.5f + 0.5f * dot(n1, float3(0, 1, 0)));
	const float a2 = 3.14159 * (0.5f + 0.5f * dot(n2, float3(0, 1, 0)));
	
	const float s0 = 0.05f * cos(a0 * 10.0f) + 0.005f * cos(a0 * 20.0f) + 0.015f * cos(a0 * 40.0f);
	const float s1 = 0.05f * cos(a1 * 10.0f) + 0.005f * cos(a1 * 20.0f) + 0.015f * cos(a1 * 40.0f);
	const float s2 = 0.05f * cos(a2 * 10.0f) + 0.005f * cos(a2 * 20.0f) + 0.015f * cos(a2 * 40.0f);

	float4 POS_PS[3];
	POS_PS[0] = mul(Proj, float4(posM[0], 1));
	POS_PS[1] = mul(Proj, float4(posM[1], 1));
	POS_PS[2] = mul(Proj, float4(posM[2], 1));

	float3x2 UVs;
	UVs[0] = vertexBuffer[i0].UV;
	UVs[1] = vertexBuffer[i1].UV;
	UVs[2] = vertexBuffer[i2].UV;
	
	VMain_out OUT;
	OUT.position	= POS_PS[cornerID];
	OUT.n			= mul(mul(View, WT), n0);
	OUT.uv			= mul(m, UVs)[cornerID];
	OUT.color		= float4(float3(1, 1, 1), id);
	//OUT.color		= float4(colors[(halfEdgeID / 4) % 9], halfEdgeID / 3);
	//OUT.color		= float4(0.5f, 0.5f, 0.5f, 1) * saturate((32.0f - d) * 32.0f);
	//OUT.color		= float4(colors[(ID / 3) % 9], ID / 3); //float4(colors[ID % 3], ID / 3);
	//OUT.color		= float4(colors[d % 9], id); //float4(colors[ID % 3], ID / 3);
	//OUT.color		= float4(colors[id % 3], id);
	//OUT.color = float4(1, 1, 1, id);
	
	if (true)
	{
		uint command = commands[id];
		if (command == 0)
			OUT.color = float4(1, 1, 1, id);
		else if ((command & SPLITCOMMANDMASK) != 0)
			OUT.color = float4(1, 0, 0, id);
		else if ((command & MERGECOMMITED) != 0)
			OUT.color = float4(0, 1, 0, id);
		else
			OUT.color = float4(1, 0, 1, id);
	}
	else if(false)
	{
		Neighborset ns = neighbors[id];
		uint t = 0xffffffff;
		uint n = 0xffffffff;
		uint p = 0xffffffff;

		if (ns.twin != 0xffffffff)
			t = neighbors[ns.twin].twin;
		if (ns.prev != 0xffffffff)
			n = neighbors[ns.prev].next;
		if (ns.next != 0xffffffff)
			p = neighbors[ns.next].prev;

		if (n != 0xffffffff && n != id)
			OUT.color.y = 0;

		if (p != 0xffffffff && p != id)
			OUT.color.z = 0;
	}
	else if(false)
	{
		OUT.color = float4(1, 1, 1, 1) * TriangleLevelOfDetail_Perspective(posVS);
	}
	
	float3 d0;
	CreateWireframeArgs(POS_PS[0], POS_PS[1], POS_PS[2], d0);
	OUT.d = float3(0, 0, 0);
	OUT.d[cornerID] = d0[cornerID];

    return OUT;
}


float4 DrawHEPMain(VMain_out IN) : SV_TARGET
{
	const float a = 1.0f;//saturate(dot(IN.n, normalize(float3(1, 1, 1))));
	const float d = min(IN.d[0], min(IN.d[1], IN.d[2])) / 2.0f;
	const float I = exp2(-2 * d * d);
	
	const float4 c = float4(IN.n / 2 + 0.5f, 0);


	const float3 tex = texture0.Sample(defaultSampler, IN.uv);
	//return float4(0.0f, 0.0f, 0.0f, 0) * I + float4(1, 1, 1, 0) * (1.0 - I) * a;
	return float4(0.0f, 0.0f, 0.0f, 0) * I + float4(tex, 0) * (1.0 - I) * a;
	//return float4(tex, 0);
	//return float4(IN.uv, 0, 0);
}
