#include "Camera.h"


// Project headers
#include "AcornData.h"
#include "AcornMath.h"

// Standard library
#include <cassert>
#include <cmath>

// Third-party libraries
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>



namespace Rendering
{

    bool CameraData::SetViewport(int x, int y, int width, int height)
    {
        if (width < 0 || height < 0)
            return false;

        viewport = Viewport{x, y, width, height};
        return true;
    }

    bool CameraData::HasValidViewport() const
    {
        return viewport.width > 0 && viewport.height > 0;
    }

    float CameraData::GetAspectRatio() const
    {
        assert(HasValidViewport());
        
        return Rendering::GetAspectRatio(viewport.width, viewport.height); 
    }
    
    glm::mat4 CameraData::GetProjectionMatrix() const
    {
        return BuildProjectionMatrix(projectionSettings, GetAspectRatio());
    }
    


    
    

    glm::mat4 BuildProjectionMatrix(const ProjectionSettings& settings, const float aspectRatio)
    {
        // IN-PROGRESS: Scene-file loading and the future editor inspector must
        // validate projection values before calling this function. These
        // assertions document math preconditions but disappear in release builds
        assert(std::isfinite(aspectRatio) && aspectRatio > 0.0f);
        assert(std::isfinite(settings.nearPlane) && std::isfinite(settings.farPlane));
        assert(settings.nearPlane > 0.0f && settings.farPlane > settings.nearPlane);
        
        switch (settings.projectionType)
        {
            case EProjectionType::PERSPECTIVE:
            {
                assert(std::isfinite(settings.verticalFovDegrees));
                assert(settings.verticalFovDegrees > 0.0f && settings.verticalFovDegrees < 180.0f);
                return glm::perspective(
                    glm::radians(settings.verticalFovDegrees), 
                    aspectRatio, 
                    settings.nearPlane, settings.farPlane);                    
            }            
            
            case EProjectionType::ORTHOGRAPHIC:
            {
                assert(std::isfinite(settings.orthographicHeight) && settings.orthographicHeight > 0.0f);
                const float halfHeight = settings.orthographicHeight * 0.5f;
                const float halfWidth = halfHeight * aspectRatio;
                
                return glm::ortho(
                    -halfWidth, 
                    halfWidth, 
                    -halfHeight,
                    halfHeight,
                    settings.nearPlane,
                    settings.farPlane);                    
            }
        }
        
        assert(false && "Unknown projection type");
        return glm::mat4{1.0f};
    }

    
    
    glm::mat4 Rendering::BuildViewMatrix(
    const glm::vec3& worldPosition,
    const glm::quat& worldOrientation)
    {
        const glm::vec3 forward =
            AcornMath::GetForwardDirection(worldOrientation);

        const glm::vec3 up =
            AcornMath::GetUpDirection(worldOrientation);

        // glm::lookAtRH always builds a right-handed view matrix, glm::lookAtLH would build a left-handed 
        // view matrix, and glm::lookAt(...)	Uses GLM's configured handedness; right-handed by default
        return glm::lookAtRH(
            worldPosition,
            worldPosition + forward,
            up);
    }

    Rendering::CameraMatrices Rendering::BuildCameraMatrices(
        const CameraData& camera,
        const glm::vec3& worldPosition,
        const glm::quat& worldOrientation)
    {
        return CameraMatrices{
            BuildViewMatrix(worldPosition, worldOrientation),
            camera.GetProjectionMatrix()
        };
    }

    
    float GetAspectRatio(int frameBufferWidth, int frameBufferHeight)
    {
        assert(frameBufferWidth > 0 && frameBufferHeight > 0);
        
        float aspectRatio = 
                static_cast<float>(frameBufferWidth) / 
                static_cast<float>(frameBufferHeight);
        
        return aspectRatio;
    }
    
    
}
