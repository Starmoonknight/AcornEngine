#pragma once

// Project headers
#include "AcornMath.h"
#include "graphics/ModelInstance.h"

// Standard library 
#include <cstddef>
#include <string>

// Third-party libraries
#include <flecs.h>



namespace ECS
{
    
    // Rendering data for one entity. A scene entity's drawable model.
    // The model references shared assets and owns its local visual settings.
    struct Mesh
    {
        AcornData::ModelInstance model;
    };

    // Display label, independent of Flecs' built-in entity name.
    // Duplicate labels are allowed. Runtime references use entity IDs.
    struct Name
    {
        std::string value;
    };

    // Identifies which scene root this entity belongs to.
    // Used to select entities for gameplay and drawing.
    struct SceneMember
    {
        flecs::entity_t sceneRoot = 0;
    };
    
    
    // Control settings and persistent orientation for a player entity.
    // Transform stores world position/scale and a derived Euler rotation.
    // Mesh stores the local visual model and its adjustments.
    struct Player
    {
        // Slots in the current input array and scene camera vector.
        std::size_t inputIndex = 0;
        std::size_t cameraIndex = 0;

        // Local offset from the player's origin to the eyes.
        // The visual model's scale does not affect this offset.
        glm::vec3 eyeOffset{0.0f, 0.75f, 0.0f};
        
        // Authoritative runtime rotation for this player.
        // Transform::rotationDegrees is derived from this value.
        glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};

        float moveSpeed = 8.0f;
        float lookSpeed = 90.0f; // Degrees per second.

        // Whether this player currently participates in gameplay.
        bool active = true;
    };
    
}





//  NOTE:       Small potential future problem with current player transform because of Euler and quat
//              rotating a player by directly editing only Transform::rotationDegrees will no longer work 
//              reliably—it will be overwritten by the derived value. 
//              A future player rotation setter should update the quaternion and its Euler representation together.