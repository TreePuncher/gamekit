#include "CBT\CBT.hlsl"

#define UpdateCounter 0
#define AllocationCounter 1
#define AllocationStart 2
#define NextListCounter 3

[[fk::BeginRootSignatureDef(id=rootsig1)]]

struct DispatchCommand
{
	uint	counter;
	uint4	xyz;
};

[[fk::RWStructured(id=dispatchArgs, binding=0, type=DispatchCommand)]]
[[fk::RWStructured(id=counters, binding=1, type=uint)]]
[[fk::RWStructured(id=cbt, binding=2, type=uint)]]

[[fk::RootSignature(id=rootsig1)]]
[numThreads(1, 1, 1)]
void Setup(uint3 XYZ : SV_DispatchThreadID)
{
	DispatchCommand cmd;
	cmd.counter = GetHeapValue(cbt, 14, 1);
	cmd.xyz =
		uint4(
			(cmd.counter / 64) + (cmd.counter % 64 == 0 ? cmd.counter / 64 : cmd.counter < 64),
			1, 1, 0);

	dispatchArgs[0] = cmd;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(1, 1, 1)]
void SetupSplit(uint3 XYZ : SV_DispatchThreadID)
{
	const uint splitCount = counters[0];
	DispatchCommand cmd;
	cmd.counter = splitCount;
	cmd.xyz =
		uint4(
			(splitCount / 64) + (splitCount % 64 == 0 ? splitCount / 64 : splitCount < 64),
			1, 1, 0);

	dispatchArgs[0] = cmd;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(1, 1, 1)]
void SetupNext(uint3 XYZ : SV_DispatchThreadID)
{
	const uint count = counters[NextListCounter];
	counters[NextListCounter] = 0;

	DispatchCommand cmd;
	cmd.counter = count;
	cmd.xyz =
		uint4(
			(count / 64) + (count % 64 == 0 ? count / 64 : count < 64),
			1, 1, 0);

	dispatchArgs[0] = cmd;
}
