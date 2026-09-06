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

using namespace FlexKit;
using namespace std::chrono_literals;


constexpr PSOHandle DRAWHEMESHPSO = PSOHandle{ GetTypeGUID(DrawHEMESHPSO) };


LoadPipelineStateRes LoadDrawHEMesh(IRenderSystem& renderSystem, iAllocator& allocator)
{
    return PipelineBuilder{ renderSystem, allocator }.
        AddInputTopology(ETopology::EIT_TRIANGLE).
        AddVertexShader("DrawHEVMain", R"(assets\shaders\HE\DebugDraw.hlsl)", { .enableDebug = true }).
        AddPixelShader("DrawHEPMain", R"(assets\shaders\HE\DebugDraw.hlsl)", { .enableDebug = true }).
        AddDepthStencilFormat(DeviceFormat::D32_FLOAT).
        AddRasterizerState({.CullMode = ECullMode::NONE }).
        AddRenderTargetState({  .targetCount = 1, 
                                .targetFormats = {DeviceFormat::R16G16B16A16_FLOAT}}).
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

        heMesh                  { LoadHalfEdgeMesh(R"(assets\marie.obj)", GetAllocator()) },
        runOnceQueue            { GetAllocator() }
    {
        const double offset = 0.0;

        auto cameraNode         = GetZeroedNode();
        auto& cameraNodeView    = cameraObj->AddView<SceneNodeView>(cameraNode);
        auto& camera            = cameraObj->AddView<CameraView>();
        camera.SetCameraNode(cameraNode);
        camera.SetCameraAspectRatio(GetRenderWindow().GetAspectRatio());
        cameraNodeView.TranslateWorld({ offset, offset + 1.2, 1 });
        activeCamera = camera;

        auto planetNode         = GetZeroedNode();
        auto& planetView        = planetObj->AddView<PlanetView>();
        auto& planetNodeView    = planetObj->AddView<SceneNodeView>(planetNode);
        planetNodeView.TranslateWorld({ offset, offset, 0 });

        runOnceQueue.push_back(
            [this](FrameGraph& frameGraph)
            {
                heMesh.cbtBuffer.Upload(frameGraph);
            });
            
        GetRenderSystem().RegisterPSOLoader(DRAWHEMESHPSO, LoadDrawHEMesh);
        GetRenderSystem().QueuePSOLoad(DRAWHEMESHPSO);
        GetRenderSystem().WaitForPSO(DRAWHEMESHPSO, GetTempAllocator());

        auto rootSignature = GetRenderSystem().GetPSORootSignature(DRAWHEMESHPSO);
        indirectLayout = GetRenderSystem().CreateIndirectLayout(
                {  
                    IndirectDrawDescription::Constant(24, 1),
                    IndirectDrawDescription::Draw()
                },
                GetAllocator(), 
                rootSignature);
    }

    ~TerrainRenderingState()
    {
        scene.ClearScene();
        ReleaseGameObject(*cameraObj);
    }

    UpdateTask* Update(EngineCore& core, UpdateDispatcher& dispatcher, double dt) override
    {
        a = Clock.now();
        Yaw(*planetObj, dt / 10.0);

        return nullptr;
    }


    void DrawUI() override final
    {
        double3 xyz = GetWorldPosition(*cameraObj);

        ImGui::SetNextWindowPos({ 0, 0 });
        ImGui::SetNextWindowSize({ 1280, 200});
        if (ImGui::Begin("Info", nullptr, ImGuiWindowFlags_NoResize))
        {
            ImGui::Text("FPS: %u", GetFPS());
            ImGui::Text("FPS Time: %f ms", 1000.0f / GetFPS());
            ImGui::Text("CPU Time: %f ms", (float)d.count() / 1000.0f);
            ImGui::Text("Camera Position : %fkm, %fkm, %fkm", xyz.x / 1000.0, xyz.y / 1000.0, xyz.z / 1000.0);
            ImGui::Text("Bisector Count: %u", heMesh.biSectorCount);
        }   ImGui::End();
        
    }


    UpdateTask* Draw(UpdateTask* updateTask, EngineCore& core, UpdateDispatcher& dispatcher, double dt, FrameGraph& frameGraph) override
    {
        runOnceQueue.Process(frameGraph);

        auto& cameraUpdate      = cameras.QueueCameraUpdate(dispatcher);
        auto& transformUpdate   = QueueTransformUpdateTask(dispatcher);

        cameraUpdate.AddInput(transformUpdate);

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

        ClearDepthBuffer(frameGraph, depthBuffer.Get(), 1.0f);
        auto res = worldRender.DrawScene(dispatcher, frameGraph, sceneDesc, targets, GetAllocatorMT(), GetTempAllocatorMT());

        DrawHEMesh(frameGraph, transformUpdate);

        return nullptr;
    }


    void DrawHEMesh(FrameGraph& frameGraph, UpdateTask& transformupdate)
    {
        //heMesh.cbtBuffer.SumReduction_GPU(frameGraph);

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
            }, 
            [&](ResourceHandler& resources, IDirectContext& ctx, iAllocator& allocator)
            {
                auto constants = GetCameraConstants(activeCamera);
                CBPushBuffer cbBuffer = resources.ReserveCB(AlignedSize(sizeof(constants)));
                ConstantBufferDataSet cbSet{ constants, cbBuffer };

                float4x4_GPU wt = (float4x4)GetWT(*planetObj);

                ctx.BeginEvent_DEBUG("Debug draw Bisectors");
                ctx.SetGraphicsPipelineState(DRAWHEMESHPSO, allocator);
                ctx.SetRenderTargets({ GetRenderWindow().GetBackBuffer() }, true, depthBuffer.Get());
                ctx.SetGraphicsConstantBufferView(0, cbSet);
                ctx.SetGraphicsShaderResourceView(0, heMesh.bisectorBuffer);
                ctx.SetGraphicsShaderResourceView(1, heMesh.heBuffer);
                ctx.SetGraphicsShaderResourceView(2, heMesh.vertexBuffer);
                ctx.SetGraphicsShaderResourceView(3, heMesh.cbtBuffer.GetBuffer());
                ctx.SetGraphicsShaderResourceView(4, heMesh.indexBuffer);
                ctx.SetGraphicsConstantValue(16, wt);
                ctx.SetGraphicsConstantValue(1, heMesh.depth0, 16);
                ctx.SetGraphicsConstantValue(1, heMesh.depthMax, 17);
                ctx.Draw(heMesh.biSectorCount * 3);
                ctx.EndEvent_DEBUG();
            });
    }


    void PostDraw(EngineCore& core, double dt) override final
    {
        worldRender.passHistories.GetHistory(GetRenderSystem(), activeCamera)->EndFrame();
        b = Clock.now();
        d = std::chrono::duration_cast<std::chrono::microseconds>(b - a);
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

    HalfEdgeMesh    heMesh;
    IndirectLayout  indirectLayout;


    static const std::chrono::high_resolution_clock Clock;
    std::chrono::high_resolution_clock::time_point a;
    std::chrono::high_resolution_clock::time_point b;
    std::chrono::microseconds d;
};

int main()
{
    return RunExample<TerrainRenderingState>(ExampleDescription{ .WH = { 1280, 720 }, .windowName = "Basic Terrain Rendering!" });
}
