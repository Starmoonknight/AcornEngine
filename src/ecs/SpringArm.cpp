#include "SpringArm.h"

// Project headers
#include "AcornMath.h"
#include "CameraComponents.h"
#include "ComponentOps.h"
#include "EntityOps.h"

// Standard libraries 
#include <algorithm>
#include <cmath>




namespace 
{
    
    bool ValidSettings(const CameraSettings& value)
    {
        if (!std::isfinite(value.orbitDegreesPerSecond)) return false;
        if (value.inheritanceMode != ECameraInheritanceMode::SelectEulerChannels &&
            value.inheritanceMode != ECameraInheritanceMode::StableHorizon) return false;
        if (value.mountRotation != ECameraMountRotation::FullTarget &&
            value.mountRotation != ECameraMountRotation::InheritedTarget) return false;
        if (value.movementMode != ECameraMovementMode::Follow &&
            value.movementMode != ECameraMovementMode::Orbit &&
            value.movementMode != ECameraMovementMode::FixedPosition) return false;
        if (value.aimMode != ECameraAimMode::AlongArm &&
            value.aimMode != ECameraAimMode::AtAnchor &&
            value.aimMode != ECameraAimMode::WorldOrientation &&
            value.aimMode != ECameraAimMode::WorldPoint) return false;
        return value.orbitDrive == ECameraOrbitDrive::Automatic ||
            value.orbitDrive == ECameraOrbitDrive::SuppliedOrientation;
    }
    
    
    bool ValidLag(const CameraLag& value)
    {
        return std::isfinite(value.cameraLagSpeed) && value.cameraLagSpeed >= 0.0f
            && std::isfinite(value.cameraRotationLagSpeed) && value.cameraRotationLagSpeed >= 0.0f
            && std::isfinite(value.cameraLagMaxDistance) && value.cameraLagMaxDistance >= 0.0f;
    }
    
    
}





namespace ECS
{
    
    
    bool ComputeSpringArmPose(const ::ECS::SpringArm& arm, const SpringArmRuntime& runtime, const Transform& mount,
        const Transform& targetWorld, const Transform& cameraWorld, float deltaSeconds, bool snap,
        SpringArmResult& output)
    {
        if (!runtime.active || !std::isfinite(deltaSeconds) || deltaSeconds < 0.0f ||
            !std::isfinite(arm.length) || arm.length < 0.0f ||
            !AcornMath::IsFinite(arm.targetOffsetWorld) ||
            !AcornMath::IsFinite(arm.socketOffsetLocal) ||
            !ValidSettings(arm.settings) || !ValidLag(arm.lag))
        {
            return false;
        }

        SpringArmResult next{cameraWorld, runtime};
        glm::quat inherited{1.0f, 0.0f, 0.0f, 0.0f};
        if (arm.settings.bInheritTargetRotation)
        {
            if (arm.settings.inheritanceMode == ECameraInheritanceMode::StableHorizon)
            {
                const glm::vec3 forward = targetWorld.GetForward();
                const glm::vec3 horizontal{forward.x, 0.0f, forward.z};
                const float horizontalLength = glm::length(horizontal);
                if (horizontalLength > 0.001f)
                {
                    next.runtime.lastHorizontalForward = horizontal / horizontalLength;
                }
                // Near vertical, retain the previous horizontal direction to
                // choose a stable right axis. The view still points vertically.
                const glm::vec3 right = glm::normalize(glm::cross(
                    horizontalLength > 0.001f ? forward : next.runtime.lastHorizontalForward,
                    glm::vec3{0.0f, 1.0f, 0.0f}));
                const glm::vec3 up = glm::normalize(glm::cross(right, forward));
                
                if (!AcornMath::TryNormalize(glm::quatLookAtRH(forward, up), inherited))
                {
                    return false;
                }
            }
            else inherited = ResolveInheritedRotation(targetWorld, arm.settings);            
        }
        const glm::quat mountRotation =
            arm.settings.mountRotation == ECameraMountRotation::InheritedTarget
                ? inherited : targetWorld.GetOrientation();
        const glm::vec3 rawAnchor = 
            targetWorld.GetPosition() + mountRotation * mount.GetPosition() + arm.targetOffsetWorld;
        const glm::quat base = AcornMath::Normalized(inherited * mount.GetOrientation());
        
        glm::vec3 anchor = rawAnchor;
        if (arm.settings.movementMode != ECameraMovementMode::FixedPosition)
        {
            if (snap || runtime.snapNext || !runtime.lagInitialized ||
                !arm.lag.enableCameraLag || arm.lag.cameraLagSpeed == 0.0f)
            {
                next.runtime.laggedAnchor = rawAnchor;
            }
            else
            {
                const float alpha = 1.0f - std::exp(-arm.lag.cameraLagSpeed * deltaSeconds);
                next.runtime.laggedAnchor += alpha * (rawAnchor - next.runtime.laggedAnchor);
                const glm::vec3 separation = next.runtime.laggedAnchor - rawAnchor;
                const float distance = glm::length(separation);
                if (arm.lag.cameraLagMaxDistance > 0.0f &&
                    distance > arm.lag.cameraLagMaxDistance)
                {
                    next.runtime.laggedAnchor = rawAnchor
                       + separation * (arm.lag.cameraLagMaxDistance / distance);
                }
            }
            anchor = next.runtime.laggedAnchor;
        }
        else next.runtime.laggedAnchor = rawAnchor;
        
        glm::quat placement = base;
        if (arm.settings.movementMode == ECameraMovementMode::Orbit)
        {
            glm::quat orbital = runtime.orbitOrientation;
            if (arm.settings.orbitDrive == ECameraOrbitDrive::Automatic)
            {
                next.runtime.orbitAngleDegrees = std::fmod(
                    runtime.orbitAngleDegrees
                        + static_cast<double>(arm.settings.orbitDegreesPerSecond) * deltaSeconds,
                    360.0);
                if (next.runtime.orbitAngleDegrees < 0.0)
                {
                    next.runtime.orbitAngleDegrees += 360.0;
                }
                orbital = AcornMath::MakeOrientationXYZ(
                    glm::vec3{0.0f, static_cast<float>(next.runtime.orbitAngleDegrees), 0.0f});
            }
            placement = AcornMath::Normalized(base * orbital);
        }
        if (arm.settings.movementMode != ECameraMovementMode::FixedPosition)
        {
            next.camera.SetPosition(anchor + placement
               * (glm::vec3{0.0f, 0.0f, arm.length} + arm.socketOffsetLocal));
        }
        
        glm::quat desired = placement;
        switch (arm.settings.aimMode)
        {
        case ECameraAimMode::AlongArm: break;
        case ECameraAimMode::AtAnchor:
            if (!AcornMath::TryMakeLookOrientation(next.camera.GetPosition(), rawAnchor,
                desired, placement * glm::vec3{0.0f, 1.0f, 0.0f}))
            {
                return false;
            }
            break;
        case ECameraAimMode::WorldOrientation:
            desired = runtime.aimOrientationWorld;
            break;
        case ECameraAimMode::WorldPoint:
            if (!AcornMath::TryMakeLookOrientation(next.camera.GetPosition(),
                runtime.aimPointWorld, desired, glm::vec3{0.0f, 1.0f, 0.0f}))
            {
                return false;
            }
            break;
        default: return false;
        }
        
        if (snap || runtime.snapNext || !runtime.lagInitialized ||
            !arm.lag.enableCameraRotationLag || arm.lag.cameraRotationLagSpeed == 0.0f)
            next.runtime.laggedView = desired;
        else
        {
            const float alpha = 1.0f - std::exp(-arm.lag.cameraRotationLagSpeed * deltaSeconds);
            next.runtime.laggedView = AcornMath::InterpolateOrientation(
                next.runtime.laggedView, desired, alpha);
        }
        next.camera.SetOrientation(next.runtime.laggedView);
        next.runtime.lagInitialized = true;
        next.runtime.snapNext = false;
        output = next; // Commit to caller only after all calculations succeed.
        return true; 
    }
    
    
    SpringArmEntity SpringArmEntity::Create(flecs::world& world, const Transform& mount)
    {
        world.component<ArmTarget>().add(flecs::Exclusive);
        world.component<ArmCamera>().add(flecs::Exclusive);
        world.component<CameraDriver>().add(flecs::Exclusive);
        flecs::entity entity = world.entity();
        entity.set<Transform>(mount);
        entity.set<SpringArm>(SpringArm{});
        entity.set<SpringArmRuntime>(SpringArmRuntime{});
        return SpringArmEntity(entity);
    }
    
    
    void SpringArmEntity::ResetLag()
    {
        (void)EditExisting<SpringArmRuntime>(entity_, [](SpringArmRuntime& state)
        {
            state.lagInitialized = false;
        });
    }
    
    
    bool SpringArmEntity::BindTarget(flecs::entity target)
    {
        if (!entity_.is_alive() || !entity_.has<SpringArm>() || !entity_.has<Transform>() ||
            !target.is_alive() || !SameWorld(entity_, target) ||
            target.id() == entity_.id() || !target.has<Transform>())
        {
            return false;
        }
        const flecs::entity camera = entity_.target<ArmCamera>();
        if (camera.id() == target.id())
        {
            return false;
        }
        entity_.add<ArmTarget>(target);
        ResetLag();
        return true;
    }
    
    
    bool SpringArmEntity::BindCamera(flecs::entity camera)
    {
        if (!entity_.is_alive() || !entity_.has<SpringArm>() || !entity_.has<Transform>() ||
            !camera.is_alive() || !SameWorld(entity_, camera) ||
            camera.id() == entity_.id() || !camera.has<Transform>() ||
            !camera.has<Rendering::CameraData>())
        {
            return false;
        }
        const flecs::entity target = entity_.target<ArmTarget>();
        if (target.id() == camera.id())
        {
            return false;
        }
        const flecs::entity driver = camera.target<CameraDriver>();
        if (driver.id() != 0 && driver.id() != entity_.id())
        {
            return false;
        }
        const flecs::entity oldCamera = entity_.target<ArmCamera>();
        if (oldCamera.id() != 0 && oldCamera.id() != camera.id() && oldCamera.is_alive())
        {
            oldCamera.remove<CameraDriver>(entity_);
        }
        entity_.add<ArmCamera>(camera);
        camera.add<CameraDriver>(entity_);
        ResetLag();
        return true;
    }
    
    bool SpringArmEntity::BindCamera(const BasicCamera& camera)
    {
        return BindCamera(camera.Entity());
    }

    
    void SpringArmEntity::ClearTarget()
    {
        if (!entity_.is_alive()) return;
        
        const flecs::entity old = entity_.target<ArmTarget>();
        if (old.id() != 0)
        {
            entity_.remove<ArmTarget>(old);
        }
        ResetLag();
    }

    void SpringArmEntity::ClearCamera()
    {
        if (!entity_.is_alive()) return;
        
        const flecs::entity old = entity_.target<ArmCamera>();
        if (old.id() != 0)
        {
            entity_.remove<ArmCamera>(old);
            if (old.is_alive())
            {
                old.remove<CameraDriver>(entity_);
            }
        }
        ResetLag();
    }
    
    
    bool SpringArmEntity::SetArmLength(float length)
    {
        if (!std::isfinite(length) || length < 0.0f) return false;
        return EditExisting<SpringArm>(entity_, [length](SpringArm& value) { value.length = length; });
    }
    bool SpringArmEntity::SetTargetOffsetWorld(const glm::vec3& offset)
    {
        if (!AcornMath::IsFinite(offset)) return false;
        return EditExisting<SpringArm>(entity_, [&offset](SpringArm& value) { value.targetOffsetWorld = offset; });
    }
    bool SpringArmEntity::SetSocketOffsetLocal(const glm::vec3& offset)
    {
        if (!AcornMath::IsFinite(offset)) return false;
        return EditExisting<SpringArm>(entity_, [&offset](SpringArm& value) { value.socketOffsetLocal = offset; });
    }
    bool SpringArmEntity::SetSettings(CameraSettings settings)
    {
        if (!ValidSettings(settings)) return false;
        settings.orbitDegreesPerSecond = std::clamp(settings.orbitDegreesPerSecond, -36000.0f, 36000.0f);
        return EditExisting<SpringArm>(entity_, [settings](SpringArm& value) { value.settings = settings; });
    }
    bool SpringArmEntity::SetLag(CameraLag lag)
    {
        if (!ValidLag(lag)) return false;
        return EditExisting<SpringArm>(entity_, [lag](SpringArm& value) { value.lag = lag; });
    }
    bool SpringArmEntity::SetAimOrientationWorld(const glm::quat& orientation)
    {
        glm::quat normalized;
        if (!AcornMath::TryNormalize(orientation, normalized)) return false;
        return EditExisting<SpringArmRuntime>(entity_, [normalized](SpringArmRuntime& state) { state.aimOrientationWorld = normalized; });
    }
    bool SpringArmEntity::SetOrbitOrientation(const glm::quat& orientation)
    {
        glm::quat normalized;
        if (!AcornMath::TryNormalize(orientation, normalized)) return false;
        return EditExisting<SpringArmRuntime>(entity_, [normalized](SpringArmRuntime& state) { state.orbitOrientation = normalized; });
    }
    bool SpringArmEntity::SetAimPointWorld(const glm::vec3& point)
    {
        if (!AcornMath::IsFinite(point)) return false;
        return EditExisting<SpringArmRuntime>(entity_, [&point](SpringArmRuntime& state) { state.aimPointWorld = point; });
    }
    bool SpringArmEntity::SetActive(bool active)
    {
        return EditExisting<SpringArmRuntime>(entity_, [active](SpringArmRuntime& state)
        {
            if (state.active != active) state.lagInitialized = false;
            state.active = active;
        });
    }
    bool SpringArmEntity::SnapNext()
    {
        return EditExisting<SpringArmRuntime>(entity_, [](SpringArmRuntime& state) { state.snapNext = true; });
    }
    
    
    void RegisterSpringArmSystem(flecs::world& world)
    {
        //Registers the relationship type and tells Flecs an arm can have only one target through this relationship. 
        //The next two lines do the same for its camera and for a camera’s reverse driver relationship.
        world.component<ArmTarget>().add(flecs::Exclusive);
        world.component<ArmCamera>().add(flecs::Exclusive);
        world.component<CameraDriver>().add(flecs::Exclusive);
        
        
        // Creates a Flecs system.
        // The three C++ template types become query terms: an entity must have all three components to match. 
        // const means the callback reads authored settings and mount pose; runtime is writable. 
        // The quoted name is for identifying the system.
        world.system<const SpringArm, const Transform, SpringArmRuntime>("UpdateSpringArms")
            .kind(flecs::PostUpdate)                                        
            .read<Transform>()                // Target and camera are looked up outside query terms.
            .write<Transform>()               // Camera Transform is written through its entity.
            .each([](flecs::entity armEntity, const SpringArm& arm,
                     const Transform& mount, SpringArmRuntime& runtime)
            {
                const flecs::entity target = armEntity.target<ArmTarget>();
                const flecs::entity camera = armEntity.target<ArmCamera>();
                
                if (!target.is_alive() || !camera.is_alive() ||
                    target.id() == camera.id() || target.id() == armEntity.id() ||
                    camera.id() == armEntity.id() ||
                    !camera.has<Rendering::CameraData>() ||
                    camera.target<CameraDriver>().id() != armEntity.id())
                {
                    return;
                }
                
                const Transform* targetPose = target.try_get<Transform>();
                const Transform* cameraPose = camera.try_get<Transform>();
                if (!targetPose || !cameraPose)
                {
                    return;
                }
                
                SpringArmResult result;
                if (!ComputeSpringArmPose(arm, runtime, mount, *targetPose,
                    *cameraPose, armEntity.world().delta_time(), false, result))
                {
                    return;
                }
                
                runtime = result.runtime;
                camera.set<Transform>(result.camera);
            });
    }
    
    

}
