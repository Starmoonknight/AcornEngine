#include "CameraComponents.h"

// Project headers
#include "graphics/Camera.h"

// Standard libraries 
#include <cassert>
#include <cmath>



namespace ECS
{
    
    
    BasicCamera BasicCamera::Create(flecs::world& world, const Transform& initialPose)
    {
        flecs::entity entity = world.entity();
            
        entity.set<Rendering::CameraData>(Rendering::CameraData{});
        entity.set<Transform>(initialPose);
            
        return BasicCamera(entity);
    }
    
    BasicCamera BasicCamera::Create(flecs::world& world, const Transform& initialPose, flecs::entity lifetimeOwner)
    {
        BasicCamera camera = Create(world, initialPose);

        camera.Entity().child_of(lifetimeOwner);

        return camera;
    }
    

    
}






bool LookAt(ECS::Transform& pose, const glm::vec3& target, const glm::vec3& upReference)
{
    glm::quat result = pose.GetOrientation();

    if (!AcornMath::TryMakeLookOrientation(
            pose.GetPosition(), target, result, upReference))
    {
        return false;
    }

    pose.SetOrientation(result);
    return true;
}


void ApplyLookDelta(ECS::Transform& pose, const LookControlSettings& controls, const glm::vec2& lookDegrees)
{
    assert(std::isfinite(lookDegrees.x) && std::isfinite(lookDegrees.y));
    
    // The caller supplies positive X for right and positive Y for up.
    const float horizontal = controls.bInvertHorizontal
        ? -lookDegrees.x
        : lookDegrees.x;

    const float vertical = controls.bInvertVertical
        ? -lookDegrees.y
        : lookDegrees.y;

    // Preserve the existing camera's positive-right yaw convention.
    glm::quat orientation = pose.GetOrientation();
    AcornMath::YawLocal(orientation, horizontal);
    pose.SetOrientation(orientation);

    // Pitch around the right axis after applying yaw.
    pose.RotateLocalX(vertical);
}


glm::quat ResolveInheritedRotation(
    const ECS::Transform& target, 
    const CameraSettings& settings)
{
    if (!settings.bInheritTargetRotation)
        return glm::quat{1.0f, 0.0f, 0.0f, 0.0f};

    if (settings.bInheritPitch
        && settings.bInheritYaw
        && settings.bInheritRoll)
    {
        return target.GetOrientation();
    }
    
    glm::vec3 angles = target.GetRotationDegrees();

    if (!settings.bInheritPitch)
        angles.x = 0.0f;

    if (!settings.bInheritYaw)
        angles.y = 0.0f;

    if (!settings.bInheritRoll)
        angles.z = 0.0f;

    return AcornMath::MakeOrientationXYZ(angles);
}

