#include "CBT\CBT.hlsl"

[[fk::BeginRootSignatureDef(id=rootsig1)]]

struct DispatchCommand
{
	uint	BisectorCount;
	uint4	xyz;
};

[[fk::RWStructured(id=dispatchArgs, binding=0, type=DispatchCommand)]]
[[fk::StructuredBuffer(id=cbt, binding=0, type=uint)]]

[[fk::RootSignature(id=rootsig1)]]
[numThreads(1, 1, 1)]
void Setup(uint3 XYZ : SV_DispatchThreadID)
{
	DispatchCommand cmd;
	cmd.BisectorCount = GetHeapValue(cbt, 14, 1);
	cmd.xyz =
		uint4(
			(cmd.BisectorCount / 32) + (cmd.BisectorCount % 32 == 0 ? cmd.BisectorCount / 32 : cmd.BisectorCount < 32),
			1, 1, 0);

	dispatchArgs[0] = cmd;
}
