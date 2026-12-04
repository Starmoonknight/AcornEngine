#pragma once


// Third-party libraries
#include <glm/glm.hpp>




enum class ECameraMovementMode
{
    Follow, 
    Orbit, 
    FixedPosition,
};


/*
// NOTE LATER:    
//          In the Update function the camera uses glm::vec3{0.0f, 1.0f, 0.0f} to make the up direction,
//          look into an engine config global variable to define the up, or a per object: 
//                  "what is the current up direction they are experiencing"
//          Since I want to look into gravity flipping area of effects later with the physics 
//
//
// FUTURE: Gravity-aware camera up.
//
// WorldPoint aiming currently uses fixed world +Y as its up reference.
// For gravity zones, curved worlds, or changing gravity, allow the
// controller to supply a preferred world-space up direction instead.
//
// A global default is useful, but different objects may experience
// different gravity directions at the same time.
//
// Opposite the local gravity direction is one possible preferred up.
// Define a fallback when gravity is zero or its direction is undefined.
//
// Camera up is a presentation choice: it may follow gravity immediately,
// blend toward it, or remain stable during a transition.
//
// Also handle aiming parallel to the preferred up direction, where
// look-at cannot determine a unique camera roll.
//
// Supplying this up reference does not itself implement gravity,
// character alignment, or spatial parenting.
//
//      Possible future API:
//          bool SetAimUpWorld(const glm::vec3& preferredUp);
//
*/
enum class ECameraAimMode
{
    AlongArm,           // Use the orientation that places the arm endpoint.
    AtAnchor,           // Look from the resulting camera position toward the arm anchor.
    WorldOrientation,   // Use an orientation supplied by other code.
    WorldPoint,         // Look toward a separately supplied world position.
};


enum class ECameraOrbitDrive
{
    Automatic,
    SuppliedOrientation,
};


// Selects which target rotation moves the arm's mounting offset. This is
// independent of the rotation used to orient the arm and aim the camera.
enum class ECameraMountRotation
{
    FullTarget,         // The mount follows every roll, pitch, and turn.
    InheritedTarget,    // The mount uses the selected inheritance channels.
};


enum class ECameraInheritanceMode
{
    SelectEulerChannels, // Existing pitch/yaw/roll switches; limited near singular poses.
    StableHorizon,       // Follows facing and pitch while keeping roll level to +Y.
};



struct CameraSettings
{
    bool bInheritTargetRotation = true;
    ECameraInheritanceMode inheritanceMode = ECameraInheritanceMode::SelectEulerChannels;
    bool bInheritPitch = true;
    bool bInheritYaw = true;
    bool bInheritRoll = true;
    ECameraMountRotation mountRotation = ECameraMountRotation::FullTarget;
    
    ECameraMovementMode movementMode = ECameraMovementMode::Follow;
    ECameraAimMode aimMode = ECameraAimMode::AlongArm;
    ECameraOrbitDrive orbitDrive = ECameraOrbitDrive::Automatic; 
    
    float orbitDegreesPerSecond = 20.0f;
};


struct CameraLag
{
    bool enableCameraLag = false;
    bool enableCameraRotationLag = false;
    
    // Higher values follow faster.
    // This implementation defines zero as immediate following.
    float cameraLagSpeed = 5.0f;
    float cameraRotationLagSpeed = 10.0f;
    
    // Maximum positional separation between desired and smoothed anchor.
    // Zero means no maximum.
    float cameraLagMaxDistance = 0.0f; 
};

