#include <ExampleFramework.hpp>
#include <WorldRender.hpp>
#include <TextureStreamingUtilities.hpp>
#include <ShadowMapping.hpp>
#include <Transforms.hpp>
#include "CameraComponent.hpp"
#include <objloader.hpp>
#include <imgui.h>

#include <CBT.hpp>
#include <PlanetComponent.hpp>
#include <ModifiableShape.hpp>
#include <HalfEdgeMesh.hpp>
#include <chrono>

#include <print>
#include <pix3.h>

using namespace FlexKit;
using namespace std::chrono_literals;


constexpr PSOHandle GETDISPATCARGSPSO       = PSOHandle{ GetTypeGUID(GETDISPATCARGSPSO) };
constexpr PSOHandle GETSPLITARGSPSO         = PSOHandle{ GetTypeGUID(GETSPLITARGSPSO) };
constexpr PSOHandle RESETCOMMANDSSPSO       = PSOHandle{ GetTypeGUID(RESETCOMMANDSSPSO) };
constexpr PSOHandle CLASSIFYBISECTORSPSO    = PSOHandle{ GetTypeGUID(CLASSIFYBISECTORSPSO) };
constexpr PSOHandle RESERVEBISECTORSPSO     = PSOHandle{ GetTypeGUID(RESERVEBISECTORSPSO) };
constexpr PSOHandle BISECTBISECTORSPSO      = PSOHandle{ GetTypeGUID(BISECTBISECTORSPSO) };
constexpr PSOHandle NEIGHBORUPDATESPSO      = PSOHandle{ GetTypeGUID(NEIGHBORUPDATESPSO) };
constexpr PSOHandle MERGEPSO                = PSOHandle{ GetTypeGUID(MERGEPSO) };
constexpr PSOHandle MERGENEIGHBORSPSO       = PSOHandle{ GetTypeGUID(MERGENEIGHBORSPSO) };

constexpr PSOHandle SETUPDRAWPSO            = PSOHandle{ GetTypeGUID(SETUPDRAWPSO) };
constexpr PSOHandle DRAWHEMESHPSO           = PSOHandle{ GetTypeGUID(DrawHEMESHPSO) };

#ifdef _DEBUG
#define DEBUGSHADERS true
#else
#define DEBUGSHADERS true
#endif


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

LoadPipelineStateRes LoadMergeNeighborsPSO(IRenderSystem& renderSystem, iAllocator& allocator)
{
    return PipelineBuilder{ renderSystem, allocator }.
        AddComputeShader("MergeNeighborsMain", R"(assets\shaders\HE\UpdateBisectors.hlsl)", { .enableDebug = DEBUGSHADERS }).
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
        AddVertexShader("DrawHEVMain", R"(assets\shaders\HE\DebugDraw.hlsl)",   { .enableDebug = DEBUGSHADERS }).
        AddPixelShader("DrawHEPMain", R"(assets\shaders\HE\DebugDraw.hlsl)",    { .enableDebug = DEBUGSHADERS }).
        AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
        AddRasterizerState({.CullMode = ECullMode::NONE }).
        AddRenderTargetState({  .targetCount    = 1, 
                                .targetFormats  = {DeviceFormat::R16G16B16A16_FLOAT}}).
        Build(renderSystem, allocator);
}

struct TerrainRenderingState : ExampleState
{
    TerrainRenderingState() : 
        textureStreamingEngine  { GetRenderSystem(), GetThreads(), GetAllocatorMT() },
        worldRender             { GetRenderSystem(), GetAllocatorMT(), {}, {}}, 
        shadowMapper            { GetRenderSystem(), GetAllocator() },

        visibilityComponent     { GetAllocatorMT() },
        cameras                 { GetAllocator() },
        materials               { GetRenderSystem(), GetAllocatorMT(), &textureStreamingEngine },
        shadowMaps              { GetAllocatorMT() },
        lights                  { GetAllocator() },
        scene                   { GetAllocator() }, 
        brushes                 { GetAllocator() },
        planet                  { GetAllocator() },

        gbuffer                 { GetRenderWindow().GetWH(), GetRenderSystem() },
        depthBuffer             { GetRenderSystem(), GetRenderWindow().GetWH() },

        cameraObj               { &AllocateGameObject() },
        planetObj               { &AllocateGameObject() },

        heMesh                  { LoadHalfEdgeMesh(R"(assets\testCube.obj)", GetAllocator()) },
        runOnceQueue            { GetAllocator() }
    {
        std::println("Creating scene!");

        const double offset = 0.0;

        auto cameraNode         = GetZeroedNode();
        auto& cameraNodeView    = cameraObj->AddView<SceneNodeView>(cameraNode);
        auto& camera            = cameraObj->AddView<CameraView>();
        camera.SetCameraNode(cameraNode);
        camera.SetCameraAspectRatio(GetRenderWindow().GetAspectRatio());
        cameraNodeView.TranslateWorld({ offset, offset, 4 });
        activeCamera = camera;

        auto planetNode         = GetZeroedNode();
        auto& planetView        = planetObj->AddView<PlanetView>();
        auto& planetNodeView    = planetObj->AddView<SceneNodeView>(planetNode);
        //planetNodeView.TranslateWorld({ offset, offset - 1.5, 0 });
        planetNodeView.TranslateWorld({ offset, offset, 0 });

        //Roll(*planetObj, pi / 2.0f);
        Yaw(*planetObj, pi);

        runOnceQueue.push_back(
            [this](FrameGraph& frameGraph)
            {
                heMesh.cbtBuffer.Upload(frameGraph);
            });
            

        GetRenderSystem().RegisterPSOLoader(GETDISPATCARGSPSO, LoadDispatchArgs);
        GetRenderSystem().RegisterPSOLoader(GETSPLITARGSPSO, LoadSplitArgs);
        GetRenderSystem().RegisterPSOLoader(RESETCOMMANDSSPSO, LoadResetUpdateHEMesh);
        GetRenderSystem().RegisterPSOLoader(CLASSIFYBISECTORSPSO, LoadClassifyUpdateHEMesh);
        GetRenderSystem().RegisterPSOLoader(RESERVEBISECTORSPSO, LoadReserveHEMesh);
        GetRenderSystem().RegisterPSOLoader(BISECTBISECTORSPSO, LoadBisectHEMesh);
        GetRenderSystem().RegisterPSOLoader(NEIGHBORUPDATESPSO, LoadNeighborUpdateHEMesh);
        GetRenderSystem().RegisterPSOLoader(MERGEPSO, LoadMergePSO);
        GetRenderSystem().RegisterPSOLoader(MERGENEIGHBORSPSO, LoadMergeNeighborsPSO);
        GetRenderSystem().RegisterPSOLoader(SETUPDRAWPSO, LoadGetDrawArgs);
        GetRenderSystem().RegisterPSOLoader(DRAWHEMESHPSO, LoadDrawHEMesh);
        
        GetRenderSystem().QueuePSOLoad(GETDISPATCARGSPSO);
        GetRenderSystem().QueuePSOLoad(GETSPLITARGSPSO);
        GetRenderSystem().QueuePSOLoad(RESETCOMMANDSSPSO);
        GetRenderSystem().QueuePSOLoad(CLASSIFYBISECTORSPSO);
        GetRenderSystem().QueuePSOLoad(RESERVEBISECTORSPSO);
        GetRenderSystem().QueuePSOLoad(BISECTBISECTORSPSO);
        GetRenderSystem().QueuePSOLoad(NEIGHBORUPDATESPSO);
        GetRenderSystem().QueuePSOLoad(SETUPDRAWPSO);
        GetRenderSystem().QueuePSOLoad(DRAWHEMESHPSO);
        GetRenderSystem().QueuePSOLoad(MERGEPSO);
        GetRenderSystem().QueuePSOLoad(MERGENEIGHBORSPSO);
        GetRenderSystem().WaitForPSO(RESETCOMMANDSSPSO, GetTempAllocator());

        auto rootSignature = GetRenderSystem().GetPSORootSignature(RESETCOMMANDSSPSO);
        indirectLayout = GetRenderSystem().CreateIndirectLayout(
                {  
                    IndirectDrawDescription::Constant(1, 0),
                    IndirectDrawDescription::Dispatch()
                },
                GetAllocator(), 
                rootSignature);

        drawLayout = GetRenderSystem().CreateIndirectLayout(
            {
                IndirectDrawDescription::Draw()
            },
            GetAllocator());
    }

    ~TerrainRenderingState()
    {
        scene.ClearScene();
        ReleaseGameObject(*cameraObj);

        cameraObj = nullptr;
    }

    UpdateTask* Update(EngineCore& core, UpdateDispatcher& dispatcher, double dt) override
    {
        a = Clock.now();
        Yaw(*planetObj, dt / 2.0f);

        return nullptr;
    }


    void DrawUI() override final
    {
        double3 xyz = GetWorldPosition(*cameraObj);

#if 1
        ImGui::SetNextWindowPos({ 0, 0 });
        //ImGui::SetNextWindowSize({ 1280, 200});
        if (ImGui::Begin("Info", nullptr))
        {
#if _DEBUG
            ImGui::Text("Debug build");
#else
            ImGui::Text("Release build: " __DATE__);
#endif

            const char* modeTexts[] = {
                "None",
                "Subdivide",
                "Decimate"
            };
             
#if _DEBUG
            ImGui::Combo("SubDiv Mode", (int*)&mode, modeTexts, 3);

            if (captureSimplify)
                ImGui::Text("Capturing next simplify");
            else
                ImGui::Text("Press O to capture");

            if (update)
                ImGui::Text("Updating Bisectors");
            else
                ImGui::Text("Press P to enable mesh updates.");
#endif

            ImGui::Text("Press K to decimate, L to simplify");

            ImGui::Text("FPS: %u", GetFPS());
            ImGui::Text("FPS Time: %f ms", 1000.0f / GetFPS());
            ImGui::Text("CPU Time: %f ms", (float)d.count() / 1000.0f);
            ImGui::Text("Camera Position : %fkm, %fkm, %fkm", xyz.x / 1000.0, xyz.y / 1000.0, xyz.z / 1000.0);
            ImGui::Text("Bisector input Count: %u", heMesh.biSectorCount);

        }   ImGui::End();
#endif
    }


    UpdateTask* Draw(UpdateTask* updateTask, EngineCore& core, UpdateDispatcher& dispatcher, double dt, FrameGraph& frameGraph) override
    {
        runOnceQueue.Process(frameGraph);

        auto& cameraUpdate      = cameras.QueueCameraUpdate(dispatcher);
        auto& transformUpdate   = QueueTransformUpdateTask(dispatcher);

        cameraUpdate.AddInput(transformUpdate);

        ClearDepthBuffer(frameGraph, depthBuffer.Get(), 1.0f);

        DrawSceneDescription sceneDesc{
            .camera                 = activeCamera,
            .scene                  = scene,
            .dt                     = dt, 
            .t                      = GetRunningTime(),
            
            .gbuffer                = gbuffer,

            .transformDependency    = transformUpdate,
            .cameraDependency       = cameraUpdate,
        };

        WorldRender_Targets targets{
            .RenderTarget   = GetRenderWindow().GetBackBuffer(),
            .DepthTarget    = depthBuffer,
        };

        auto res = worldRender.DrawScene(dispatcher, frameGraph, sceneDesc, targets, GetAllocatorMT(), GetTempAllocatorMT());

        frameGraph.AddMemoryPool(worldRender.UAVPool);
        frameGraph.AddMemoryPool(worldRender.RTPool);
        frameGraph.AddMemoryPool(worldRender.UAVTexturePool);

        if (update)
        {
            UpdateHEMesh(frameGraph, transformUpdate);
            update = !update;
        }
        

        DrawHEMesh(frameGraph, transformUpdate);

        return nullptr;
    }


    void UpdateHEMesh(FrameGraph& frameGraph, UpdateTask& transformupdate)
    {
        struct UpdateResources
        {
            FrameResourceHandle cbt;
            FrameResourceHandle commandBuffer;
            FrameResourceHandle set1;
            FrameResourceHandle set2;
            FrameResourceHandle indirectArgsBuffer;
            FrameResourceHandle counters;
            FrameResourceHandle allocations;
        };
        frameGraph.AddNode2(
            [&](FrameGraphNodeBuilder& builder)
            {
                builder.AddDataDependency(transformupdate);
                builder.UnorderedAccess(heMesh.bisectorBuffer);
                builder.UnorderedAccess(heMesh.neighborBuffer);

                UpdateResources out{
                    .cbt                = builder.UnorderedAccess(heMesh.cbtBuffer.GetBuffer()),
                    .commandBuffer      = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(MEGABYTE), DeviceAccessState::DASUAV),
                    .set1               = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(MEGABYTE), DeviceAccessState::DASUAV),
                    .set2               = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(MEGABYTE), DeviceAccessState::DASUAV),
                    .indirectArgsBuffer = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(KILOBYTE), DeviceAccessState::DASUAV),
                    .counters           = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(KILOBYTE), DeviceAccessState::DASUAV),
                    .allocations        = builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(sizeof(uint3) * uint32_t(1 << 14)), DeviceAccessState::DASUAV),
                };

                builder.SetDebugName(out.allocations, "AllocationTable");
                builder.SetDebugName(out.counters, "Counters");
                builder.SetDebugName(out.set1, "SplitSet");
                builder.SetDebugName(out.set2, "MergeSet");
      
                return out;
            },
            [&](UpdateResources updateResources, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
            {
                ctx.BeginEvent_DEBUG("Update CBT Mesh");
                ctx.DiscardResource(resources.UAV(updateResources.indirectArgsBuffer, ctx, Sync_None, Sync_Compute));
                ctx.DiscardResource(resources.UAV(updateResources.commandBuffer, ctx, Sync_None, Sync_Compute));
                ctx.DiscardResource(resources.UAV(updateResources.set1, ctx, Sync_None, Sync_Compute));
                ctx.DiscardResource(resources.UAV(updateResources.set2, ctx, Sync_None, Sync_Compute));
                resources.UAV(updateResources.cbt, ctx);

                auto SetupIndirect = [&](PSOHandle state)
                    {
                        resources.UAV(updateResources.indirectArgsBuffer, ctx);
                        resources.GetResource(updateResources.counters);
                        ctx.FlushBarriers();

                        ctx.SetComputePipelineState(state, allocator);
                        ctx.SetComputeUnorderedAccessView(0, resources.GetResource(updateResources.indirectArgsBuffer));
                        ctx.SetComputeUnorderedAccessView(1, resources.GetResource(updateResources.counters));
                        ctx.SetComputeUnorderedAccessView(2, heMesh.cbtBuffer.GetBuffer());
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
                        ctx.SetComputeDescriptorSet(0, heMesh.descriptorSet);
                        ctx.SetComputeUnorderedAccessView(0, resources.GetResource(updateResources.counters));
                        ctx.SetComputeUnorderedAccessView(1, resources.GetResource(updateResources.commandBuffer));
                        ctx.SetComputeUnorderedAccessView(2, resources.GetResource(updateResources.set1));
                        ctx.SetComputeUnorderedAccessView(3, resources.GetResource(updateResources.set2));
                        ctx.SetComputeUnorderedAccessView(4, resources.GetResource(updateResources.allocations));
                        ctx.SetComputeConstantValue(1, heMesh.depth0, 1);
                        ctx.SetComputeConstantValue(1, heMesh.depthMax, 2);
                        ctx.SetComputeConstantValue(1, (uint32_t)mode, 3);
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

                ctx.BeginEvent_DEBUG("Neighbor Update");
                ctx.AddUAVBarrier(heMesh.neighborBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
                ctx.AddUAVBarrier(heMesh.bisectorBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
                DoUpdate(NEIGHBORUPDATESPSO);
                ctx.EndEvent_DEBUG();

                ctx.BeginEvent_DEBUG("Merge");
                ctx.AddUAVBarrier(heMesh.neighborBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
                ctx.AddUAVBarrier(heMesh.bisectorBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
                ctx.AddUAVBarrier(heMesh.cbtBuffer.GetBuffer(), -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
                DoUpdate(MERGEPSO, 20);
                ctx.AddUAVBarrier(heMesh.bisectorBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
                ctx.AddUAVBarrier(heMesh.neighborBuffer, -1, DeviceLayout::Unknown, Sync_Compute, Sync_Compute);
                ctx.EndEvent_DEBUG();

                ctx.BeginEvent_DEBUG("Merge Neighbors");
                DoUpdate(MERGENEIGHBORSPSO, 20);
                ctx.EndEvent_DEBUG();


                ctx.EndEvent_DEBUG();
            });

        heMesh.cbtBuffer.SumReduction_GPU(frameGraph);
    }


    void DrawHEMesh(FrameGraph& frameGraph, UpdateTask& transformupdate)
    {
        frameGraph.AddNode2(
            [&](FrameGraphNodeBuilder& builder)
            {
                builder.AddDataDependency(transformupdate);
                builder.RenderTarget(GetRenderWindow().GetBackBuffer());
                builder.DepthTarget(depthBuffer.Get());
                builder.NonPixelShaderResource(heMesh.bisectorBuffer);
                builder.NonPixelShaderResource(heMesh.heBuffer);
                builder.NonPixelShaderResource(heMesh.vertexBuffer);
                builder.NonPixelShaderResource(heMesh.cbtBuffer.GetBuffer());

                return builder.AcquireVirtualResource(GPUResourceDesc::UAVResource(1024), DeviceAccessState::DASUAV);
            }, 
            [&](FrameResourceHandle argumentBuffer, ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
            {
                auto constants = GetCameraConstants(activeCamera);
                CBPushBuffer cbBuffer = resources.ReserveCB(AlignedSize(sizeof(constants)));
                ConstantBufferDataSet cbSet{ constants, cbBuffer };


                ctx.BeginEvent_DEBUG("Debug draw Bisectors");
                ctx.BeginEvent_DEBUG("Setup");
                ctx.SetComputePipelineState(SETUPDRAWPSO, allocator);
                ctx.SetComputeShaderResourceView(0, heMesh.cbtBuffer.GetBuffer());
                ctx.SetComputeUnorderedAccessView(0, resources.GetResource(argumentBuffer));
                ctx.Dispatch({ 1, 1, 1 });
                ctx.EndEvent_DEBUG();

                const double4x4		wt  = GetWT(*planetObj);
                const double3		pos = ExtractTranslationVector(wt);
                const float4x4_GPU	wtf = (float4x4)ExtractScaleRotationMatrix(wt);
                const DF			posDF = GetDF(pos);

                ctx.SetGraphicsPipelineState(DRAWHEMESHPSO, allocator);
                ctx.SetRenderTargets({ GetRenderWindow().GetBackBuffer() }, true, depthBuffer.Get());
                ctx.SetGraphicsConstantBufferView(0, cbSet);
                ctx.SetGraphicsShaderResourceView(0, heMesh.bisectorBuffer);
                ctx.SetGraphicsShaderResourceView(1, heMesh.vertexBuffer);
                ctx.SetGraphicsShaderResourceView(2, heMesh.indexBuffer);
                ctx.SetGraphicsShaderResourceView(3, heMesh.cbtBuffer.GetBuffer());
                ctx.SetGraphicsConstantValue(16, &wtf, 0);
                ctx.SetGraphicsConstantValue(3, &posDF.high, 16);
                ctx.SetGraphicsConstantValue(3, &posDF.low, 20);
                ctx.SetGraphicsConstantValue(1, heMesh.depth0, 24);
                ctx.SetGraphicsConstantValue(1, heMesh.depthMax, 25);
                ctx.SetGraphicsConstantValue(1, heMesh.biSectorCount, 26);

                ctx.ExecuteIndirect(resources.IndirectArgs(argumentBuffer, ctx), drawLayout);
                ctx.EndEvent_DEBUG();
            });
    }

    void PostDraw(EngineCore& core, double dt) override final
    {
        worldRender.passHistories.GetHistory(GetRenderSystem(), activeCamera)->EndFrame();
        b = Clock.now();
        d = std::chrono::duration_cast<std::chrono::microseconds>(b - a);

        if (captureSimplify)
        {
            PIXEndCapture(false);
            captureSimplify = false;
        }
        if (mode != TessellationMode::None)
            mode = TessellationMode::None;
    }

    bool EventHandler(struct Event& evt) final override
    {
        if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_P && evt.Action == Event::InputAction::Release)
        {
            update = !update;
            return true;
        }
        else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_K && evt.Action == Event::InputAction::Release)
        {
            mode = TessellationMode::Tessellate;
            return true;
        }
       else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_L && evt.Action == Event::InputAction::Release)
       {
            mode = TessellationMode::Decimate;
            if (captureSimplify)
            {
                PIXBeginCapture(PIX_CAPTURE_GPU, nullptr);
                std::this_thread::sleep_for(std::chrono::milliseconds{ 100 });
            }
            return true;
        }
       else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_O && evt.Action == Event::InputAction::Release)
       {
            update = true;
            captureSimplify = true;

            PIXBeginCapture(PIX_CAPTURE_GPU, nullptr);
            std::this_thread::sleep_for(std::chrono::milliseconds{ 100 });
            return true;
       }

        return false;
    }

    TextureStreamingEngine      textureStreamingEngine;
    SceneVisibilityComponent    visibilityComponent;
    SceneNodeComponent          transformComponent;
    CameraComponent             cameras;
    MaterialComponent           materials;
    ShadowMapComponent          shadowMaps;
    LightComponent              lights;
    BrushComponent              brushes;
    PlanetComponent             planet;

    WorldRender                 worldRender;

    ShadowMapper                shadowMapper;

    GBuffer                     gbuffer;
    DepthBuffer                 depthBuffer;

    Scene                       scene;

    GameObject*                 cameraObj   = nullptr;
    GameObject*                 planetObj   = nullptr;

    CameraHandle                activeCamera = InvalidHandle;

    RunOnceQueue<void(FrameGraph&)> runOnceQueue;

    bool update             = false;
    bool captureSimplify    = false;

    enum class TessellationMode
    {
        None        = 0,
        Tessellate  = 1, 
        Decimate    = 2
    }   mode = TessellationMode::None;

    HalfEdgeMesh    heMesh;
    IndirectLayout  indirectLayout;
    IndirectLayout  drawLayout;

    static const std::chrono::high_resolution_clock Clock;
    std::chrono::high_resolution_clock::time_point  a;
    std::chrono::high_resolution_clock::time_point  b;
    std::chrono::microseconds                       d;
};

int main()
{
    std::println("starting!");
    return RunExample<TerrainRenderingState>(ExampleDescription{ .WH = { 1920, 1080 }, .windowName = "Basic Terrain Rendering!", .debugMode = false, .fullscreen = false, .vsync = false });
}
