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


namespace
{
    const bool useGeoSphere = true;

    struct TerrainRenderingState : ExampleState
    {
        TerrainRenderingState() :
            textureStreamingEngine  { GetRenderSystem(), GetThreads(), GetAllocatorMT() },
            worldRender             { GetRenderSystem(), GetAllocatorMT(),{},{} },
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

            runOnceQueue            { GetAllocator() }
        {
            RegisterPlanetRenderingPipelineStates(GetRenderSystem(), GetTempAllocator());

            std::println("Creating scene!");

            const double offset = 0.0;

            auto cameraNode         = GetZeroedNode();
            auto& cameraNodeView    = cameraObj->AddView<SceneNodeView>(cameraNode);
            auto& camera            = cameraObj->AddView<CameraView>();

            camera.SetCameraNode(cameraNode);
            camera.SetCameraAspectRatio(GetRenderWindow().GetAspectRatio());
            if (useGeoSphere)
                cameraNodeView.TranslateWorld({ offset, offset + 501.09, 4 });
                //cameraNodeView.TranslateWorld({ offset, offset, 4 });
            else 
                cameraNodeView.TranslateWorld({ offset, offset + 4, 4 });

            cameraNodeView.Pitch(-pi / 6.0);
            activeCamera    = camera;


            const char* testMesh = nullptr;
            if (useGeoSphere)
                testMesh = R"(assets\suzanne.obj)";
            else 
                testMesh = R"(assets\testQuad.obj)";

            auto& planetNodeView = planetObj->AddView<SceneNodeView>(GetZeroedNode());
            auto& planetView = planetObj->AddView<PlanetView>(testMesh, GetAllocator());

            auto& planetData = planetView.GetData();
            if (useGeoSphere)
                planetNodeView.TranslateWorld({ offset, offset - 2, 0 });
            else
                planetNodeView.TranslateWorld({ offset, offset, -2 });

            //Roll(*planetObj, pi / 2.0f);
            //Yaw(*planetObj, pi);

            runOnceQueue.push_back(
                [this](FrameGraph& frameGraph)
                {
                    Apply(*planetObj,
                        [&](PlanetView& planetView)
                        {
                            planetView->heMesh.cbtBuffer.Upload(frameGraph);
                        });
                });

            SetVSync(vsync);
        }

        ~TerrainRenderingState() override
        {
            scene.ClearScene();
            ReleaseGameObject(*cameraObj);

            cameraObj = nullptr;

            ReleasePlanetRenderingPipelineStates(GetRenderSystem());
        }

        UpdateTask* Update(EngineCore& core, UpdateDispatcher& dispatcher, double dt) override
        {
            a = Clock.now();
            if (useGeoSphere)
            {
                SetPositionW(GetSceneNode(*planetObj), double3{ 0, 0, 4.0 + -750 * (1 + cos(runningTime)) / 2.0f});
                Yaw(*planetObj, dt / 2.0f);
            }
                //Yaw(*planetObj, 1.0 / 60.0);


            if (run)
                runningTime += dt;

            return nullptr;
        }


        void DrawUI() override final
        {
            double3 xyz = GetWorldPosition(*cameraObj);

#if 1
            ImGui::SetNextWindowPos({ 0, 0 });
            if (ImGui::Begin("Info", nullptr))
            {
#if 1
                //ImGui::Text("Debug build");
                ImGui::Text("Release build: " __DATE__);
#else
                ImGui::Text("Release build: " __DATE__);
#endif

                const char* modeTexts[] = {
                    "Adaptive",
                    "Subdivide",
                    "Decimate",
                    "Pause",
                    "DecimateAll",
                };

#if 1
                ImGui::Combo("SubDiv Mode", (int*)&mode, modeTexts, 5);

                if (captureSimplify)
                    ImGui::Text("Capturing next simplify");
                else
                    ImGui::Text("Press O to capture");

                if (update)
                    ImGui::Text("Updating Bisectors");
                else
                    ImGui::Text("Press P to enable mesh updates.");

                if (singleStep)
                    ImGui::Text("Single step updates enabled.");
                else
                    ImGui::Text("Press U to enable single step updates.");
#endif

                ImGui::Text("Press K to decimate, L to simplify");

                ImGui::Text("FPS: %u", GetFPS());
                ImGui::Text("FPS Time: %f ms", 1000.0f / GetFPS());
                ImGui::Text("CPU Time: %f ms", (float)d.count() / 1000.0f);
                ImGui::Text("Camera Position : %fkm, %fkm, %fkm", xyz.x / 1000.0, xyz.y / 1000.0, xyz.z / 1000.0);

            }   ImGui::End();
#endif
        }


        UpdateTask* Draw(UpdateTask* updateTask, EngineCore& core, UpdateDispatcher& dispatcher, double dt, FrameGraph& frameGraph) override
        {
            runOnceQueue.Process(frameGraph);

            auto& cameraUpdate = cameras.QueueCameraUpdate(dispatcher);
            auto& transformUpdate = QueueTransformUpdateTask(dispatcher);

            cameraUpdate.AddInput(transformUpdate);

            ClearDepthBuffer(frameGraph, depthBuffer.Get(), 1.0f);

            DrawSceneDescription sceneDesc{
                .camera     = activeCamera,
                .scene      = scene,
                .dt         = dt,
                .t          = GetRunningTime(),

                .gbuffer    = gbuffer,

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

            Apply(
                *planetObj, 
                [&](PlanetView& view)
                {
                    view->debugMode = (uint32_t)mode;
                });

            auto update = UpdatePlanetMesh(frameGraph, transformUpdate, *planetObj, activeCamera);
            PlanetDrawTest(
                frameGraph,
                transformUpdate,
                update->commandBuffer,
                *planetObj,
                activeCamera,
                GetRenderWindow().GetBackBuffer(),
                depthBuffer.Get());

            return nullptr;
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

            if (singleStep && mode != TessellationMode::Pause)
                mode = TessellationMode::Pause;

            if (torture)
            {
                constexpr uint frameCount = 4;
                if ((tortureFrameCounter / frameCount) % 4 == 0)
                    mode = TessellationMode::Tessellate;
                else if ((tortureFrameCounter / frameCount) % 4 == 1)
                    mode = TessellationMode::Decimate;
                else if ((tortureFrameCounter / frameCount) % 4 == 2)
                    mode = TessellationMode::Tessellate;
                else if ((tortureFrameCounter / frameCount) % 4 == 3)
                    mode = TessellationMode::DecimateAll;

                tortureFrameCounter++;

                if (captureTorture && tortureFrameCounter > 20)
                {
                    captureTorture = false;
                    torture = false;
                    PIXEndCapture(false);
                }
            }

            //std::this_thread::sleep_for(std::chrono::milliseconds{ 62 });
        }

        bool EventHandler(struct Event& evt) final override
        {
            if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_P && evt.Action == Event::InputAction::Release)
            {
                if (mode == TessellationMode::Pause)
                    mode = TessellationMode::Adaptive;
                else if (mode == TessellationMode::Adaptive)
                    mode = TessellationMode::Pause;
                else
                    mode = TessellationMode::Adaptive;
                
                singleStep = false;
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
                mode = TessellationMode::DecimateAll;
                if (captureSimplify)
                {
                    PIXBeginCapture(PIX_CAPTURE_GPU, nullptr);
                    std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
                }
                return true;
            }
            else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_Y && evt.Action == Event::InputAction::Release)
            {
                captureTorture = true;
                return true;
            }
            else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_O && evt.Action == Event::InputAction::Release)
            {
                update = true;
                captureSimplify = true;
                mode = TessellationMode::Decimate;
                singleStep = true;

                PIXBeginCapture(PIX_CAPTURE_GPU, nullptr);
                std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
                return true;
            }
            else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_U && evt.Action == Event::InputAction::Release)
            {
                singleStep = !singleStep;
                return true;
            }
            else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_T && evt.Action == Event::InputAction::Release)
            {
                torture = !torture;

                if (torture)
                {
                    singleStep = false;
                    mode = TessellationMode::Tessellate;
                    tortureFrameCounter = 0;


                    if (captureTorture)
                    {
                        PIXBeginCapture(PIX_CAPTURE_GPU, nullptr);
                        std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
                    }
                }
                else
                {
                    singleStep = true;
                    mode = TessellationMode::Pause;
                }
                 
                return true;
            }
            else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_V && evt.Action == Event::InputAction::Release)
            {
                SetVSync(vsync);
                vsync = !vsync;
                return true;
            }
            else if (evt.InputSource == Event::InputType::Keyboard && evt.mData1.mKC[0] == KC_SPACE && evt.Action == Event::InputAction::Pressed)
            {
                run = !run;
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

        GameObject* cameraObj = nullptr;
        GameObject* planetObj = nullptr;

        CameraHandle                activeCamera = InvalidHandle;

        RunOnceQueue<void(FrameGraph&)> runOnceQueue;

        bool singleStep = true;
        bool update = false;
        bool captureSimplify = false;
        bool captureTorture = false;
        bool torture = false;
        bool vsync = true;
        uint tortureFrameCounter = 0;

        bool run = true;
        double runningTime = 0.0;

        enum class TessellationMode
        {
            Adaptive = 0,
            Tessellate = 1,
            Decimate = 2,
            Pause = 3,
            DecimateAll = 4,
        }   mode = TessellationMode::Pause;

        static const std::chrono::high_resolution_clock Clock;
        std::chrono::high_resolution_clock::time_point  a;
        std::chrono::high_resolution_clock::time_point  b;
        std::chrono::microseconds                       d;
    };
}

int main()
{
    std::println("starting!");
    return RunExample<TerrainRenderingState>(ExampleDescription{ .WH = { 1920, 1080 }, .windowName = "Basic Terrain Rendering!", .debugMode = false, .fullscreen = false, .vsync = true });
}

