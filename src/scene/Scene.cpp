#include "Scene.h"


// Project headers
#include "graphics/Renderer.h"

// Standard library
#include <algorithm>
#include <cmath>
#include <iostream>


namespace 
{
    
    constexpr float nearPlane = 0.1f;
    constexpr float farPlane = 100.0f;
    constexpr float FOV = 70.0f;
    
    constexpr glm::vec3 lightColor(1.0f, 1.0f, 1.0f);
    
    
    
    // Divides the framebuffer into adjacent strips for enabled cameras.
    // Distributes remainder pixels so the strips cover the full dimension.
    // Called only with positive framebuffer dimensions and enabledCount > 0.
    void ConfigureStripViewports(
        Scene& scene,
        const FramebufferSize& framebuffer,
        int enabledCount,
        bool sideBySide)
    {
            
        const int availablePixels = sideBySide
            ? framebuffer.width
            : framebuffer.height;
    
        const int baseSize = availablePixels / enabledCount;
        const int extraPixels = availablePixels % enabledCount;
    
        int enabledIndex = 0;
        int offset = 0;
    
        for (SceneCamera& sceneCamera : scene.cameras)
        {
            if (!sceneCamera.enabled)
                continue;

            const int size =
                baseSize + (enabledIndex < extraPixels ? 1 : 0);

            if (sideBySide)
            {
                sceneCamera.camera.SetViewport(
                    offset, 0,
                    size, framebuffer.height);
            }
            else
            {
                sceneCamera.camera.SetViewport(
                    0, offset,
                    framebuffer.width, size);
            }

            offset += size;
            ++enabledIndex;
        }    
    }

    
    // Arranges enabled cameras in a roughly square grid.
    // Centers an incomplete final row. Integer-width cells can leave
    // unused edge pixels, which DrawScene clears to the frame background.
    // Called only with positive framebuffer dimensions and enabledCount > 0.
    void ConfigureGridViewports(
    Scene& scene,
    const FramebufferSize& framebuffer,
    int enabledCount)
    {
        // Prioritizes a roughly square number of cells in columns and rows 
        
        const int columns = static_cast<int>(
            std::ceil(std::sqrt(static_cast<double>(enabledCount))));

        // The integer formula for rows rounds division upward. Ordinary integer 
        // division 3 / 2 would produce 1, but two rows are needed in that scenario.
        const int rows = (enabledCount + columns - 1) / columns;

        const int tileWidth = framebuffer.width / columns;

        int enabledIndex = 0;

        for (SceneCamera& sceneCamera : scene.cameras)
        {
            if (!sceneCamera.enabled)
                continue;

            const int row = enabledIndex / columns;
            const int column = enabledIndex % columns;

            const int camerasInRow = std::min(
                columns,
                enabledCount - row * columns);
            
            const int rowWidth = camerasInRow * tileWidth;
            const int rowStartX = (framebuffer.width - rowWidth) / 2;

            const int x = rowStartX + column * tileWidth;

            // Number rows from the top, then convert to OpenGL's
            // bottom-left framebuffer coordinates.
            const int top =
                framebuffer.height - row * framebuffer.height / rows;

            const int bottom =
                framebuffer.height - (row + 1) * framebuffer.height / rows;

            sceneCamera.camera.SetViewport(
                x,
                bottom,
                tileWidth,
                top - bottom);

            ++enabledIndex;
        }
    }
    
    
}


AcornData::MaterialEntityId Scene::CreatePrivateMaterial(const AcornData::Material& material)
{
    const AcornData::MaterialEntityId id =
        Assets::StoreMaterial(world, material);

    privateMaterials.push_back(id);
    return id;
}


flecs::entity Scene::AddObject(
        const AcornData::SceneObjectDescription& description,
        AcornData::TextureEntityId texture)
{
    // The application cache owns this geometry.
    const auto* geometry = modelCache.GetOrLoad(description.source);
    
    if (geometry == nullptr)
        return {};
    
    // Multiple placements of the same cached geometry reuse one
    // default model definition.
    const auto asset = flatModels.GetOrCreate(
        world,
        *geometry,
        description.source.filePath,
        fallbackMaterial);
    
    // Preserve a requested texture even when path resolution failed.
    auto appearance = description.appearance;
    appearance.textureExpected =
        appearance.textureExpected ||
        !description.textureFilePath.empty();
    
    const auto material = CreatePrivateMaterial(
        Assets::MakeMaterial(appearance, texture));
    

    // The root groups this scene's runtime entities for cleanup.
    // Shared model/material/texture assets are not children of this root.
    if (ownedSceneRoot == 0)
    {
        ownedSceneRoot = world.entity().id();
        renderSceneRoot = ownedSceneRoot;
    }
    
    
    ECS::Mesh mesh;
    mesh.model.asset = asset;
    mesh.model.wholeMaterialOverride = material;
    mesh.model.renderSettings = appearance;
    mesh.model.transform = description.visualTransform;
    
    
    auto entity = world.entity();
    
    // ChildOf supplies lifetime ownership, not automatic transform math.
    (void)entity.child_of(ownedSceneRoot);
    
    (void)entity.set<ECS::SceneMember>(
        ECS::SceneMember{ownedSceneRoot});
    
    (void)entity.set<AcornData::EulerTransform>(
        description.transform);

    (void)entity.set<ECS::Mesh>(mesh);
    
    // Older files and unnamed placements use their model path as a label.
    (void)entity.set<ECS::Name>(
        ECS::Name{
            description.name.empty()
                ? description.source.filePath
                : description.name
        });
    
    (void)entity.set<Assets::ModelSource>(
        description.source);
    
    
    // TEMP check for ECS components being created 
    std::cout
        << "[ECS] Created placed entity "
        << entity.id()
        << " from "
        << description.source.filePath
        << '\n';
    
    return entity;
}

void Scene::SetMultiplayerEnabled(bool enabled)
{
    if (!playersReady || ownedSceneRoot == 0)
        return;

    world.each(
        [&](const ECS::SceneMember& membership,
            ECS::Player& player,
            ECS::Mesh& mesh)
        {
            if (membership.sceneRoot != ownedSceneRoot)
                return;

            player.active = player.inputIndex == 0 || enabled;
            mesh.model.renderSettings.visible = player.active;

            if (player.cameraIndex < cameras.size())
            {
                cameras[player.cameraIndex].enabled = player.active;
            }
        });
}

void Scene::SyncPlayerCameras()
{
    if (!playersReady || ownedSceneRoot == 0)
        return;

    world.each(
        [&](const ECS::SceneMember& membership,
            const ECS::Player& player,
            const AcornData::EulerTransform& transform)
        {
            if (membership.sceneRoot != ownedSceneRoot ||
                player.cameraIndex >= cameras.size())
            {
                return;
            }

            auto& camera = cameras[player.cameraIndex].camera;

            const glm::quat& orientation = player.orientation;

            camera.SetOrientation(orientation);

            // Preserve the existing eye-offset behavior:
            // rotate it with the player, without applying model scale.
            camera.SetPosition(
                transform.position + orientation * player.eyeOffset);
        });
}


void Scene::Clear()
{
    // Discard camera bindings before deleting their player entities..
    cameras.clear();
    
                // Note, later look into making some kind of player state struct for scenes 
    playersReady = false;
    goalArmed = false;
    
    
    // --- ECS cleanup ---
    
    // Delete this scene's runtime entities, including player entities,
    // before deleting the private materials they reference.
    // Deleting the root also deletes its ChildOf descendants.
    if (ownedSceneRoot != 0)
    {
        auto root = world.entity(ownedSceneRoot);

        if (root.is_alive())
            root.destruct();
    }

    ownedSceneRoot = 0;
    renderSceneRoot = 0;

    // --- Material cleanup ---
    
    // No scene instances remain that use these private materials.
    // Shared model assets, shared materials, textures, and GPU geometry
    // are not owned by this list and remain alive.
    for (const AcornData::MaterialEntityId id : privateMaterials)
    {
        if (id.value == 0)
            continue;

        auto entity = world.entity(id.value);

        if (entity.is_alive())
            entity.destruct();
    }

    privateMaterials.clear();
    
    // --- Finish clearing scene ---
    
    // Forget the previous level's metadata and starting state.
    settings = AcornData::SceneSettings{};
    name.clear();
    sceneID = -1;
    playerStarts = {};
    goalPosition = glm::vec3(0.0f);
}



void Scene::ConfigureSceneViewports(const FramebufferSize& framebuffer)
{
    
    int enabledCount = 0;
    
    for (SceneCamera& sceneCamera : cameras)
    {
        // Clear any rectangle left from the previous layout.
        sceneCamera.camera.SetViewport(0, 0, 0, 0);

        // Only enabled cameras should receive space.
        if (sceneCamera.enabled)
            ++enabledCount;
    }
    
    if (enabledCount == 0 || framebuffer.width <= 0 || framebuffer.height <= 0)
    {
        return;
    }
    
    switch (settings.splitScreen)
    {
    case AcornData::SplitScreenSettings::VerticalSplit:
        ConfigureStripViewports(
            *this, framebuffer, enabledCount, true);
        break;

    case AcornData::SplitScreenSettings::HorizontalSplit:
        ConfigureStripViewports(
            *this, framebuffer, enabledCount, false);
        break;

    case AcornData::SplitScreenSettings::GridSplit:
        ConfigureGridViewports(
            *this, framebuffer, enabledCount);
        break;
    }    
}





SceneUpdateResult Scene::UpdateScene(
        float deltaTime,
        const std::array<Input::PlayerInput, 2>& playerInputs,
        bool multiplayerEnabled,
        bool skipGameplay)
{
    SceneUpdateResult result;

    // Successful CreatePlayers establishes two players and two cameras.
    // Failed loading leaves playersReady false.
    if (!playersReady || ownedSceneRoot == 0)
        return result;
    
    // Participation changes still apply on a scene-switch frame.
    SetMultiplayerEnabled(multiplayerEnabled);

    if (skipGameplay)
        return result;
    
    constexpr float goalRadius = 1.5f;
    constexpr float goalRadiusSquared = goalRadius * goalRadius;
    
    bool anyPlayerInside = false;
    
    
    world.each(
        [&](const ECS::SceneMember& membership,
            ECS::Player& player,
            AcornData::EulerTransform& transform)
        {
            if (membership.sceneRoot != ownedSceneRoot ||
                !player.active ||
                player.inputIndex >= playerInputs.size() ||
                player.cameraIndex >= cameras.size())
            {
                return;
            }
            
            const auto& input = playerInputs[player.inputIndex];
            auto& camera = cameras[player.cameraIndex].camera;

            // Begin from the authoritative entity rotation.
            // Reuse the existing quaternion-based look calculation,
            // including this camera's inversion settings.
            // Continue from the previous frame's quaternion orientation.
            camera.SetOrientation(player.orientation);
            
            camera.ApplyLookDelta(
                glm::vec2(input.lookRight, input.lookUp)
                * player.lookSpeed * deltaTime);

            player.orientation = camera.orientation;
            const glm::quat& orientation = player.orientation;

            // Derived representation for inspection and description-based code.
            // Player movement does not read this back as its rotation authority.
            transform.rotationDegrees =
                AcornMath::GetRotationXYZDegrees(orientation);
            
            // Camera-local -Z is forward.
            glm::vec3 localMovement{
                input.right,
                input.up,
                -input.forward
            };

            // Prevent diagonal movement from being faster.
            const float lengthSquared =
                glm::dot(localMovement, localMovement);

            if (lengthSquared > 1.0f)
                localMovement /= glm::sqrt(lengthSquared);

            transform.position +=
                orientation * localMovement
                * player.moveSpeed * deltaTime;

            // Check the player's updated world position.
            const glm::vec3 offset =
                transform.position - goalPosition;

            if (glm::dot(offset, offset) <= goalRadiusSquared)
                anyPlayerInside = true;            
        }); 
    
    
    // All player movement is finished before following their poses.
    SyncPlayerCameras();

    if (!anyPlayerInside)
    {
        // All active players are outside: a later entry may finish.
        goalArmed = true;
    }
    else if (goalArmed)
    {
        result.goalReached = true;

        // Report once per entry, even if the caller does not immediately
        // replace the scene. Leaving the goal allows another entry.
        goalArmed = false;
    }
    
    return result;    
}




void Scene::DrawScene(const ShaderProgram& shader)
{
    // Establish a clean whole-frame background first.
    // This also gives a defined result if every camera is disabled.
    glDisable(GL_SCISSOR_TEST);
    
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_SCISSOR_TEST);
    
    
    
    for (const SceneCamera& sceneCamera : cameras)
    {
        if (!sceneCamera.enabled ||
            !sceneCamera.camera.HasValidViewport())
        {
            continue;
        }
        
        const Rendering::Viewport& viewport = sceneCamera.camera.viewport;
        
        // Map this camera's image into its rectangle.
        glViewport(
            viewport.x, viewport.y,
            viewport.width, viewport.height);
        
        // Restrict clearing and drawing to the same rectangle.
        glScissor(
            viewport.x, viewport.y,
            viewport.width, viewport.height);
        
        // Set the background color saved in this camera 
        const glm::vec3& background = sceneCamera.backgroundColor;
        glClearColor(
            background.r,
            background.g,
            background.b,
            1.0f);
        
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        
        const Rendering::CameraMatrices cameraMatrices = sceneCamera.camera.GetMatrices(); 
        
        
        DrawModelsForCamera(shader, cameraMatrices, sceneCamera);
    }
    
    
    // Later rendering should not inherit the last camera's restriction.
    glDisable(GL_SCISSOR_TEST);
}


void Scene::DrawModelsForCamera(
    const ShaderProgram& shader, 
    const Rendering::CameraMatrices& matrices,
    const SceneCamera& sceneCamera) const
{
    if (renderSceneRoot == 0)
    {
        return;
    }
    
    // Flecs infers the required component types from these parameters.
    // Const references let this pass read the component values.
    world.each(
    [&](flecs::entity entity,               // flecs::entity entity parameter supplies the matching entity’s identity so it can compare it with hiddenEntity.
            const ECS::SceneMember& membership,
            const AcornData::EulerTransform& placement,
            const ECS::Mesh& mesh)
        {
            // Draw only the selected scene, excluding this camera's body.
            if (membership.sceneRoot != renderSceneRoot ||
                entity.id() == sceneCamera.hiddenEntity)
            {
                return;
            }
            
            glm::mat4 entityWorld;
            
            if (const auto* player = entity.try_get<ECS::Player>())
            {
                // Player rotation stays quaternion-based through rendering.
                entityWorld = AcornMath::BuildModelMatrix(
                    placement.position,
                    placement.scale,
                    player->orientation);
            }
            else
            {
                entityWorld = AcornMath::BuildModelMatrix(placement);
            }

            Rendering::DrawModel(
                world,
                shader,
                matrices,
                mesh.model,
                entityWorld);
        });
}


bool LoadSceneFromDescription(
    Scene& destination,
    const AcornData::SceneDescription& description,
    const SceneTextureLookup& textures)
{
    // Deliberate policy: fully unload the old level before loading this one.
    destination.Clear();
    
    destination.name = description.name;
    destination.sceneID = description.sceneID;
    destination.settings = description.settings;
    destination.playerStarts = description.playerStarts;
    destination.goalPosition = description.goalPosition;
    
    
    // Create scene cameras. CreatePlayers later binds player entities
    // and applies their eye offsets.
    destination.cameras.resize(description.playerStarts.size());
    
    
    for (std::size_t i = 0; i < description.playerStarts.size(); ++i)
    {
        const auto& start = description.playerStarts[i];
        SceneCamera& view = destination.cameras[i];

        // set up players camera 
        view.ID = static_cast<int>(i);
        view.enabled = true;
        view.backgroundColor =
            description.settings.defaultBackgroundColor;

        view.camera.SetPosition(start.position);
        view.camera.SetRotationDegrees(start.rotationDegrees);
    }
    
    // Currently level fails if objects don't load. 
    // Note: Maybe chang to warning later, allow scenes with missing models? 
    for (const auto& objectDescription : description.objects)
    {
        AcornData::TextureEntityId texture{};
        
        if (!objectDescription.textureFilePath.empty())
        {
            const auto found =
                textures.find(objectDescription.textureFilePath);

            if (found != textures.end())
            {
                texture = found->second;
            }
            else
            {
                std::cerr
                    << "[Texture] No loaded texture for: "
                    << objectDescription.textureFilePath
                    << '\n';
            }            
        }
        
        
        if (!destination.AddObject(objectDescription, texture))
        {
            // Do not leave a partially constructed level active.
            destination.Clear();
            return false;
        }
    }
    
    return true;
    
}






















