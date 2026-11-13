#include <box3d/box3d.h>
#include <print>
#include <ExampleFramework.hpp>
#include <objloader.hpp>
#include <Win32Graphics.hpp>
#include <imgui.h>
#include <FrameGraph.hpp>
#include "CameraComponent.hpp"
#include "WorldRender.hpp"
#include "../../../EngineComponents/PhysX/include/PhysicsUtilities.hpp"
#include <DefaultPipelineStates.hpp>

using namespace FlexKit;

namespace
{
    struct BoxPhysicsCollider
    {
        BoxPhysicsCollider(
            b3ShapeId   IN_shape,
            b3BodyId    IN_body,
            NodeHandle  IN_node
        ) : shapeId { IN_shape },
            bodyId  { IN_body },
            node    { IN_node } {}

        ~BoxPhysicsCollider()
        {
            if (!B3_IS_NULL(shapeId))
                b3DestroyShape(shapeId, false);
            if (!B3_IS_NULL(bodyId))
                b3DestroyBody(bodyId);
            if (node != InvalidHandle)
                ReleaseNode(node);
        }

        BoxPhysicsCollider(const BoxPhysicsCollider& rhs) = delete;
        BoxPhysicsCollider& operator = (const BoxPhysicsCollider& rhs) = delete;

        
        BoxPhysicsCollider(BoxPhysicsCollider&& rhs) noexcept : 
            shapeId { std::exchange(rhs.shapeId, b3_nullShapeId) },
            bodyId  { std::exchange(rhs.bodyId, b3_nullBodyId) },
            node    { std::exchange(rhs.node, InvalidHandle) }
        {}

        BoxPhysicsCollider& operator = (BoxPhysicsCollider&& rhs) noexcept
        {
            if (!B3_IS_NULL(shapeId))
                b3DestroyShape(shapeId, false);
            if (!B3_IS_NULL(bodyId))
                b3DestroyBody(bodyId);
            if (node != InvalidHandle)
                ReleaseNode(node);

            shapeId = std::exchange(rhs.shapeId, b3_nullShapeId);
            bodyId  = std::exchange(rhs.bodyId, b3_nullBodyId);
            node    = std::exchange(rhs.node, InvalidHandle);

            return *this;
        }

        b3ShapeId   shapeId = b3_nullShapeId;
        b3BodyId    bodyId  = b3_nullBodyId;
        NodeHandle  node    = InvalidHandle;
    };


    constexpr ComponentID BoxColliderID = GetTypeGUID(BoxCollider);
    using BoxColliderHandle     = Handle_t<32, BoxColliderID>;
    using BoxColliderComponent  = BasicComponent_t<BoxPhysicsCollider, BoxColliderHandle, BoxColliderID>;
    using BoxColliderView       = BoxColliderComponent::View;

    struct Box3DTest final : ExampleState
    {
        Box3DTest() : 
            depthBuffer     { GetRenderSystem(), GetRenderWindow().GetWH() },
            renderer        { GetRenderSystem(), GetAllocatorMT() },
            scene           { GetAllocatorMT() },
            cameraObj       { &AllocateGameObject() },
            floorObj        { &AllocateGameObject() },
            gbuffer         { GetRenderWindow().GetWH(), GetRenderSystem() },
            colliders       { &CreateComponent<BoxColliderComponent>(GetAllocatorMT()) }
        {

            box     = LoadObj(R"(assets\box1x1x1.obj)");
            floor   = LoadObj(R"(assets\floor.obj)");

            std::println("Creating scene!");

            NodeHandle cameraNode   = GetZeroedNode();
            auto& camera            = cameraObj->AddView<OrbitCameraBehavior>();
            auto fov = pi / 4;
            camera.SetCameraAspectRatio(GetRenderWindow().GetAspectRatio());
            camera.SetCameraFOV(fov);
            camera.SetCameraFar(200);
            camera.SetCameraAspectRatio(GetRenderWindow().GetAspectRatio());
            camera.TranslateWorld({ 00.0, 5.0, 45.0 });
            camera.MarkCameraDirty();

            orbitCamera = &camera;
            activeCamera = camera;

            auto& floorNodeView = floorObj->AddView<SceneNodeView>();
            floorNodeView.TranslateWorld({ 0.0, -10.0, 0.0 });
            auto& floorBrush = floorObj->AddView<BrushView>(floor);
            auto& brush = floorBrush.SetMaterial(DefaultMaterial());
            scene.AddGameObject(*floorObj);
            SetBoundingSphereFromMesh(*floorObj);

#if 1
            //Create World
            b3WorldDef worldDef = b3DefaultWorldDef();
            worldDef.gravity = { 0, -9.8f, 0 };
            worldID = b3CreateWorld(&worldDef);

            //Create Ground
            b3BodyDef groundBodyDef = b3DefaultBodyDef();
            b3BodyId  groundId      = b3_nullBodyId;
            groundBodyDef.position  = { 0.0f, -10.0f, 0.0f };
            groundId = b3CreateBody(worldID, &groundBodyDef);

            b3BoxHull groundBoxHull     = b3MakeBoxHull(150.0f, 10.0f, 150.0f);
            b3ShapeDef groundShapeDef   = b3DefaultShapeDef();
            
            b3CreateHullShape(groundId,
                &groundShapeDef,
                &groundBoxHull.base);

            CreatePyramidScene();

            
#endif
        }


        virtual ~Box3DTest() final override
        {
            scene.ClearScene();

            ReleaseGameObject(*cameraObj);
            ReleaseGameObject(*floorObj);
        }

        virtual void DrawUI() override
        {
            if (ImGui::Begin("Camera stats"))
            {
                float3 pos = GetPositionW(orbitCamera->GetCameraNode());
                if (ImGui::InputFloat3("CameraPOS", pos.vector));

                float3 v = orbitCamera->velocity;
                if (ImGui::InputFloat3("Velocity", v.vector));

                float3 forward = orbitCamera->GetForwardVector();
                if (ImGui::InputFloat3("Forward", forward.vector));
            }
            ImGui::End();
        }



        virtual UpdateTask* Update(struct EngineCore& core, struct UpdateDispatcher& dispatcher, double dt) final override
        {
            struct PhysicsUpdate
            {};
            auto& task = dispatcher.Add<PhysicsUpdate>(
                [](auto& builder, auto& data)
                {
                    
                }, 
                [this, dt](auto& data, auto& iAllocator)
                {
                    b3World_Step(worldID, dt, 4);

                    for (auto& collider : *colliders)
                    {
                        b3Pos   position = b3Body_GetPosition(collider.componentData.bodyId);
                        b3Quat  rotation = b3Body_GetRotation(collider.componentData.bodyId);

                        auto node = collider.componentData.node;

                        SetPositionL(node,      { position.x, position.y, position.z });
                        SetOrientationL(node,   { rotation.v.x, rotation.v.y, rotation.v.z, rotation.s });
                    }
                });

            return &task;
        }

        virtual UpdateTask* Draw(UpdateTask* update, EngineCore& core, class UpdateDispatcher& dispatcher, double dt, class FrameGraph& frameGraph) final override
        {
            UpdateTask& updateTransforms = QueueTransformUpdateTask(dispatcher);
            UpdateTask& updateCameras = CameraComponent::GetComponent().QueueCameraUpdate(dispatcher);
            UpdateTask& updateOrbitCamera = QueueOrbitCameraUpdateTask(dispatcher, *orbitCamera, GetMouseState(), dt);

            if (update)
                updateTransforms.AddInput(*update);
            updateTransforms.AddInput(updateOrbitCamera);
            updateCameras.AddInput(updateTransforms);

            DrawSceneDescription drawDesc{
                .camera                 = activeCamera,
                .scene                  = scene,
                .gbuffer                = gbuffer,
                .transformDependency    = updateTransforms,
                .cameraDependency       = updateCameras,
            };

            WorldRender_Targets	targets{
                .RenderTarget   = GetRenderWindow().GetBackBuffer(),
                .DepthTarget    = depthBuffer,
            };

            ClearGBuffer(frameGraph, gbuffer);
            ClearDepthBuffer(frameGraph, depthBuffer.Get(), 1.0f);
            renderer.DrawScene(dispatcher, frameGraph, drawDesc, targets, GetAllocatorMT(), GetTempAllocatorMT());

            auto constants = GetCameraConstants(activeCamera);

            float4x4 pv = constants.PV;
            LineSegments lines_DC{ GetTempAllocator() };
            for (auto& line : lines)
            {
                auto t = line;
                auto a = pv * float4(t.A, 1.0f);
                a /= a.w;
                t.A = a;

                auto b = pv * float4(t.B, 1.0f);
                b /= b.w;
                t.B = b;
                lines_DC.push_back(t);
            }

            DrawShapes(
                DRAW_3D_PSO,
                frameGraph, 
                GetRenderWindow().GetBackBuffer(), 
                GetTempAllocatorMT(), 
                LineShape{ lines_DC });

            return nullptr;
        }


        virtual bool EventHandler(struct Event& evt) final override
        {
            if (evt.InputSource == FlexKit::Event::Keyboard)
            {
                bool pressed = evt.Action == Event::Pressed ? true : false;

                switch (evt.mData1.mINT[0])
                {
                case KC_M:
                    if (pressed)
                        ToggleMouseCapture(&GetRenderWindow());
                    return true;
                case KC_C:
                    if (pressed)
                    {
                        lines.clear();
                        auto f      = GetFrustum(activeCamera);
                        auto node   = GetCameraNode(activeCamera);
                        auto xyz    = GetPositionW(node);
                        auto q      = GetOrientation(node);
                        auto points = CameraComponent::GetComponent().Cameras[activeCamera].GetFrustumPoints(xyz, q);

                        lines.push_back(
                            LineSegment{
                            .A = f.Planes[EPlane::EPlane_LEFT].o,
                            .AColour = BLUE,
                            .B = f.Planes[EPlane::EPlane_LEFT].o + f.Planes[EPlane::EPlane_LEFT].n * 3,
                            .BColour = BLUE
                            });

                        lines.push_back(
                            LineSegment{
                            .A = f.Planes[EPlane::EPlane_RIGHT].o,
                            .AColour = BLUE,
                            .B = f.Planes[EPlane::EPlane_RIGHT].o + f.Planes[EPlane_RIGHT].n * 3,
                            .BColour = BLUE
                            });

                        lines.push_back(
                            LineSegment{
                            .A = f.Planes[EPlane::EPlane_TOP].o,
                            .AColour = BLUE,
                            .B = f.Planes[EPlane::EPlane_TOP].o + f.Planes[EPlane_TOP].n * 3,
                            .BColour = BLUE
                            });

                        lines.push_back(
                            LineSegment{
                            .A = f.Planes[EPlane::EPlane_BOTTOM].o,
                            .AColour = BLUE,
                            .B = f.Planes[EPlane::EPlane_BOTTOM].o + f.Planes[EPlane_BOTTOM].n * 3,
                            .BColour = BLUE
                            });

                        lines.push_back(
                            LineSegment{
                            .A = points.NBL,
                            .AColour = GREEN,
                            .B = points.FBL,
                            .BColour = GREEN
                            });

                        lines.push_back(
                            LineSegment{
                            .A = points.NBR,
                            .AColour = GREEN,
                            .B = points.FBR,
                            .BColour = GREEN
                            });

                        lines.push_back(
                            LineSegment{
                            .A = points.NTL,
                            .AColour = RED,
                            .B = points.FTL,
                            .BColour = RED
                            });

                        lines.push_back(
                            LineSegment{
                            .A = points.NTR,
                            .AColour = RED,
                            .B = points.FTR,
                            .BColour = RED
                            });

                        lines.push_back(
                            LineSegment{
                            .A = points.NTL,
                            .AColour = RED,
                            .B = points.NTR,
                            .BColour = RED
                            });

                        lines.push_back(
                            LineSegment{
                            .A = points.NTL,
                            .AColour = RED,
                            .B = points.NBL,
                            .BColour = RED
                            });

                        lines.push_back(
                            LineSegment{
                            .A = points.NTR,
                            .AColour = RED,
                            .B = points.NBR,
                            .BColour = RED
                            });
                        return true;
                    }
                case KC_SPACE:
                    if (pressed)
                    {
                        CreateBox(orbitCamera->GetPositionW(), 100);
                    }
                    break;
                }
            }

            return orbitCamera->HandleEvent(evt);;
        }


        void CreatePyramidScene()
        {
            const uint height = 20;
            for (int z = 0; z < 10; z += 1)
                for (int y = 0; y < height; y += 1)
                    for (int x = 0; x < (height - y); x++)
                        CreateBox({ height / -2 + x * 2 + y, 2.0f * y, z * 5 });
        }

        void CreateBox(double3 pos, float initialV = 0)
        {
            auto boxObj         = &AllocateGameObject();
            auto& boxNodeView   = boxObj->AddView<SceneNodeView>();
            boxNodeView.TranslateWorld({ 0.0, 10.0, 0.0 });
            auto& boxBrush      = boxObj->AddView<BrushView>(box);
            auto& materialView  = boxObj->AddView<MaterialView>(DefaultMaterial());
            materialView.SetProperty(GetCRCGUID(PBR_ALBEDO), float4{ 1.0f, 0.0f, 0.0, 0.3f });
            boxBrush.SetMaterial(materialView);
            
            scene.AddGameObject(*boxObj);
            SetBoundingSphereFromMesh(*boxObj);

            const float3 forwardV = initialV * orbitCamera->GetForwardVector();

            //Create dynamic box
            b3BodyDef dynamicBoxBodyDef = b3DefaultBodyDef();
            dynamicBoxBodyDef.type              = b3_dynamicBody;
            dynamicBoxBodyDef.position          = { pos.x, pos.y, pos.z };
            dynamicBoxBodyDef.linearVelocity    = { forwardV.x, forwardV.y, forwardV.z };
            b3BodyId dynamicBoxBodyId           = b3CreateBody(worldID, &dynamicBoxBodyDef);

            b3BoxHull dynamicBoxHull        = b3MakeCubeHull(1.0f);
            b3ShapeDef dynamicBoxShapeDef   = b3DefaultShapeDef();
            dynamicBoxShapeDef.density                  = 1.0f;
            dynamicBoxShapeDef.baseMaterial.friction    = 0.3f;

            auto boxColliderID = b3CreateHullShape(
                dynamicBoxBodyId,
                &dynamicBoxShapeDef,
                &dynamicBoxHull.base);

            boxObj->AddView<BoxColliderView>(
                BoxPhysicsCollider{
                boxColliderID,
                dynamicBoxBodyId, 
                boxNodeView
            });
        }

        BoxColliderComponent* colliders = nullptr;

        b3WorldId       worldID = b3_nullWorldId;

        TriMeshHandle   box;
        TriMeshHandle   floor;

        Scene                   scene;
        CameraHandle            activeCamera;
        OrbitCameraBehavior*    orbitCamera;

        GameObject*     cameraObj   = nullptr;
        GameObject*     floorObj    = nullptr;

        DepthBuffer     depthBuffer;
        WorldRender     renderer;
        GBuffer         gbuffer;

        LineSegments lines{ GetAllocator() };
    };
}

int main(const int argc, const char* arv[])
{
    RunExample<Box3DTest>(
        ExampleDescription{
                .WH         = { 1280, 720 }, 
                .windowName = "Box3D Test", 
                .debugMode  = false, 
                .fullscreen = false, 
                .vsync      = true
            });

    return 0;
}
