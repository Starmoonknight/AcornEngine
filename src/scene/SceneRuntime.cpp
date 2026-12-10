#include "SceneRuntime.h"

// Project headers
#include "ecs/CameraComponents.h"
#include "ecs/Components.h"
#include "ecs/PlayerCharacter.h"
#include "graphics/Renderer.h"
#include "graphics/ShaderProgram.h"
#include "input/InputContext.h"

// Standard library 
#include <algorithm>
#include <cmath>



namespace
{
    ECS::Transform BodyWorld(const ECS::Transform& player, const ECS::Transform& local)
    {
        // Known limit: nonuniform player scale plus a rotated local body can
        // introduce shear. This TRS result cannot represent that shear.
        return ECS::Transform::FromOrientation(
            player.GetPosition() + player.GetOrientation()
                * (player.GetScale() * local.GetPosition()),
            player.GetOrientation() * local.GetOrientation(),
            player.GetScale() * local.GetScale());
    }
}






namespace Scenes
{
    
     SceneRuntime::SceneRuntime(const AcornData::SceneDefinition& authored,
        Assets::AssetService& assets, Assets::NativeGpuResidency& gpu,
        Assets::NativeTextureResidency& images)
        : authored_(authored), assets_(assets), gpu_(gpu), images_(images) {}

    
    std::unique_ptr<SceneRuntime> SceneRuntime::Create(
            const AcornData::SceneDefinition& authored, Assets::AssetService& assets,
            Assets::NativeGpuResidency& gpu, Assets::NativeTextureResidency& images,
            std::string& error)
    {
        auto scene = std::unique_ptr<SceneRuntime>(new SceneRuntime(authored, assets, gpu, images));
        if (!scene->Build(error)) return nullptr;
        return scene;
    }

    
    bool SceneRuntime::Build(std::string& error)
    {
        error.clear();
        
        if (!AcornData::PreparePlacementIds(authored_, error)) return false;
        if (static_cast<int>(authored_.viewLayout) < 0
            || static_cast<int>(authored_.viewLayout) > 2)
        { error = "Invalid scene view layout."; return false; }
         
        world_.component<PlayerBody>().add(flecs::Exclusive);
        ECS::RegisterPlayerSystem(world_);
        ECS::RegisterSpringArmSystem(world_);
         
        for (const auto& placement : authored_.models)
        {
            const auto* asset = assets_.LoadModel(placement.model.asset, error);
            if (!asset || !placement.model.ValidateAgainst(*asset, error)) return false;
            auto entity = world_.entity();
            entity.set<ECS::Transform>(placement.pose);
            entity.set<AcornData::NativeModelInstance>(placement.model);
            entity.set<ECS::Name>({placement.name});
            modelEntities_.emplace(placement.placementId, entity.id());
        }
         
        for (const auto& placement : authored_.players)
        {
            auto player = ECS::PlayerCharacter::Create(world_, placement.pose, placement.settings);
            if (!player) { error = "Invalid player placement."; return false; }
            auto armEntity = player->ArmEntity();
            ECS::SpringArmEntity arm(armEntity);
            if (!arm.SetArmLength(placement.arm.length)
                || !arm.SetTargetOffsetWorld(placement.arm.targetOffsetWorld)
                || !arm.SetSocketOffsetLocal(placement.arm.socketOffsetLocal)
                || !arm.SetSettings(placement.arm.settings)
                || !arm.SetLag(placement.arm.lag))
            { error = "Invalid player spring arm."; return false; }
            
            armEntity.set<ECS::Transform>(placement.armMount);
            auto camera = player->CameraEntity();
            if (static_cast<int>(placement.projection.projectionType) < 0
                || static_cast<int>(placement.projection.projectionType) > 1
                || !std::isfinite(placement.projection.nearPlane)
                || !std::isfinite(placement.projection.farPlane)
                || placement.projection.nearPlane <= 0
                || placement.projection.farPlane <= placement.projection.nearPlane
                || !std::isfinite(placement.projection.verticalFovDegrees)
                || placement.projection.verticalFovDegrees <= 0
                || placement.projection.verticalFovDegrees >= 180
                || !std::isfinite(placement.projection.orthographicHeight)
                || placement.projection.orthographicHeight <= 0)
            { error = "Invalid player camera projection."; return false; }
            
            auto data = camera.try_get<Rendering::CameraData>();
            if (!data) { error = "Player camera is missing CameraData."; return false; }
            Rendering::CameraData configured = *data;
            configured.projectionSettings = placement.projection;
            camera.set<Rendering::CameraData>(configured);
            
            flecs::entity_t bodyId = 0;
            if (placement.bodyModel)
            {
                const auto* asset = assets_.LoadModel(placement.bodyModel->asset, error);
                if (!asset || !placement.bodyModel->ValidateAgainst(*asset, error)) return false;
                
                auto body = world_.entity().child_of(player->Entity());
                body.set<ECS::Transform>(BodyWorld(placement.pose, placement.bodyLocal));
                auto bodyInstance = *placement.bodyModel;
                bodyInstance.visible = placement.enabled && bodyInstance.visible;
                body.set<AcornData::NativeModelInstance>(bodyInstance);
                body.set<BodyLocal>({placement.bodyLocal});
                player->Entity().add<PlayerBody>(body);
                bodyId = body.id();
            }
            
            views_.push_back({player->Entity().id(), camera.id(), bodyId,
                placement.enabled, placement.backgroundColor, placement.placementId});
            if (!placement.enabled && !player->SetActive(false))
            {
                error = "Could not deactivate player."; return false;
            }
            player->Entity().set<ECS::Name>({placement.name});
        }
        
        ECS::PlaceSpringArmsInitially(world_);
        FollowBodies();
        return true;
    }


    bool SceneRuntime::SetViewBackground(std::size_t index, glm::vec3 color)
    {
         if (index >= views_.size() || !std::isfinite(color.r)
            || !std::isfinite(color.g) || !std::isfinite(color.b))
         {
             return false;
         }
         views_[index].background = color;
         return true;
    }

    bool SceneRuntime::ToggleViewProjection(std::size_t index)
    {
         if (index >= views_.size()) return false;
         auto camera = world_.entity(views_[index].camera);
         const auto* current = camera.try_get<Rendering::CameraData>();
         if (!camera.is_alive() || !current) return false;
         auto changed = *current;
         
         changed.projectionSettings.projectionType =
             changed.projectionSettings.projectionType == Rendering::ProjectionType::PERSPECTIVE
             ? Rendering::ProjectionType::ORTHOGRAPHIC
             : Rendering::ProjectionType::PERSPECTIVE;
         
         camera.set<Rendering::CameraData>(changed);
         return true;
    }

    bool SceneRuntime::CaptureDefinition(AcornData::SceneDefinition& output,
                                         std::string& error) const
    {
        error.clear();
         
         auto captured = authored_;
         if (modelEntities_.size() != captured.models.size()
             || views_.size() != captured.players.size())
         { error = "Scene placement records do not match the loaded entities."; return false; }
         
         for (auto& placement : captured.models)
         {
             auto found = modelEntities_.find(placement.placementId);
             if (found == modelEntities_.end())
             { error = "A model placement ID is missing from the runtime."; return false; }
             auto entity = world_.entity(found->second);
             const auto* pose = entity.try_get<ECS::Transform>();
             const auto* instance = entity.try_get<AcornData::NativeModelInstance>();
             if (!entity.is_alive() || !pose || !instance)
             { error = "A placed model is missing its pose or model instance."; return false; }
             placement.pose = *pose;
             placement.model = *instance;
             if (const auto* name = entity.try_get<ECS::Name>())
                 placement.name = name->value;
         }
         
        for (std::size_t i = 0; i < captured.players.size(); ++i)
        {
            const auto found = std::find_if(views_.begin(), views_.end(), [&](const View& value)
            { return value.placementId == captured.players[i].placementId; });
            if (found == views_.end())
            { error = "A player placement ID is missing from the runtime."; return false; }
            
            const auto& view = *found;
            auto player = world_.entity(view.player);
            auto camera = world_.entity(view.camera);
            const auto* pose = player.try_get<ECS::Transform>();
            const auto* settings = player.try_get<ECS::Player>();
            const auto* cameraData = camera.try_get<Rendering::CameraData>();
            auto armEntity = player.target<ECS::PlayerArm>();
            const auto* arm = armEntity.try_get<ECS::SpringArm>();
            const auto* armMount = armEntity.try_get<ECS::Transform>();
            if (!player.is_alive() || !camera.is_alive() || !pose || !settings
                || !cameraData || !arm || !armMount)
            { error = "A player is missing its authored composition."; return false; }
            
            auto& destination = captured.players[i];
            destination.pose = *pose;
            destination.settings = *settings;
            destination.arm = *arm;
            destination.armMount = *armMount;
            destination.projection = cameraData->projectionSettings;
            destination.enabled = view.enabled;
            destination.backgroundColor = view.background;
            
            if (const auto* name = player.try_get<ECS::Name>())
                destination.name = name->value;
            if (view.body != 0)
            {
                auto body = world_.entity(view.body);
                const auto* instance = body.try_get<AcornData::NativeModelInstance>();
                const auto* local = body.try_get<BodyLocal>();
                if (!body.is_alive() || !instance || !local)
                { error = "A player body is missing its authored composition."; return false; }
                destination.bodyModel = *instance;
                destination.bodyModel->visible = authored_.players[i].bodyModel->visible;
                destination.bodyLocal = local->pose;
            }
        }
         
        output = std::move(captured);
        return true;
    }

    
    bool SceneRuntime::SavePlacement(const std::filesystem::path& path,
        std::string& error) const
    {
        AcornData::SceneDefinition captured;
        if (!CaptureDefinition(captured, error)) return false;
        std::error_code ec;
        const auto parent = path.parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent, ec);
        if (ec) { error = "Cannot create scene directory: " + ec.message(); return false; }
         
        return SceneDefinitionIO::Write(path, captured, error);
    }

    
    void SceneRuntime::FollowBodies()
    {
        world_.each([&](flecs::entity player, const ECS::Player&,
            const ECS::Transform& playerPose)
        {
            auto model = player.target<PlayerBody>();
            if (!model.is_alive()) return;
            const auto* local = model.try_get<BodyLocal>();
            if (local) model.set<ECS::Transform>(BodyWorld(playerPose, local->pose));
        });
    }

    SceneRuntime::ViewRect SceneRuntime::LayoutRect(int ordinal, int count, int width, int height) const
    {
        ViewRect viewRect{0, 0, width, height};
        switch (authored_.viewLayout)
        {
            case AcornData::SceneViewLayout::VerticalSplit:
                viewRect.x = width * ordinal / count;
                viewRect.width = width * (ordinal + 1) / count - viewRect.x;
                break;
            case AcornData::SceneViewLayout::HorizontalSplit:
                viewRect.y = height * ordinal / count;
                viewRect.height = height * (ordinal + 1) / count - viewRect.y;
                break;
            case AcornData::SceneViewLayout::Grid:
            {
                 const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(count))));
                 const int rows = (count + columns - 1) / columns;
                 const int column = ordinal % columns, row = ordinal / columns;
                 viewRect.x = width * column / columns;
                 viewRect.y = height * row / rows;
                 viewRect.width = width * (column + 1) / columns - viewRect.x;
                 viewRect.height = height * (row + 1) / rows - viewRect.y;
                 break;
            }
        }
        return viewRect;
    }


    bool SceneRuntime::SetPlayerEnabled(std::size_t index, bool enabled)
    {
        if (index >= views_.size()) return false;
        auto entity = world_.entity(views_[index].player);
        if (!entity.is_alive() || !ECS::PlayerCharacter(entity).SetActive(enabled)) return false;
        
        views_[index].enabled = enabled;
        if (views_[index].body != 0)
        {
            auto body = world_.entity(views_[index].body);
            if (body.is_alive())
            {
                auto* instance = body.try_get<AcornData::NativeModelInstance>();
                if (instance)
                {
                    auto changed = *instance;
                    changed.visible = enabled && authored_.players[index].bodyModel->visible;
                    body.set<AcornData::NativeModelInstance>(changed);
                }
            }
        }
         
        return true;
    }

    
    bool SceneRuntime::Advance(float seconds, std::span<const Input::PlayerInput> inputs,
        std::string& error)
    {
        error.clear();
         
         if (!std::isfinite(seconds) || seconds < 0 || inputs.size() != views_.size())
         { error = "Invalid scene frame time or input count."; return false; }
         for (std::size_t i = 0; i < views_.size(); ++i)
         {
             auto entity = world_.entity(views_[i].player);
             if (!entity.is_alive() || !ECS::PlayerCharacter(entity).SubmitInput(inputs[i]))
             { error = "Player input target is missing."; return false; }
         }
         if (seconds == 0.0f) { goalReached_ = false; return true; }
         
         world_.progress(seconds); // OnUpdate movement, then PostUpdate spring arms.
         FollowBodies();           // Body pose follows the completed player pose.
         
         goalReached_ = false;
         if (authored_.goalPosition)
         {
             bool inside = false;
             const float radiusSquared = authored_.goalRadius * authored_.goalRadius;
             for (const auto& view : views_)
             {
                 if (!view.enabled) continue;
                 auto player = world_.entity(view.player);
                 const auto* pose = player.try_get<ECS::Transform>();
                 if (!pose) continue;
                 const glm::vec3 offset = pose->GetPosition() - *authored_.goalPosition;
                 inside |= glm::dot(offset, offset) <= radiusSquared;
             }
             if (!inside) goalArmed_ = true;
             else if (goalArmed_)
             {
                 goalReached_ = true;
                 goalArmed_ = false;
             }
         }
        return true;
    }


    bool SceneRuntime::Draw(const ShaderProgram& shader, int width, int height,
                            std::string& error)
    {
        error.clear();
         
        if (width <= 0 || height <= 0) { error = "Invalid framebuffer size."; return false; }
        int enabled = 0;
        for (const auto& view : views_) if (view.enabled) ++enabled;
        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, width, height);
        glClearColor(authored_.backgroundColor.r, authored_.backgroundColor.g,
            authored_.backgroundColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (enabled == 0) return true;
        glEnable(GL_SCISSOR_TEST);
        int index = 0;
        bool success = true;
         
        for (const auto& view : views_)
        {
            if (!view.enabled) continue;
            const ViewRect rect = LayoutRect(index, enabled, width, height);
            const int x = rect.x, y = rect.y;  
            const int viewWidth = rect.width, viewHeight = rect.height;
            ++index;
            
            auto camera = world_.entity(view.camera);
            const auto* pose = camera.try_get<ECS::Transform>();
            const auto* data = camera.try_get<Rendering::CameraData>();
            if (!pose || !data) { error = "Scene camera is missing pose or settings."; success = false; break; }
            
            Rendering::CameraData frameCamera = *data;
            if (viewWidth <= 0 || viewHeight <= 0
                || !frameCamera.SetViewport(x, y, viewWidth, viewHeight))
            { error = "Invalid scene viewport."; success = false; break; }
            
            glViewport(x, y, viewWidth, viewHeight);
            glScissor(x, y, viewWidth, viewHeight);
            glClearColor(view.background.r, view.background.g, view.background.b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            const auto matrices = Rendering::BuildCameraMatrices(frameCamera,
                pose->GetPosition(), pose->GetOrientation());
            
            world_.each([&](flecs::entity entity, const ECS::Transform& modelPose,
                const AcornData::NativeModelInstance& instance)
            {
                if (!success || entity.id() == view.body) return;
                if (!Rendering::DrawNativeModel(assets_, gpu_, images_, shader, matrices,
                    instance, modelPose.ToLocalMatrix(), error)) success = false;
            });
            if (!success) break;
        }
         
        glDisable(GL_SCISSOR_TEST);
        return success;
    }

    std::optional<Rendering::ViewInfo> SceneRuntime::GetViewInfo(std::size_t index, int width, int height) const
    {
         if (index >= views_.size() || !views_[index].enabled || width <= 0 || height <= 0)
             return std::nullopt;
         
         // Layout positions count only enabled views, in view order, exactly as Draw() does.
         int enabled = 0, ordinal = 0;
         for (std::size_t i = 0; i < views_.size(); ++i)
         {
             if (!views_[i].enabled) continue;
             if (i < index) ++ordinal; 
             ++enabled;
         }
         const ViewRect rect = LayoutRect(ordinal, enabled, width, height);
         
         flecs::entity camera = world_.entity(views_[index].camera);
         const ECS::Transform* pose = camera.try_get<ECS::Transform>();
         const Rendering::CameraData* data = camera.try_get<Rendering::CameraData>();
         if (!pose || !data) return std::nullopt;
         
         Rendering::CameraData frameCamera = *data;   // copy: the viewport is per-frame state
         if (rect.width <= 0 || rect.height <= 0
             || !frameCamera.SetViewport(rect.x, rect.y, rect.width, rect.height))
         { return std::nullopt; }
         
         const auto matrices = Rendering::BuildCameraMatrices(
             frameCamera, pose->GetPosition(), pose->GetOrientation());
         
         Rendering::ViewInfo info;
         info.view          = matrices.view;
         info.projection    = matrices.projection;
         info.x             = rect.x; 
         info.y             = rect.y; 
         info.width         = rect.width; 
         info.height        = rect.height;
         info.orthographic  = frameCamera.projectionSettings.projectionType == Rendering::ProjectionType::ORTHOGRAPHIC;
         
         return info;
    }
    
    
}
