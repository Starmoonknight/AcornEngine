#pragma once

// Project headers 
#include "LookControls.h"

// Third-party libraries 
#include <glm/vec3.hpp>


namespace ECS
{

    // Authored movement and camera-input settings. Saved with a player placement.
    struct Player
    {
        float moveSpeed = 8.0f;
        float lookSpeed = 90.0f; // Degrees per second.

        // Local eye-height preset, independent of the visual model's scale.
        // PlayerCharacter::SetSettings currently writes this into the arm
        // mount, the scene may also author that mount directly.
        glm::vec3 eyeOffset{0.0f, 0.75f, 0.0f};
        LookControlSettings lookControls{};
    };
    
}
