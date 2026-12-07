#include "PlayerCharacter.h"

// Project headers
#include "ComponentOps.h"
#include "EntityOps.h"
#include "AcornMath.h"

// Standard libraries
#include <cmath>


namespace
{
    bool ValidSettings(const ECS::Player& value)
    {
        return std::isfinite(value.moveSpeed) && value.moveSpeed >= 0.0f
            && std::isfinite(value.lookSpeed) && value.lookSpeed >= 0.0f
            && AcornMath::IsFinite(value.eyeOffset);
    }
}


namespace ECS
{
    
    std::optional<PlayerCharacter> PlayerCharacter::Create(
        flecs::world& world, const Transform& initialBodyPose, const Player& settings)
    {
        if (!ValidSettings(settings)) return std::nullopt;
        // Add components
        world.component<PlayerArm>().add(flecs::Exclusive);
        flecs::entity player = world.entity();
        player.set<Transform>(initialBodyPose);
        player.set<Player>(settings);
        player.set<PlayerRuntime>(PlayerRuntime{});
        player.set<PlayerFrameInput>(PlayerFrameInput{});
        
        // ChildOf owns lifetime only. All poses used here are world-relative;
        // the arm mount is interpreted relative to the player's body pose.
        Transform mount{};
        mount.SetPosition(settings.eyeOffset);
        // Crate the SpringArm
        SpringArmEntity arm = SpringArmEntity::Create(world, mount);
        arm.Entity().child_of(player);                               // Register lifetime relationship 
        
        // Create the BasicCamera
        BasicCamera camera = BasicCamera::Create(world, Transform{}, player);
        CameraSettings cameraSettings{}; 
        // Default camera settings, give actual camera settings through the camera entity. 
        cameraSettings.movementMode = CameraMovementMode::Follow;      
        cameraSettings.aimMode = CameraAimMode::WorldOrientation;
        
        // Connect the SpringArm and Camera
        const bool ready = arm.SetArmLength(0.0f) 
            && arm.SetSettings(cameraSettings)
            && arm.BindTarget(player)
            && arm.BindCamera(camera) 
            && arm.SetAimOrientationWorld(initialBodyPose.GetOrientation()); 
        if (!ready)
        {
            // Keeping hard failures during implementation testing, later a log system can show warnings on failures
            player.destruct(); // ChildOf removes the arm and camera too.
            return std::nullopt;
        }
        player.add<PlayerArm>(arm.Entity()); 
        
        // FUTURE model step: create a separate player-owned model entity with
        // Transform + ModelInstance, including local visual facing correction.
        // Do not store a model or asset handle in Player movement data.
        return PlayerCharacter(player);
    }
    

    flecs::entity PlayerCharacter::ArmEntity() const
    {
        return entity_.is_alive() ? entity_.target<PlayerArm>() : flecs::entity::null(); 
    }

    flecs::entity PlayerCharacter::CameraEntity() const
    {
        const flecs::entity arm = ArmEntity();
        return arm.is_alive() ? arm.target<ArmCamera>() : flecs::entity::null();
    }

    bool PlayerCharacter::SubmitInput(const Input::PlayerInput& input)
    {
        const glm::vec3 movement{input.right, input.up, input.forward};
        const glm::vec2 look{input.lookRight, input.lookUp};
        
        if (!AcornMath::IsFinite(movement) ||
            !std::isfinite(look.x) || !std::isfinite(look.y))
        {
            return false;
        }
        
        return EditExisting<PlayerFrameInput>(entity_, [&](PlayerFrameInput& frame)
        {
            frame.movement = movement;
            frame.look = look;
        });
    }

    bool PlayerCharacter::SetInputSlot(std::size_t slot)
    {
        if (!entity_.is_alive() || !entity_.has<Player>() ||
            !entity_.has<PlayerFrameInput>())
        {
            return false;
        }
        
        entity_.set<PlayerInputSlot>({slot}); // Deliberate association, not an edit.
        return true;
    }

    bool PlayerCharacter::SetActive(bool active)
    {
        const flecs::entity arm = ArmEntity();
        
        if (!arm.is_alive() || !entity_.has<PlayerRuntime>() ||
            !arm.has<SpringArmRuntime>())
        {
            return false;
        }
        
        if (!SpringArmEntity(arm).SetActive(active)) return false;
        
        return EditExisting<PlayerRuntime>(entity_, [active](PlayerRuntime& state)
        {
            state.active = active;
        });
    }

    bool PlayerCharacter::SetSettings(const Player& settings)
    {
        if (!ValidSettings(settings)) return false;
        const flecs::entity arm = ArmEntity();
        
        if (!arm.is_alive() || !arm.has<Transform>() ||
            !entity_.has<Player>())
        {
            return false;
        }
        
        // Validate first, then update both values outside world.progress().
        if (!EditExisting<Player>(entity_, [settings](Player& value) { value = settings; }))
        {
            return false;
        }
        
        return EditExisting<Transform>(arm, [&settings](Transform& mount)
        {
            // Known authoring limit: this replaces a separately edited arm
            // mount position. Resolve the two settings before editor controls.
            mount.SetPosition(settings.eyeOffset);
        });
    }

    
    // Register one Flecs system called "MovePlayers" in the world. 
    void RegisterPlayerSystem(flecs::world& world)
    {
        // Tells Flecs that a player can have at most one (PlayerArm, arm) relationship target.
        world.component<PlayerArm>().add(flecs::Exclusive);
        
        // Consume one frame of input before checking activity or validity.
        // A missed submission next frame must not repeat this frame's movement.
        // Its query selects entities with all four components and runs this callback for each player during OnUpdate.
        // The const Player& settings is read only access while the other three component references are writable. 
        world.system<const Player, PlayerRuntime, PlayerFrameInput, Transform>("MovePlayers")
            .kind(flecs::OnUpdate)
            .write<SpringArmRuntime>()      // Aim is supplied to another entity's runtime component.
            .each([](flecs::entity playerEntity, const Player& settings, 
                     PlayerRuntime& state, PlayerFrameInput& input, Transform& body)
            {
                // Resolve the player's arm and calculate proposed body/view orientations.
                // Yaw belongs to the body; pitch belongs to the camera view.
                
                const PlayerFrameInput frame = input;   // Copies this frame’s axes into a local value.
                input = {};                          // Consume even when inactive or validation fails.
                if (!state.active) return;
                
                // Reads the frame time Flecs received through world.progress(deltaSeconds).
                const float dt = playerEntity.world().delta_time(); 
                if (!std::isfinite(dt) || dt < 0.0f || !ValidSettings(settings) ||
                    !AcornMath::IsFinite(frame.movement) ||
                    !std::isfinite(frame.look.x) || !std::isfinite(frame.look.y))
                {
                    return;
                }
                // Skips this player if the arm is gone or lacks SpringArmRuntime.
                const flecs::entity arm = playerEntity.target<PlayerArm>(); 
                if (!arm.is_alive() || !arm.has<SpringArmRuntime>()) return; 
                
                
                // Rotate horizontal movement by body orientation, add world-vertical
                // movement, and limit diagonal input to unit length.
                const float yaw = 
                    (settings.lookControls.bInvertHorizontal ? -1.0f : 1.0f)
                    * frame.look.x * settings.lookSpeed * dt;
                const float pitch = 
                    (settings.lookControls.bInvertVertical ? -1.0f : 1.0f)
                    * frame.look.y * settings.lookSpeed * dt;
                if (!std::isfinite(yaw) || !std::isfinite(pitch)) return;           // finite check prevents invalid angles reaching rotation math.
                
                glm::quat bodyOrientation = body.GetOrientation();
                AcornMath::YawLocal(bodyOrientation, yaw);
                // Adds the look change to the stored camera pitch and clamps it to ±89°. Pitch stays separate from body orientation.
                const float nextPitch = glm::clamp(state.viewPitchDegrees + pitch, -89.0f, 89.0f);
                if (!std::isfinite(nextPitch)) return;
                
                const glm::quat viewOrientation = bodyOrientation *
                    glm::angleAxis(glm::radians(nextPitch), glm::vec3{1.0f, 0.0f, 0.0f});
                const SpringArmRuntime* oldArmState = arm.try_get<SpringArmRuntime>();
                if (!oldArmState) return;
                SpringArmRuntime nextArmState = *oldArmState;
                nextArmState.aimOrientationWorld = viewOrientation;
                
                
                // Commit only after calculations pass validation. Notify Flecs when the
                // body pose changes, then supply the view orientation to the arm.
                glm::vec3 local{frame.movement.x, 0.0f, -frame.movement.z};         // local converts input to the engine’s +X right and -Z forward convention, its Y is zero.
                glm::vec3 displacement = 
                    bodyOrientation * local +                                       // bodyOrientation * local rotates horizontal movement with the body. 
                    glm::vec3{0.0f, frame.movement.y, 0.0f};                    // The added vector applies Q/E vertical movement along world Y.
                const float squared = glm::dot(displacement, displacement);
                if (!std::isfinite(squared)) return;
                
                if (squared > 1.0f)
                {
                    displacement /= std::sqrt(squared);
                }
                const glm::vec3 nextPosition = body.GetPosition() + displacement * settings.moveSpeed * dt;
                if (!AcornMath::IsFinite(nextPosition)) return;
                
                
                const bool bodyChanged = yaw != 0.0f || nextPosition != body.GetPosition();
                if (bodyChanged)
                {
                    body.SetOrientation(bodyOrientation);
                    body.SetPosition(nextPosition);
                    playerEntity.modified<Transform>(); // Notify body-pose observers.
                }
                state.viewPitchDegrees = nextPitch;
                arm.set<SpringArmRuntime>(nextArmState);
                // The model entity, once implemented, will follow this body pose
                // through its own composition/transform rule after movement.
            }); 
    }
    
    
}
