#pragma once

// Project headers
#include "SpringArmSettings.h"
#include "Transform.h"
#include "graphics/Camera.h"

// Third-party libraries
#include <flecs.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>



namespace ECS
{

    struct BasicCamera;

    // Authored arm configuration. The mount pose is a separate Transform on
    // the same entity. No entity handles or frame history are stored here.
    struct SpringArm
    {
        float length = 1.0f;
        glm::vec3 targetOffsetWorld{0.0f};
        glm::vec3 socketOffsetLocal{0.0f};
        CameraSettings settings{};
        CameraLag lag{};
    };
    
    // Play-session state. Scene persistence should not save this component.
    struct SpringArmRuntime
    {
        bool active = true;
        bool snapNext = false;
        bool lagInitialized = false;
        glm::vec3 laggedAnchor{0.0f};
        glm::quat laggedView{1.0f, 0.0f, 0.0f, 0.0f};
        double orbitAngleDegrees = 0.0;
        glm::quat orbitOrientation{1.0f, 0.0f, 0.0f, 0.0f};
        glm::quat aimOrientationWorld{1.0f, 0.0f, 0.0f, 0.0f};
        glm::vec3 aimPointWorld{0.0f};
        // Fallback heading when the target faces nearly straight up/down.
        glm::vec3 lastHorizontalForward{0.0f, 0.0f, -1.0f};
        
        // NOTE:    Some of these, like the three first bool's might go into some
        //          save-during-playtime function at a later time, but that would probably 
        //          be in another struct with repeating values, or split them out from this at that point.
    };
    
    
    // Flecs pairs on the arm entity.  Tag types.
    // These express references, not spatial parenting or lifetime ownership.
    struct ArmTarget {};
    struct ArmCamera {};
    struct CameraDriver {}; // Reverse binding prevents two arms driving one camera.
    
    
    struct SpringArmResult
    {
        Transform camera;
        SpringArmRuntime runtime;
    };
    
    
    // Flecs-free calculation. On failure, output remains unchanged.
    bool ComputeSpringArmPose(
        const SpringArm& arm, const SpringArmRuntime& runtime,
        const Transform& mount, const Transform& targetWorld,
        const Transform& cameraWorld, float deltaSeconds, bool snap,
        SpringArmResult& output);

    
    // Non-owning convenience API. Call binding/configuration operations outside
    // world.progress(), while the owning world is writable and alive.
    // Never attach this wrapper as a Flecs component.
    class SpringArmEntity
    {
    public:
        explicit SpringArmEntity(flecs::entity entity) : entity_(entity) {}
        static SpringArmEntity Create(flecs::world& world, const Transform& mount);
        flecs::entity Entity() const { return entity_; }

        // Using the [[nodiscard]] because these can be rejected from invalid inputs leaving the action unperformed 
        [[nodiscard]] bool BindTarget(flecs::entity target);
        [[nodiscard]] bool BindCamera(flecs::entity camera);
        [[nodiscard]] bool BindCamera(const BasicCamera& camera);
        void ClearTarget();
        // Removes the camera binding and reverse driver pair; does not destroy
        // the camera entity. It can be bound to another arm afterward.
        void ClearCamera();

        [[nodiscard]] bool SetArmLength(float length);
        [[nodiscard]] bool SetTargetOffsetWorld(const glm::vec3& offset);
        [[nodiscard]] bool SetSocketOffsetLocal(const glm::vec3& offset);
        [[nodiscard]] bool SetSettings(CameraSettings settings);
        [[nodiscard]] bool SetLag(CameraLag lag);
        
        // Supplies the desired camera orientation in engine world coordinates.
        // Used when aimMode == WorldOrientation.
        bool SetAimOrientationWorld(const glm::quat& orientation);
        // Supplies the orbital orientation relative to the arm's base frame.
        // Used by Orbit + SuppliedOrientation.
        bool SetOrbitOrientation(const glm::quat& orientation);
        // Supplies a world-space point to look toward.
        // Used when aimMode == WorldPoint.
        bool SetAimPointWorld(const glm::vec3& point);
        
        bool SetActive(bool active);
        bool SnapNext();

    private:
        flecs::entity entity_;
        void ResetLag();
    };

    
    // Place cameras once at scene creation without advancing simulation time.
    void PlaceSpringArmsInitially(flecs::world& world);
    
    // Call once for each world that should update spring arms. The registered
    // system runs during world.progress(), after ordinary OnUpdate systems.
    void RegisterSpringArmSystem(flecs::world& world);
    
    
}


