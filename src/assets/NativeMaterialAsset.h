#pragma once

// Project headers
#include "AssetIds.h"

// Standard libraries 
#include <optional>
#include <string>

// Third-party libraries 
#include <glm/vec3.hpp>




namespace AcornData
{
    // Persistent renderer settings. Texture import is a later milestone, so
    // the optional image path is an explicit external dependency for now.
    struct NativeMaterialAsset
    {
        MaterialAssetId id{};
        std::string name;
        glm::vec3 baseColor{1.0f};
        float vertexColorWeight = 0.0f;
        float textureTintStrength = 0.0f;
        
        // External image path relative to the project root (until native textures exist).
        std::optional<std::string> diffuseImagePath;
        
        [[nodiscard]] bool Validate(std::string& error) const;
    };
    
}
