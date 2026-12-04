#pragma once


// Third-party libraries
#include <glm/glm.hpp>                          // Vectors, matrices, dot and cross products
#include <glm/gtc/quaternion.hpp>
#include <flecs.h>


namespace AcornData
{
    struct EulerAnglesDegrees;
}





// Note: later doublecheck what namespace is best to have things in, math-helpers, data, etc.
namespace Rendering
{
    struct CameraID
    {
        // Identifies an entity containing CameraData.
        // Resolve using the world that owns that entity.
        // Zero means no camera is assigned.
        // This reference does not own or keep the camera alive.
        flecs::entity_t value = 0;
    };
    
    struct CameraMatrices
    {
        glm::mat4 view;
        glm::mat4 projection;
    };
    
    
    enum class EProjectionType
    {
        PERSPECTIVE,
        ORTHOGRAPHIC,
    };
    
    struct ProjectionSettings
    {
        EProjectionType projectionType = EProjectionType::PERSPECTIVE;
        
        float verticalFovDegrees = 70.0f;
        float orthographicHeight = 10.0f;

        float nearPlane = 0.1f;
        float farPlane = 100.0f;
    };
    
    // Rectangle in framebuffer pixels, not logical window coordinates.
    // The renderer must also apply this rectangle with glViewport.
    struct Viewport
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };
    
    
    // IN-PROGRESS: Move viewport to the Scene/view presentation layer when
    // that layer is refactored. It is runtime framebuffer state, not authored
    // camera data, and must not be saved in a camera asset or scene definition.
    //
    // Projection settings and the current framebuffer viewport, pose lives in
    // ECS::Transform on the camera entity. 
    //
    // Forward=-Z, right=+X, up=+Y before rotation. Keep orientation unit length.
    // Derived directions and matrices are calculated on request, not cached.
    struct CameraData
    {
        ProjectionSettings projectionSettings{}; 
        Viewport viewport{};
        
        // Maybe these but in a different way like a setting or something:
        //glm::vec3 defaultBackgroundColor{};
        //bool enabled = true;    
        
        // Stores the camera's viewport rectangle in framebuffer pixels.
        // Returns false without changing the viewport for a negative size.
        // Zero is allowed when no area is drawable.
        // Changes the rendering rectangle, not spatial placement.
        // Does not call glViewport or change any OpenGL state.
        [[nodiscard]] bool SetViewport(int x, int y, int width, int height);
        
        // Returns true when both viewport width and height are greater than zero.
        // Check this before requesting projection or drawing.
        // Does not validate the projection settings.
        bool HasValidViewport() const;
        // Returns viewport width divided by viewport height.
        // Requires HasValidViewport() to be true.
        // Calculates the ratio from the viewport rather than storing a separate copy.
        // Delegates the calculation to Rendering::GetAspectRatio.
        float GetAspectRatio() const;
        
        // Builds projection using projectionSettings and the viewport's aspect ratio.
        // Requires a valid viewport and valid settings for the selected projection type.
        // Projection depends on projection settings and viewport aspect ratio.
        // Does not change OpenGL state.
        glm::mat4 GetProjectionMatrix() const;
        
    };
    
    
    
    
    
    // Builds perspective or orthographic projection from the supplied settings.
    // Currently follows GLM's configured handedness and depth convention.
    // With default GLM settings: right-handed, with normalized depth from -1 to +1.
    // Requires finite aspectRatio > 0 and finite clipping distances with 0 < near < far.
    // Perspective requires finite vertical FOV strictly between 0 and 180 degrees.
    // Orthographic projection requires finite orthographicHeight > 0.
    // Does not change OpenGL state.
    glm::mat4 BuildProjectionMatrix(const ProjectionSettings& settings, float aspectRatio);
    
    
    // Builds a right-handed world-to-camera view matrix.
    // Requires a completed world-space position and unit orientation.
    // Does not resolve parents. Camera scale is deliberately not applied.
    glm::mat4 BuildViewMatrix(
        const glm::vec3& worldPosition,
        const glm::quat& worldOrientation);

    CameraMatrices BuildCameraMatrices(
        const CameraData& camera,
        const glm::vec3& worldPosition,
        const glm::quat& worldOrientation);
    
    
    // Returns width divided by height as a floating-point aspect ratio.
    // Supply the dimensions of the area being rendered, using the same units.
    // Both dimensions must be greater than zero.
    // For split screen, use the individual viewport dimensions,
    // not the dimensions of the entire framebuffer.
    float GetAspectRatio(int frameBufferWidth, int frameBufferHeight);
    
    
}

