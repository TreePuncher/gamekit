#include "CBT/CBT.hlsl"

[[fk::BeginRootSignatureDef(id=rootsig1)]]

struct DrawCommand
{
	uint4 xyzw;
};

[[fk::StructuredBuffer(id=cbt, binding=0, type=uint)]]
[[fk::RWStructured(id=commands, binding=0, type=DrawCommand)]]

[[fk::RootSignature(id=rootsig1)]]
[numThreads(1, 1, 1)]
void Setup(uint3 XYZ : SV_DispatchThreadID)
{
	DrawCommand cmd;

	const uint bisectors = GetHeapValue(cbt, 16, 1);
	cmd.xyzw = uint4(bisectors * 3, 1, 0, 0);

	commands[0] = cmd;
}
