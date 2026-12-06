#pragma once

// Project headers
#include "Texture.h"

// Third-party libraries
#include <glm/vec3.hpp>
#include <flecs.h> 




namespace AcornData
{
    
    struct MaterialEntityId
    {
        // Session-only Flecs entity containing Material. Zero means none.
        // A persistent material reference will use MaterialAssetId.
        flecs::entity_t value = 0;
    };
    
    
    // Surface settings used by the basic renderer.
    // Blends vertex color with baseColor. Without vertex colors, uses baseColor.
    // If a texture is present, textureTintStrength controls the existing shader's
    // color/brightness adjustment; zero leaves the sampled texture color unchanged.
    // Lighting is applied separately when requested and normals are available.
    //
    // References a shared texture; does not own or delete its GPU image
    struct Material
    {
        glm::vec3 baseColor{1.0f};
        TextureEntityId diffuseTexture{};
        
        // 0 = material color, 1 = vertex color.
        // Renderer falls back to material color when vertex colors are absent.
        float vertexColorWeight = 0.0f;
        
        // Strength of the existing texture brightness/color adjustment.
        // Zero preserves sampled texture RGB.
        float textureTintStrength = 0.0f;
        
        // MIGRATION: preserve an explicitly requested but missing texture.
        // Do not remove until texture loading retains failure information
        // independently of "no texture requested".
        bool textureExpected = false;
    };
    
}



        
        
        //TextureId specularTexture{};
        //TextureId normalTexture{};
        //TextureId heightTexture{};
        




//  NOTE: 
//          Look into making a shared material that can be put on instances 
//
// Current: 
// Multiple instances can reference the same MaterialId.
// Scene::AddObject creates private materials to preserve
// independent per-placement appearance.