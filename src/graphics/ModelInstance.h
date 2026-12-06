#pragma once

// Project headers
#include "AcornData.h"
#include "Material.h"
#include "ModelAsset.h"

// Standard library 
#include <optional>
#include <vector>

// Third-party libraries
#include <glad/glad.h>                          // GLuint,  Keep glad include before GLFW include 
#include <glm/glm.hpp>                          // Vectors, matrices, dot and cross products



namespace AcornData
{
    struct GpuMesh;
    struct GpuModel;
    
    
    struct ModelRenderSettings
    {
        bool visible = true; 
        bool lightingRequested = false; 
        
        
        // ---- Remove settings below after refactor: 
        
        // MIGRATION: scene files and demo builders still fill these appearance values.
        // MakeMaterial copies them into a Material, then DrawModel reads that Material.
        // Changing these fields afterward does not update the stored Material.
        // Remove these fields once file loading and demo builders create materials directly.
        
        // for tinting the whole mesh
        bool overrideColor = false;         // will be removed at material switch, the vertexColorWeight answers both this and tintAlpha 
        
        // When overrideColor is true:
        // 0 = vertex color, 1 = tintColor.
        float tintAlpha = 1.0f;             // in material: vertexColorWeight, but opposite - with vertexColorWeight 1 being no override color   
        
        glm::vec3 tintColor{1.0f};    // in new material: baseColor
        
        // Remembers a requested texture even if loading failed and produced no usable ID.
        bool textureExpected = false;       // currently being copied into Material::textureExpected.
        
        // Strength of the texture color/brightness adjustment.
        float tintTextureAlpha = 0.0f;      // in new material: textureTintStrength
        
    };
    
    
    // One placed use of a shared ModelAsset.
    // Owns placement and local overrides, but not GPU geometry or textures.
    struct ModelInstance
    {
        ModelEntityId asset{};
        
        // Visual placement relative to the parent supplied to DrawModel.
        // Scene rendering supplies the entity's world transform.
        // Local scale and facing corrections do not change the entity's pose.
        EulerTransform transform{};
        
        MaterialEntityId wholeMaterialOverride{};
        
        // Empty, or one optional entry per asset node.
        std::vector<std::optional<EulerTransform>> nodeOverrides;

        ModelRenderSettings renderSettings{}; 
    };
    
}

