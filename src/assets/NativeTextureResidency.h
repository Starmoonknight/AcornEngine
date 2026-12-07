#pragma once

// Standard library
#include <filesystem>
#include <string>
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
            : root_(std::move(contentRoot)) {}
        
        ~NativeTextureResidency() { Clear(); }
        NativeTextureResidency(const NativeTextureResidency&) = delete;
        NativeTextureResidency& operator=(const NativeTextureResidency&) = delete;
        
        [[nodiscard]] GLuint GetOrLoad(const std::string& relativePath);
        
        void Clear();
        
    private:
        std::filesystem::path root_;
        std::unordered_map<std::string, GLuint> images_;
    };
}