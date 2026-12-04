#pragma once

// Project headers
#include "AcornData.h"
#include "AcornMath.h"

// Standard libraries 
#include <type_traits>

// Third-party libraries
#include <glm/glm.hpp>          // Vectors, matrices, dot and cross products
#include <glm/gtc/quaternion.hpp>   



namespace ECS
{
    
    // Stores a pose(position, orientation and scale) relative to the spatial parent.
    // For a root object, the parent frame is the world.
    //
    // This value does not find a parent or calculate world placement.
    // Hierarchy processing supplies that behavior separately.
    //
    // Local movement/rotation means the object's own rotated axes.
    // Parent movement means the axes of the frame containing this pose.
    struct Transform
    {
        
        // Identity pose: zero position, no rotation, unit scale.
        Transform() = default;
        // Copies position and scale and converts Euler degrees to orientation.
        // The supplied values must use the same parent frame as this pose.
        explicit Transform(const AcornData::EulerTransform& values);
        // Copies position, leaves scale and rotation(orientation) as default 
        // The supplied values must use the same parent frame as this pose.
        explicit Transform(const glm::vec3 position);
        
        // ---- Initializer Factories ----
        
        // Creates a pose from XYZ Euler angles in degrees (AcornMath's X-then-Y-then-Z
        // convention). All values are in the parent's frame (the world for a root object).
        // Scale defaults to 1. Example: FromEuler({0, 1, 0}, {0, 90, 0})
        static Transform FromEuler(
            const glm::vec3& position,
            const glm::vec3& rotationDegrees,
            const glm::vec3& scale = glm::vec3{1.0f});

        // Creates a pose from an orientation quaternion. The quaternion is normalized,
        // so it must be finite and nonzero. All values are in the parent's frame.
        // Scale defaults to 1.
        static Transform FromOrientation(
            const glm::vec3& position,
            const glm::quat& orientation,
            const glm::vec3& scale = glm::vec3{1.0f});

        
        // ---- Info ----
        
        // Returns equivalent Euler values in the same parent frame.
        // Returned angles need not match the original numbers or turn counts.
        AcornData::EulerTransform ToEulerTransform() const;
        
        // Position in parent coordinates (world coordinates for a root object).
        // Read-only view. Change it with SetPosition or the Translate functions.
        const glm::vec3& GetPosition() const;
        
        // Scale along the object's own axes, applied before rotation.
        // Read-only view. Change it with SetScale or ScaleBy.
        const glm::vec3& GetScale() const; 
        
        // Equivalent XYZ Euler angles in degrees, relative to the parent.
        // Intended for inspection, values can jump between equivalent forms.
        // Don't accumulate: SetRotationDegrees(GetRotationDegrees() + delta) in a loop
        // drifts and jumps. Use RotateLocalDegrees / Spatial::RotateWorldDegrees instead.
        glm::vec3 GetRotationDegrees() const;
        
        // Read-only access to the stored object-to-parent orientation.
        const glm::quat& GetOrientation() const;
        
        // Object directions expressed in parent coordinates.
        // Ignore position and scale. Do not include ancestor rotations.
        // Unrotated forward=-Z, right=+X, up=+Y.
        glm::vec3 GetForward() const;
        glm::vec3 GetRight() const;
        glm::vec3 GetUp() const;
        
        // Builds the local (object-to-parent) matrix: scale, then rotation, then position.
        // Not a world matrix: ancestors are not included. Hierarchy processing multiplies
        // the parent's world matrix in separately.
        glm::mat4 ToLocalMatrix() const;
        
        
        // ---- Transform ----
        
        // Replaces the complete stored pose. Performs no space conversion.
        void Set(const AcornData::EulerTransform& values);
        
        // ---- Transform Translation ----

        // Replaces position in parent coordinates.
        // Does not move the parent or convert a world-space position.
        void SetPosition(const glm::vec3& newPosition); 
        
        // Adds displacement along the object's rotated axes.
        // Ignores this object's scale. Parent scale still affects the
        // resulting world movement when the hierarchy is evaluated.
        void TranslateLocal(const glm::vec3& displacement); 
        
        // Positive X=right, positive Y=up, positive Z=backward.
        void TranslateLocalX(float distance);
        void TranslateLocalY(float distance);
        void TranslateLocalZ(float distance);
        
        // Adds displacement expressed directly in parent coordinates.
        // Equivalent to world-axis translation only for a root object.
        void TranslateParent(const glm::vec3& displacement); 
        
        
        
        // ---- Transform Rotation ----
        
        // Replaces object-to-parent orientation using XYZ Euler degrees.
        // Uses AcornMath's X-then-Y-then-Z convention.
        void SetRotationDegrees(const glm::vec3& degrees);
        
        // Normalizes and stores the supplied object-to-parent orientation.
        // Requires a finite, nonzero quaternion with valid squared length.
        void SetOrientation(const glm::quat& orientation);
        
        // Adds an XYZ-composed turn around the object's local axes.
        // Does not move position, orbit around a point, or apply input inversion.
        // One combined turn does not need to equal three sequential axis calls.
        void RotateLocalDegrees(const glm::vec3& changeDegrees);
        
        // Adds a turn around the corresponding current object axis.
        // Uses the same signs as RotateLocalDegrees.
        void RotateLocalX(float angleDegrees);
        void RotateLocalY(float angleDegrees);
        void RotateLocalZ(float angleDegrees);
        
        
        // ---- Transform Scale ----
        
        // Replaces the stored local scale factors.
        void SetScale(const glm::vec3& newScale); 
        
        // Multiplies stored scale component by component.
        // Factor 1 preserves an axis; factor 2 doubles it.
        void ScaleBy(const glm::vec3& factors); 
        
        // Multiplies only the named stored scale factor.
        void ScaleLocalX(float factor);
        void ScaleLocalY(float factor);
        void ScaleLocalZ(float factor);
        
        
    private:
        // Position expressed in parent coordinates.
        glm::vec3 position_{0.0f};
        
        glm::quat orientation_{1.0f, 0.0f, 0.0f, 0.0f};
        
        // Scale along the object's axes before rotation.
        glm::vec3 scale_{1.0f};
        
        
        
    };
    
    
    
    
}


// Must be placed after the closing brace of namespace ECS:
static_assert(std::is_nothrow_move_constructible_v<ECS::Transform>,
              "Transform must stay cheap and safe for flecs to move.");










namespace Spatial
{
    
    
    // WORLD-SPACE OPERATIONS ON PARENT-RELATIVE TRANSFORMS
    //
    // Pass the object's OWN Transform as the value to modify.
    // These functions convert an engine-world request into a change
    // to that object's stored parent-relative pose.
    //
    // Parent information must be current and include all ancestors.
    // These helpers do not find or calculate it themselves.
    //
    // Root object:
    //   Parent world matrix:      glm::mat4{1.0f}
    //   Parent world orientation: glm::quat{1.0f, 0.0f, 0.0f, 0.0f}
    //                             GLM constructor order: w, x, y, z
    //
    // Child object:
    //   Supply its parent's completed world matrix/orientation.
    //   Do not supply the child's world matrix or only the parent's
    //   local transform.
    //
    // These helpers modify the object, not its parent.
    // They do not detach it, rebuild derived world transforms,
    // or send Flecs modification notifications.

    
    
    
    // TranslateWorld:
    // Requires a finite, invertible affine parent world matrix.
    // parentWorld must be the parent's CURRENT complete world matrix,
    // including all ancestors. 
    // For a root object, pass glm::mat4{1.0f}.
    // 
    // Includes parent rotation and scale when converting displacement.
    // The current implementation assumes this requirement is satisfied;
    // it does not check for a singular matrix.
    void TranslateWorld(
        ECS::Transform& child,
        const glm::mat4& parentWorld,
        const glm::vec3& worldDisplacement);
    
    
    
    
    // RotateWorldDegrees:
    // Requires a unit parent world orientation.
    // parentWorldOrientation must be the parent's CURRENT world rotation,
    // including ancestor rotations, represented by a unit quaternion.
    // For a root, pass glm::quat{1.0f, 0.0f, 0.0f, 0.0f}.
    //
    // For an exact rotation of the resulting geometry, assumes ancestors
    // have no scale distortion: rotation-only or positive uniform scales.
    // Non-uniform scale/shear needs a separately defined policy.
    // Rotates orientation in place, does not orbit position.
    void RotateWorldDegrees(
        ECS::Transform& child,
        const glm::quat& parentWorldOrientation,
        const glm::vec3& changeDegrees);
    
    
    
}
