#pragma once

// Third-party libraries
#include <glm/glm.hpp>          // Vectors, matrices, dot and cross products



namespace AcornData
{
    
    
    // Named input for the model's XYZ Euler rotation convention, measured in degrees.
    // pitch maps to X, yaw to Y, and roll to Z.
    // These names do not change rotation signs or apply camera inversion.
    // For a -Z-forward camera, positive yaw turns left from the unrotated pose.
    struct EulerAnglesDegrees
    {
        float pitch = 0.0f;
        float yaw = 0.0f;
        float roll = 0.0f;
    };   
    
    struct EulerTransform
    {
        glm::vec3 position{0.0f};
        glm::vec3 rotationDegrees{0.0f};
        glm::vec3 scale{1.0f};
    };
    
    
}
