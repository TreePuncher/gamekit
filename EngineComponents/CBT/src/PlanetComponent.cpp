#include "PlanetComponent.hpp"
#include <FrameGraph.hpp>
#include <RenderSystemInterface.hpp>
#include <Transforms.hpp>
#include <CameraComponent.hpp>
#include <TextureUtilities.hpp>
#include <stb_image.h>

#ifdef _DEBUG
#define DEBUGSHADERS true
#else
#define DEBUGSHADERS false
#endif

namespace FlexKit
{	/************************************************************************************************/


    constexpr PSOHandle GETDISPATCARGSPSO    = PSOHandle{GetTypeGUID(GETDISPATCARGSPSO)};
    constexpr PSOHandle GETSPLITARGSPSO      = PSOHandle{GetTypeGUID(GETSPLITARGSPSO)};
    constexpr PSOHandle RESETCOMMANDSSPSO    = PSOHandle{GetTypeGUID(RESETCOMMANDSSPSO)};
    constexpr PSOHandle CLASSIFYBISECTORSPSO = PSOHandle{GetTypeGUID(CLASSIFYBISECTORSPSO)};
    constexpr PSOHandle RESERVEBISECTORSPSO  = PSOHandle{GetTypeGUID(RESERVEBISECTORSPSO)};
    constexpr PSOHandle BISECTBISECTORSPSO   = PSOHandle{GetTypeGUID(BISECTBISECTORSPSO)};
    constexpr PSOHandle NEIGHBORUPDATESPSO   = PSOHandle{GetTypeGUID(NEIGHBORUPDATESPSO)};
    constexpr PSOHandle MERGEPSO             = PSOHandle{GetTypeGUID(MERGEPSO)};
	constexpr PSOHandle MERGENEIGHBORS1PSO	 = PSOHandle{GetTypeGUID(MERGENEIGHBORS1PSO)};
	constexpr PSOHandle MERGENEIGHBORS2PSO   = PSOHandle{GetTypeGUID(MERGENEIGHBORS2PSO)};

    constexpr PSOHandle SETUPDRAWPSO  = PSOHandle{GetTypeGUID(SETUPDRAWPSO)};
    constexpr PSOHandle DRAWHEMESHPSO = PSOHandle{GetTypeGUID(DrawHEMESHPSO)};

	static IndirectLayout indirectLayout;
	static IndirectLayout drawLayout;



	LoadPipelineStateRes LoadDispatchArgs(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("Setup", R"(assets\shaders\HE\Setup.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadSplitArgs(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("SetupSplit", R"(assets\shaders\HE\Setup.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadClassifyUpdateHEMesh(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("ClassifyMain", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadReserveHEMesh(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("ReserveMain", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadBisectHEMesh(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("BisectMain", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadMergePSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("MergeMain", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadMergeNeighbors1PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("MergeNeighborsMain_1", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadMergeNeighbors2PSO(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("MergeNeighborsMain_2", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadNeighborUpdateHEMesh(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("NeighborUpdateMain", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadResetUpdateHEMesh(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("ResetCommands", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadGetDrawArgs(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddComputeShader("Setup", R"(assets\shaders\HE\SetupDraw.hlsl)", { .enableDebug = DEBUGSHADERS }).
			Build(renderSystem, allocator);
	}

	LoadPipelineStateRes LoadDrawHEMesh(IRenderSystem& renderSystem, iAllocator& allocator)
	{
		return PipelineBuilder{ renderSystem, allocator }.
			AddInputTopology(ETopology::EIT_TRIANGLE).
			AddVertexShader("DrawHEVMain", R"(assets\shaders\HE\DebugDraw.hlsl)", { .enableDebug = DEBUGSHADERS }).
			AddPixelShader("DrawHEPMain", R"(assets\shaders\HE\DebugDraw.hlsl)", { .enableDebug = DEBUGSHADERS }).
			AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
			AddRasterizerState({
				.fill		= EFillMode::SOLID,
				.CullMode	= ECullMode::NONE }).
				AddRenderTargetState({ .targetCount = 1,
										.targetFormats = { DeviceFormat::R16G16B16A16_FLOAT } }).
			Build(renderSystem, allocator);
	}


	/************************************************************************************************/


	PlanetComponentData PlanetComponentEventHandler::OnCreate(GameObject& gameObject, std::string_view path, iAllocator& allocator)
	{
		if (!gameObject.hasView(TransformComponentID))
			gameObject.AddView<SceneNodeView>();

		auto node = GetSceneNode(gameObject);

		int x = 0, y = 0, c = 0;
		auto imageData = stbi_load(R"(assets\test.png)", &x, &y, &c, 3);

		auto& renderSystem = IRenderSystem::GetInstance();
		auto texture = renderSystem.CreateGPUResource(GPUResourceDesc::ShaderResource(uint2{ x, y }, DeviceFormat::R8G8B8A8_UNORM_SRGB));


		TextureBuffer inputBuffer(uint2{ x, y }, (std::byte*)imageData, (size_t)1);
		TextureBufferView<RGB> inputView(inputBuffer);

		const uint rowPitch = Align(x * 4, 256);
		TextureBuffer textureUpload({ rowPitch, y }, 4, SystemAllocator);
		TextureBufferView<RGBA> outputView(textureUpload, rowPitch);

		static_assert(sizeof(uint4_8) == 4);

		for (int32_t y_itr = 0; y_itr < y; y_itr++)
		{
			for (int32_t x_itr = 0; x_itr < x; x_itr++)
			{
				uint2 xy{ x_itr, y_itr };
				RGB rgb = inputView[xy];
				outputView[uint2{ x_itr, y_itr }] = 
					RGBA{	.Red	= rgb.Red,
							.Green	= rgb.Green,
							.Blue	= rgb.Blue,
							.Alpha	= (std::byte)0
					};
			}
		}

	    renderSystem.UploadTexture(texture, renderSystem.GetImmediateCopyQueue(), (std::byte*)textureUpload.Buffer, textureUpload.Size);

		free(imageData);

		DescriptorRange imageView = renderSystem.CreateDescriptorRange().value();
		renderSystem.CreateTextureView(texture, imageView);

		return PlanetComponentData{
			.radius			= 10,
			.node			= (node == INVALIDHANDLE) ? GetZeroedNode() : node,
			.heMesh{ LoadHalfEdgeMesh(path, allocator) },
			.testTexture	= texture,
			.view			= imageView
		};
	}


	/************************************************************************************************/


	LoadPipelineStateRes CreateSumReductionCBTPSO(IRenderSystem& renderSystem, iAllocator& tempAllocator)
	{
		PipelineBuilder builder{ renderSystem, tempAllocator };
		builder.AddComputeShader("ComputeSumReductionCBT", R"(assets\shaders\CBT\ConcurrentBinaryTree.hlsl)");

		return builder.Build(renderSystem, tempAllocator);
	}


	/************************************************************************************************/


	void RegisterPlanetRenderingPipelineStates(IRenderSystem& renderSystem, iAllocator& tempAllocator)
	{
		renderSystem.RegisterPSOLoader(GETDISPATCARGSPSO, LoadDispatchArgs);
		renderSystem.RegisterPSOLoader(GETSPLITARGSPSO, LoadSplitArgs);
		renderSystem.RegisterPSOLoader(RESETCOMMANDSSPSO, LoadResetUpdateHEMesh);
		renderSystem.RegisterPSOLoader(CLASSIFYBISECTORSPSO, LoadClassifyUpdateHEMesh);
		renderSystem.RegisterPSOLoader(RESERVEBISECTORSPSO, LoadReserveHEMesh);
		renderSystem.RegisterPSOLoader(BISECTBISECTORSPSO, LoadBisectHEMesh);
		renderSystem.RegisterPSOLoader(NEIGHBORUPDATESPSO, LoadNeighborUpdateHEMesh);
		renderSystem.RegisterPSOLoader(MERGEPSO, LoadMergePSO);
		renderSystem.RegisterPSOLoader(MERGENEIGHBORS1PSO, LoadMergeNeighbors1PSO);
		renderSystem.RegisterPSOLoader(MERGENEIGHBORS2PSO, LoadMergeNeighbors2PSO);
		renderSystem.RegisterPSOLoader(SETUPDRAWPSO, LoadGetDrawArgs);
		renderSystem.RegisterPSOLoader(DRAWHEMESHPSO, LoadDrawHEMesh);

		renderSystem.QueuePSOLoad(GETDISPATCARGSPSO);
		renderSystem.QueuePSOLoad(GETSPLITARGSPSO);
		renderSystem.QueuePSOLoad(RESETCOMMANDSSPSO);
		renderSystem.QueuePSOLoad(CLASSIFYBISECTORSPSO);
		renderSystem.QueuePSOLoad(RESERVEBISECTORSPSO);
		renderSystem.QueuePSOLoad(BISECTBISECTORSPSO);
		renderSystem.QueuePSOLoad(NEIGHBORUPDATESPSO);
		renderSystem.QueuePSOLoad(SETUPDRAWPSO);
		renderSystem.QueuePSOLoad(DRAWHEMESHPSO);
		renderSystem.QueuePSOLoad(MERGEPSO);
		renderSystem.QueuePSOLoad(MERGENEIGHBORS1PSO);
		renderSystem.QueuePSOLoad(MERGENEIGHBORS2PSO);
		renderSystem.WaitForPSO(RESETCOMMANDSSPSO, tempAllocator);

		auto rootSignature = renderSystem.GetPSORootSignature(RESETCOMMANDSSPSO);
		indirectLayout = renderSystem.CreateIndirectLayout(
			{
				IndirectDrawDescription::Constant(1, 0),
				IndirectDrawDescription::Dispatch()
			},
			renderSystem.GetInternalAllocator(),
			rootSignature);

		drawLayout = renderSystem.CreateIndirectLayout(
			{
				IndirectDrawDescription::Draw()
			},
			renderSystem.GetInternalAllocator());
	}


	/************************************************************************************************/


	void ReleasePlanetRenderingPipelineStates(struct IRenderSystem&)
	{
		indirectLayout.Release();
		drawLayout.Release();
	}


	/************************************************************************************************/


	struct PlanetPass
	{
		FrameResourceHandle albedo;
		FrameResourceHandle mria;
		FrameResourceHandle normal;
		FrameResourceHandle depthTarget;
	};


	void PlanetGBufferPass(ExtraGBufferPassInputs& inputs)
	{
		return;
		auto& planets = PlanetComponent::GetComponent();

		/*
		if (planets.size())
		{
			inputs.frameGraph.AddNode<PlanetPass>(
				{},
				[&](FrameGraphNodeBuilder& builder, PlanetPass& data)
				{
					data.albedo			= builder.RenderTarget(inputs.gbuffer.albedo);
					data.mria			= builder.RenderTarget(inputs.gbuffer.MRIA);
					data.normal			= builder.RenderTarget(inputs.gbuffer.normal);
					data.depthTarget	= builder.DepthTarget(inputs.depthTarget);
				},
				[=](PlanetPass& data, const ResourceHandler& frameResources, IDirectContext& ctx, iAllocator& allocator)
				{
					ctx.BeginEvent_DEBUG("Planet Rendering Pass");
					ctx.EndEvent_DEBUG();
				});
		}
        */
	}


	/************************************************************************************************/


	void PlanetDrawTest(
	    FrameGraph&			frameGraph, 
	    UpdateTask&			transformupdate, 
	    FrameResourceHandle commandBuffer, 
	    GameObject&			object, 
		CameraHandle		activeCamera,
	    ResourceHandle		renderTarget, 
	    ResourceHandle		depthTarget)
	{
		PlanetView* planetView = static_cast<PlanetView*>(object.GetView(PlanetComponentID));

		if (planetView == nullptr)
			return;

		auto& planet = planetView->GetData();

		frameGraph.AddNode2(
			[&](FrameGraphNodeBuilder& builder)
			{
				builder.AddDataDependency(transformupdate);
				builder.RenderTarget(renderTarget);
				builder.DepthTarget(depthTarget);
				builder.NonPixelShaderResource(planet.heMesh.bisectorBuffer);
				builder.NonPixelShaderResource(planet.heMesh.cbtBuffer.GetBuffer());
				builder.ReadTransition(commandBuffer, DASPixelShaderResource, { DeviceSyncPoint::Sync_Compute, DeviceSyncPoint::Sync_PixelShader });
				builder.NonPixelShaderResource(planet.heMesh.neighborBuffer);

				auto argumentBuffer = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(1024), DeviceAccessState::DASUAV);
				builder.SetDebugName(argumentBuffer, "argumentBuffer");

				return argumentBuffer;
			},
			[&, commandBuffer, renderTarget, depthTarget, activeCamera](FrameResourceHandle argumentBuffer, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				auto constants = GetCameraConstants(activeCamera);
				CBPushBuffer cbBuffer = resources.ReserveCB(AlignedSize(sizeof(constants)));
				ConstantBufferDataSet cbSet{ constants, cbBuffer };

				ctx.BeginEvent_DEBUG("Debug draw Bisectors");
				ctx.BeginEvent_DEBUG("Setup");
				ctx.DiscardResource(resources.GetResource(argumentBuffer));
				ctx.FlushBarriers();

				ctx.SetComputePipelineState(SETUPDRAWPSO, allocator);
				ctx.SetComputeShaderResourceView(0, planet.heMesh.cbtBuffer.GetBuffer());
				ctx.SetComputeUnorderedAccessView(0, resources.GetResource(argumentBuffer));
				ctx.Dispatch({ 1, 1, 1 });
				ctx.EndEvent_DEBUG();

				const double4x4		wt		= GetWT(planet.node);
				const double3		pos		= ExtractTranslationVector(wt);
				const float4x4_GPU	wtf		= (float4x4)ExtractScaleRotationMatrix(wt);
				const DF			posDF	= GetDF(pos);

				ctx.SetGraphicsPipelineState(DRAWHEMESHPSO, allocator);
				ctx.SetRenderTargets({ renderTarget }, true, depthTarget);
				ctx.SetGraphicsDescriptorSet(0, planet.view);
				ctx.SetGraphicsConstantBufferView(0, cbSet);
				ctx.SetGraphicsShaderResourceView(0, planet.heMesh.bisectorBuffer);
				ctx.SetGraphicsShaderResourceView(1, planet.heMesh.vertexBuffer);
				ctx.SetGraphicsShaderResourceView(2, planet.heMesh.indexBuffer);
				ctx.SetGraphicsShaderResourceView(3, planet.heMesh.cbtBuffer.GetBuffer());
				ctx.SetGraphicsShaderResourceView(4, resources.GetResource(commandBuffer));
				ctx.SetGraphicsShaderResourceView(5, planet.heMesh.neighborBuffer);
				ctx.SetGraphicsConstantValue(16, &wtf, 0);
				ctx.SetGraphicsConstantValue(3, &posDF.high, 16);
				ctx.SetGraphicsConstantValue(3, &posDF.low, 20);
				ctx.SetGraphicsConstantValue(1, planet.heMesh.depth0, 24);
				ctx.SetGraphicsConstantValue(1, planet.heMesh.depthMax, 25);
				ctx.SetGraphicsConstantValue(1, planet.heMesh.biSectorCount, 26);

				ctx.ExecuteIndirect(resources.IndirectArgs(argumentBuffer, ctx), drawLayout);
				ctx.EndEvent_DEBUG();
			});
	}


	/************************************************************************************************/


	PlanetUpdate* UpdatePlanetMesh(
	    FrameGraph&		frameGraph, 
	    UpdateTask&		transformupdate, 
		GameObject&		planetObject,
		CameraHandle	activeCamera)
	{
		PlanetView* planetView = static_cast<PlanetView*>(planetObject.GetView(PlanetComponentID));

		if (planetView == nullptr)
			return nullptr;

		PlanetComponentData& planet = planetView->GetData();

		auto& res = frameGraph.AddNode2(
			[&](FrameGraphNodeBuilder& builder)
			{
				builder.AddDataDependency(transformupdate);
				builder.UnorderedAccess(planet.heMesh.bisectorBuffer);
				builder.UnorderedAccess(planet.heMesh.neighborBuffer);

				PlanetUpdate out{
					.cbt				= builder.UnorderedAccess(planet.heMesh.cbtBuffer.GetBuffer()),
					.commandBuffer		= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(MEGABYTE), DeviceAccessState::DASUAV, VirtualResourceScope::Frame),
					.set1				= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(MEGABYTE), DeviceAccessState::DASUAV),
					.set2				= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(MEGABYTE), DeviceAccessState::DASUAV),
					.indirectArgsBuffer = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(KILOBYTE), DeviceAccessState::DASUAV),
					.counters			= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(KILOBYTE), DeviceAccessState::DASUAV),
					.allocations		= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(sizeof(uint3) * uint32_t(1 << 17)), DeviceAccessState::DASUAV),
				};

				builder.SetDebugName(out.allocations, "AllocationTable");
				builder.SetDebugName(out.counters, "Counters");
				builder.SetDebugName(out.set1, "SplitSet");
				builder.SetDebugName(out.set2, "MergeSet");
				builder.SetDebugName(out.commandBuffer, "Commands");
				builder.SetDebugName(out.indirectArgsBuffer, "IndirectArgs");

				return out;
			},
			[&, activeCamera](PlanetUpdate updateResources, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
			{
				PlanetView*				planetView	= static_cast<PlanetView*>(planetObject.GetView(PlanetComponentID));
				PlanetComponentData&	planet		= planetView->GetData();

				ctx.BeginEvent_DEBUG("Update CBT Mesh");
				ctx.DiscardResource(resources.UAV(updateResources.indirectArgsBuffer, ctx, Sync_All, Sync_Compute));
				ctx.DiscardResource(resources.UAV(updateResources.commandBuffer, ctx, Sync_All, Sync_Compute));
				ctx.DiscardResource(resources.UAV(updateResources.set1, ctx, Sync_All, Sync_Compute));
				ctx.DiscardResource(resources.UAV(updateResources.set2, ctx, Sync_All, Sync_Compute));
				resources.UAV(updateResources.cbt, ctx);

				struct
				{
					Camera::ConstantBuffer c;
					//const Frustum f;
				} cameraConstants{
					.c = GetCameraConstants(activeCamera),
					//.f = GetFrustumVS(activeCamera),
				};

				CBPushBuffer cbBuffer = resources.ReserveCB(AlignedSize(sizeof(cameraConstants)));
				ConstantBufferDataSet cbSet{ cameraConstants, cbBuffer };

				const double4x4		wt		= GetWT(planet.node);
				const double3		pos		= ExtractTranslationVector(wt);
				const float4x4_GPU	wtf		= (float4x4)ExtractScaleRotationMatrix(wt);
				const DF			posDF	= GetDF(pos);

				auto SetupIndirect = [&](PSOHandle state)
					{
						resources.UAV(updateResources.indirectArgsBuffer, ctx);
						resources.GetResource(updateResources.counters);
						ctx.FlushBarriers();

						ctx.SetComputePipelineState(state, allocator);
						ctx.SetComputeUnorderedAccessView(0, resources.GetResource(updateResources.indirectArgsBuffer));
						ctx.SetComputeUnorderedAccessView(1, resources.GetResource(updateResources.counters));
						ctx.SetComputeUnorderedAccessView(2, planet.heMesh.cbtBuffer.GetBuffer());
						ctx.Dispatch({ 1, 1, 1 });
					};

				auto DoUpdate = [&](PSOHandle state, uint32_t argOffset = 0)
					{
						resources.UAV(updateResources.counters, ctx);
						resources.UAV(updateResources.commandBuffer, ctx);
						resources.UAV(updateResources.set1, ctx);
						resources.UAV(updateResources.set2, ctx);
						resources.UAV(updateResources.allocations, ctx);
						auto args = resources.IndirectArgs(updateResources.indirectArgsBuffer, ctx, Sync_Compute, Sync_ExecuteIndirect);

						ctx.FlushBarriers();
						ctx.SetComputePipelineState(state, allocator);
						ctx.SetComputeDescriptorSet(0, planet.heMesh.descriptorSet);
						ctx.SetComputeUnorderedAccessView(0, resources.GetResource(updateResources.counters));
						ctx.SetComputeUnorderedAccessView(1, resources.GetResource(updateResources.commandBuffer));
						ctx.SetComputeUnorderedAccessView(2, resources.GetResource(updateResources.set1));
						ctx.SetComputeUnorderedAccessView(3, resources.GetResource(updateResources.set2));
						ctx.SetComputeUnorderedAccessView(4, resources.GetResource(updateResources.allocations));
						ctx.SetComputeShaderResourceView(0, planet.heMesh.vertexBuffer);
						ctx.SetComputeShaderResourceView(1, planet.heMesh.indexBuffer);
						ctx.SetComputeConstantValue(1, planet.heMesh.depth0, 1);
						ctx.SetComputeConstantValue(1, planet.heMesh.depthMax, 2);
						ctx.SetComputeConstantValue(1, (uint32_t)planet.debugMode, 3);
						ctx.SetComputeConstantValue(16, &wtf, 4);
						ctx.SetComputeConstantValue(3, &posDF.high, 20);
						ctx.SetComputeConstantValue(3, &posDF.low, 24);

						ctx.SetComputeConstantBufferView(0, cbSet);
						ctx.ExecuteIndirect(args, indirectLayout, argOffset);
					};

				ctx.BeginEvent_DEBUG("Reset");
				SetupIndirect(GETDISPATCARGSPSO);
				DoUpdate(RESETCOMMANDSSPSO);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.commandBuffer), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.counters), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.set1), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.set2), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.EndEvent_DEBUG();

				ctx.BeginEvent_DEBUG("Classify");
				DoUpdate(CLASSIFYBISECTORSPSO);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.counters), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.EndEvent_DEBUG();

				ctx.BeginEvent_DEBUG("Reserve");
				ctx.AddUAVBarrier(resources.GetResource(updateResources.commandBuffer), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.counters), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				SetupIndirect(GETSPLITARGSPSO);
				DoUpdate(RESERVEBISECTORSPSO);
				ctx.EndEvent_DEBUG();

				ctx.BeginEvent_DEBUG("Bisect");
				ctx.AddUAVBarrier(resources.GetResource(updateResources.set1), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.allocations), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				DoUpdate(BISECTBISECTORSPSO);
				ctx.EndEvent_DEBUG();

				ctx.BeginEvent_DEBUG("Bisect Neighbor Update");
				ctx.AddUAVBarrier(planet.heMesh.neighborBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(planet.heMesh.bisectorBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				DoUpdate(NEIGHBORUPDATESPSO);
				ctx.EndEvent_DEBUG();

				ctx.BeginEvent_DEBUG("Merge");
				ctx.AddUAVBarrier(planet.heMesh.neighborBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(planet.heMesh.bisectorBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(planet.heMesh.cbtBuffer.GetBuffer(), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				DoUpdate(MERGEPSO, 20);
				ctx.AddUAVBarrier(planet.heMesh.bisectorBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(planet.heMesh.neighborBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.AddUAVBarrier(resources.GetResource(updateResources.allocations), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				ctx.EndEvent_DEBUG();

				ctx.BeginEvent_DEBUG("Merge Neighbor Update");
				DoUpdate(MERGENEIGHBORS1PSO, 20);
				ctx.AddUAVBarrier(planet.heMesh.neighborBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
				DoUpdate(MERGENEIGHBORS2PSO, 20);
				ctx.EndEvent_DEBUG();


				ctx.EndEvent_DEBUG();
			});

	    planet.heMesh.cbtBuffer.SumReduction_GPU(frameGraph);
		return &res;
	}


	/************************************************************************************************/


	void PlanetTestPass(ExtraForwardPassInputs& inputs)
	{
#if 0
		auto& planets = PlanetComponent::GetComponent();

		if (planets.size())
		{
			struct TestPass
			{
				FrameResourceHandle renderTarget;
				FrameResourceHandle depthTarget;
				FrameResourceHandle CBT;
			};

			inputs.frameGraph.AddNode<TestPass>(
				{},
				[&](FrameGraphNodeBuilder& builder, TestPass& data)
				{
					data.renderTarget	= builder.RenderTarget(inputs.renderTarget);
					data.depthTarget	= builder.DepthTarget(inputs.depthTarget);
					data.CBT			= builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(64*KILOBYTE), DeviceAccessState::DASCopyDest);

					builder.Requires(PlanetTestPSO);
					builder.Requires(SumReductionCBTPSO);
				},
				[=](TestPass& data, const ResourceHandler& frameResources, IDirectContext& ctx, iAllocator& allocator)
				{
					constexpr auto t = 2 << (4 - 1);

					ctx.BeginEvent_DEBUG("Planet Rendering Pass");

					constexpr uint D = 4;
					std::bitset<1024> CBT;

					//static_vector<uint32_t, 64> CBT;
					//CBT.SetFull();

					uint TriangleCount = 0;
					CBT[0] = D;
#if 1

					
					auto temp = D * ipow(2u, D);

					CBT[D * ipow(2u, D) +  0] = 1;
					CBT[D * ipow(2u, D) +  1] = 1;
					CBT[D * ipow(2u, D) +  2] = 1;
					CBT[D * ipow(2u, D) +  3] = 1;
					CBT[D * ipow(2u, D) +  4] = 1;
					CBT[D * ipow(2u, D) +  5] = 1;
					CBT[D * ipow(2u, D) +  6] = 1;
					CBT[D * ipow(2u, D) +  7] = 1;
					CBT[D * ipow(2u, D) +  8] = 1;
					CBT[D * ipow(2u, D) +  9] = 1;
					CBT[D * ipow(2u, D) + 10] = 1;
					CBT[D * ipow(2u, D) + 11] = 1;
					CBT[D * ipow(2u, D) + 12] = 1;
					CBT[D * ipow(2u, D) + 13] = 1;
					CBT[D * ipow(2u, D) + 14] = 1;
					CBT[D * ipow(2u, D) + 15] = 1;


					for (int k = 4; k > 0; k--)
					{
						auto temp = ipow(2u, 4u);
						uint width = 0x01 << (4 - k);
						
						for (int i = 0; i < temp / (2 * width); i++)
						{

							uint x = 0;
							uint y = 0;
							for (int j = 0; j < width; j++)
							{
								int idx = k * ipow(2u, 4u) + 2 * i * width + j;
								x = x << 1 | CBT[idx];
							}

							for (int j = 0; j < width; j++)
							{
								int idx = k * ipow(2u, 4u) + 2 * i * width + j + width;
								y = y << 1 | CBT[idx];
							}

							uint z = x + y;
							for (int j = 0; j < width * 2; j++)
							{
								int idx = (k - 1) * ipow(2u, 4u) + j + width * 2 * i;
								CBT[idx] = (z >> (2 * width - j - 1)) & 1;
							}
						}
						int x = 0;
					}

					int x = 0;

					//for (int i = 0; i < 4; i++)
					//{
					//	uint x =
					//		(CBT[3 * ipow(2u, D) + 4 * i + 0] << 1 | CBT[3 * ipow(2u, D) + 4 * i + 1]) +
					//		(CBT[3 * ipow(2u, D) + 4 * i + 2] << 1 | CBT[3 * ipow(2u, D) + 4 * i + 3]);
					//
					//	CBT[2 * ipow(2u, D) + 0 + 4 * i] = (x >> 3) & 1;
					//	CBT[2 * ipow(2u, D) + 1 + 4 * i] = (x >> 2) & 1;
					//	CBT[2 * ipow(2u, D) + 2 + 4 * i] = (x >> 1) & 1;
					//	CBT[2 * ipow(2u, D) + 3 + 4 * i] = (x >> 0) & 1;
					//}

					//for (auto& b : std::span(CBT.begin() + ipow(2u, D), CBT.end()))
					TriangleCount = CBT.count();
#else
					CBT[ipow(2u, D) +  1] = 0;
					CBT[ipow(2u, D) +  2] = 0;
					CBT[ipow(2u, D) +  3] = 0;
					CBT[ipow(2u, D) +  4] = 0;
					CBT[ipow(2u, D) +  5] = 0;
					CBT[ipow(2u, D) +  6] = 0;
					CBT[ipow(2u, D) +  7] = 0;
					CBT[ipow(2u, D) +  8] = 0;
					CBT[ipow(2u, D) +  9] = 0;
					CBT[ipow(2u, D) + 10] = 0;
					CBT[ipow(2u, D) + 11] = 0;
					CBT[ipow(2u, D) + 12] = 0;
					CBT[ipow(2u, D) + 13] = 0;
					CBT[ipow(2u, D) + 14] = 0;
					CBT[ipow(2u, D) + 15] = 0;
#endif
					auto reserve = ctx.ReserveDirectUploadSpace(sizeof(CBT));
					memcpy(reserve.buffer, &CBT, sizeof(CBT));

					ctx.CopyBuffer(reserve, frameResources.CopyDest(data.CBT, ctx, Sync_All_Shading, Sync_Copy));

					ctx.SetComputePipelineState(SumReductionCBTPSO, allocator);
					ctx.SetComputeUnorderedAccessView(1, frameResources.UAV(data.CBT, ctx, Sync_Copy, Sync_Compute));

					for (int i = D - 1; i >= 0; --i)
					{
						ctx.SetComputeConstantValue(0, 1, &i);
						ctx.Dispatch({ 1, 1, 1 });
						ctx.AddUAVBarrier(frameResources.GetResource(data.CBT));
					}

					ctx.SetGraphicsPipelineState(PlanetTestPSO, allocator);
					ctx.SetGraphicsUnorderedAccessView(1, frameResources.GetResource(data.CBT));
					ctx.SetRenderTargets({ frameResources.RenderTarget(data.renderTarget, ctx, Sync_Compute, Sync_Draw) });
					ctx.SetScissorAndViewports({ frameResources.GetResource(data.renderTarget) });
					ctx.Draw(3 * TriangleCount);

					ctx.EndEvent_DEBUG();
				});
		}
#endif
	}


}	/************************************************************************************************/


/**********************************************************************

Copyright (c) 2016-2024 Robert May

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**********************************************************************/
