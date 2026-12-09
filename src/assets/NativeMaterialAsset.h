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
    
    // Persistent renderer settings. The shader currently samples one color image.
    struct NativeMaterialAsset
    {
        MaterialAssetId id{};
        std::string name;
        
        // Constant material color, distinct from colors stored per mesh vertex.
        // The current shader blends it with vertex colors and can use it to
        // tint the diffuse image; this is not yet a PBR albedo contract.
        glm::vec3 baseColor{1.0f};
        float vertexColorWeight = 0.0f;
        float textureTintStrength = 0.0f;
        
        std::optional<TextureAssetId> albedoTexture;
        
        // Planned material channels: albedo/base color, metallic, roughness,
        // normal or bump, opacity, and later emissive. Each channel's scalar,
        // texture, and combination rules must be defined with its shader use.
        // See docs/project/MATERIALS_AND_TEXTURES.md before adding fields.
        [[nodiscard]] bool Validate(std::string& error) const;
    };
    
}
