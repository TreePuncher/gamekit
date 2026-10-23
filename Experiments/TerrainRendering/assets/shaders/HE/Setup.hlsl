#include "CBT\CBT.hlsl"

#define SplitCounter 0
#define AllocationCounter 1
#define AllocationStart 2
#define MergeCounter 4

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
	cmd.counter = GetHeapValue(cbt, 16, 1);
	cmd.xyz =
		uint4(
			(cmd.counter / 64) + (cmd.counter % 64 == 0 ? 0 : 1),
			1, 1, 0);

	dispatchArgs[0] = cmd;
}

[[fk::RootSignature(id=rootsig1)]]
[numThreads(1, 1, 1)]
void SetupSplit(uint3 XYZ : SV_DispatchThreadID)
{
	const uint splitCount = clamp(counters[SplitCounter], 0, 1024 * 64);
	const uint mergeCount = clamp(counters[MergeCounter], 0, 1024 * 32 - 1);
	
	DispatchCommand cmd0;
	cmd0.counter = splitCount;
	cmd0.xyz =
		uint4(
			(splitCount / 64) + (splitCount % 64 == 0 ? 0 : splitCount > 0),
			1, 1, 0);

	dispatchArgs[0] = cmd0;

	DispatchCommand cmd1;
	cmd1.counter = mergeCount;
	cmd1.xyz =
		uint4(
			(mergeCount / 64) + (mergeCount % 64 == 0 ? 0 : mergeCount > 0),
			1, 1, 0);

	dispatchArgs[1] = cmd1;
}

