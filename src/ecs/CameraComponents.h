#pragma once

// Project headers
#include "graphics/Camera.h"
#include "graphics/Renderer.h"
#include "ComponentOps.h"
#include "SpringArm.h"
#include "Transform.h"
#include "SpringArmSettings.h"

// Standard libraries
#include <cassert>
#include <optional>
#include <utility>

// Third-party libraries
#include <flecs.h>
#include <glm/glm.hpp> 




// Preferences applied only to look input, not to XYZ rotation setters/getters.
struct LookControlSettings
{
    bool bInvertHorizontal = false;
    bool bInvertVertical = false;
};
    


namespace ECS
{
    
    // Non-owning convenience handle.
    // The world owns the entity and its attached components.
    struct BasicCamera
    {
        // Creates a new entity with the standard camera composition.
        static BasicCamera Create(
            flecs::world& world,
            const Transform& initialPose = Transform{}); 
        
        
        // Creates a camera whose lifetime belongs to lifetimeOwner.
        // world and lifetimeOwner must belong to the same Flecs world.
        // This establishes lifetime ownership, not spatial following.
        static BasicCamera Create(
            flecs::world& world,
            const Transform& initialPose,
            flecs::entity lifetimeOwner);
        
        
        // Wraps an existing camera entity.
        // Requires CameraData and Transform to already be attached.
        explicit BasicCamera(flecs::entity entity) 
            : entity_(entity)
        {
            assert(entity_.is_alive());
            assert(entity_.has<Rendering::CameraData>());
            assert(entity_.has<Transform>());
        }
        
        flecs::entity Entity() const
        {
            return entity_;
        }


        // Return value copies so callers cannot retain references to Flecs
        // storage after a world change or component removal.
        std::optional<Rendering::CameraData> CameraData() const
        {
            if (!entity_.is_alive()) return std::nullopt;
            const auto* data = entity_.try_get<Rendering::CameraData>();
            return data ? std::optional<Rendering::CameraData>(*data) : std::nullopt;
        }

        std::optional<Transform> Pose() const
        {
            if (!entity_.is_alive()) return std::nullopt;
            const auto* pose = entity_.try_get<Transform>();
            return pose ? std::optional<Transform>(*pose) : std::nullopt;
        }
        
        // Using the [[nodiscard]] because these can be rejected from invalid inputs leaving the action unperformed 

        // The callback edits only this component. EditExisting checks that it
        // exists and calls modified<T>() after the callback returns.
        // Validate fallible input before editing; do not retain the reference.
        template<typename Edit>
        [[nodiscard]] bool EditCameraData(Edit&& edit)
        {
            return EditExisting<Rendering::CameraData>(entity_, std::forward<Edit>(edit));
        }

        template<typename Edit>
        [[nodiscard]] bool EditPose(Edit&& edit)
        {
            return EditExisting<Transform>(entity_, std::forward<Edit>(edit));
        }
        
    private:
        flecs::entity entity_;
    };
    
    
}






// Immediately aims the camera at a target.
// target and upReference must be expressed in the pose's parent frame.
// For a root pose, these are world-space inputs.
// Returns false and preserves orientation if a usable orientation cannot be built.
bool LookAt(
    ECS::Transform& pose,
    const glm::vec3& target,
    const glm::vec3& upReference);
    

// Adds a user-requested look change, measured in degrees.
// Before inversion: positive X turns toward the camera's own right;
// positive Y turns toward the camera's own up.
// Applies lookControls, then local yaw, then pitch about the updated local right axis.
// Works while tilted or upside down. No target is required.
// Changes orientation only; does not read input devices, orbit, or clamp pitch.
// Requires finite input values.

    
// Applies look input to a pose.
// Positive input X means look right; positive Y means look up.
// Does not read devices, follow a target, or resolve a parent.
void ApplyLookDelta(
    ECS::Transform& pose,
    const LookControlSettings& controls,
    const glm::vec2& lookDegrees); 
    

// Selects which Euler rotation channels to inherit from the target.
//
// Disabled channels contribute zero target rotation.
// The arm's own mounting orientation is applied separately afterward.
//
// This defines Acorn's inheritance policy; it is not a complete
// reproduction of Unreal's spring-arm implementation.
glm::quat ResolveInheritedRotation(
    const ECS::Transform& target, 
    const CameraSettings& settings);






/*

namespace GameplaySystems
{
    
    static struct CameraManager
    {
    
        void Update()
        {
            for each(Rendering::CameraData* camera : cameras_)
            {
                // collect the view
            }
            
            // make the screen render
        }
        
    private:
        std::vector<Rendering::CameraData*> cameras_;
    };
    
}

*/




/*
    BasicCamera usage example:
 
        ECS::Transform initialPose{};
        initialPose.SetPosition(glm::vec3{0.0f, 0.75f, 0.0f});

        ECS::BasicCamera camera =
            ECS::BasicCamera::Create(world, initialPose);

        // Connect lifetime ownership separately.
        camera.Entity().child_of(player);

        // Each callback receives the stored value briefly. The edit method
        // checks its existence and notifies Flecs after the callback.
        const bool moved = camera.EditPose([](ECS::Transform& pose) {
            pose.TranslateParent(glm::vec3{0.0f, 1.0f, 0.0f});
        });

        const bool configured = camera.EditCameraData([](Rendering::CameraData& data) {
            data.projectionSettings.verticalFovDegrees = 80.0f;
        });
        
     -------   
        
    // Combined creation and lifetime ownership.
    ECS::BasicCamera camera =
        ECS::BasicCamera::Create(world, initialPose, player);
    
     -------  
    
    // The same operations written separately.
    ECS::BasicCamera camera =
        ECS::BasicCamera::Create(world, initialPose);

    camera.Entity().child_of(player);
 
 
*/




