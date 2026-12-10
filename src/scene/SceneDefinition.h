#pragma once

// Project headers
#include "ecs/PlayerData.h"
#include "ecs/SpringArm.h"
#include "assets/NativeModelInstance.h"

// Standard library 
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>





namespace AcornData
{
    
    enum class SceneViewLayout { VerticalSplit, HorizontalSplit, Grid };
    // Authored data, independent of Flecs entity IDs and OpenGL resources.
    struct ModelPlacement
    {
        std::uint64_t placementId = 0; // Unique within a scene; zero is unassigned.
        std::string name;
        ECS::Transform pose{};
        NativeModelInstance model{};
    };
    
    
    struct PlayerPlacement
    {
        PlayerPlacement()
        {
            arm.length = 0.0f;
            arm.settings.aimMode = CameraAimMode::WorldOrientation;
            armMount.SetPosition(settings.eyeOffset);
        }
        std::uint64_t placementId = 0;
        std::string name;
        ECS::Transform pose{};
        ECS::Player settings{};
        ECS::SpringArm arm{};
        ECS::Transform armMount{};
        Rendering::ProjectionSettings projection{};
        bool enabled = true;
        glm::vec3 backgroundColor{0.15f, 0.2f, 0.25f};
        // Optional body model follows the player's body pose. This is a local
        // visual offset, not a second authority for the player world pose.
        std::optional<NativeModelInstance> bodyModel;
        ECS::Transform bodyLocal{};
    };
    
    
    struct SceneDefinition
    {
        std::string name;
        glm::vec3 backgroundColor{0.15f, 0.2f, 0.25f};
        SceneViewLayout viewLayout = SceneViewLayout::VerticalSplit;
        // Optional gameplay destination; a scene with no goal does not advance levels.
        std::optional<glm::vec3> goalPosition;
        float goalRadius = 1.5f;
        std::vector<ModelPlacement> models;
        std::vector<PlayerPlacement> players;
    };
    
    
    // Assign zero IDs in this definition and reject duplicates across models
    // and players. Does not publish the IDs until the definition is saved.
    [[nodiscard]] bool PreparePlacementIds(SceneDefinition& scene, std::string& error);

    // Called when authoring a new placement, not when loading an existing one.
    // The asset's default pose is copied once; future asset edits do not move it.
    ModelPlacement NewModelPlacement(const NativeModelAsset& asset, std::string name);
    
}




namespace SceneDefinitionIO
{
    // Accepts scene versions 1 and 2. Version 1 receives temporary IDs in
    // file order, saving as version 2 makes those IDs persistent.
    [[nodiscard]] bool Read(const std::filesystem::path& path,
        AcornData::SceneDefinition& output, std::string& error);
    
    [[nodiscard]] bool Write(const std::filesystem::path& path,
        const AcornData::SceneDefinition& definition, std::string& error);
}
