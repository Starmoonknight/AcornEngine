#pragma once

// Project headers 
#include "AssetService.h"

// Standard library
#include <filesystem>
#include <unordered_map>

// Third-party libraries
#include <glad/glad.h>




namespace Assets
{
    // Session-only GL images for native materials that still reference source images.
    // Create, use, and destroy while an OpenGL context is current.
    class NativeTextureResidency
    {
    public:
        explicit NativeTextureResidency(std::filesystem::path contentRoot)
            : projectRoot_(std::move(contentRoot)) {}
        
        ~NativeTextureResidency() { Clear(); }
        NativeTextureResidency(const NativeTextureResidency&) = delete;
        NativeTextureResidency& operator=(const NativeTextureResidency&) = delete;
        
        [[nodiscard]] GLuint GetOrLoad(AssetService& assets,
            AcornData::TextureAssetId id, std::string& error);
        
        void Clear();
        
    private:
        std::filesystem::path projectRoot_;
        std::unordered_map<AcornData::AssetId, GLuint, AssetIdHash> assetImages_;
    };
}