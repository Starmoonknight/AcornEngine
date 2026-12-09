#include "NativeTextureAsset.h"

// Standard library
#include <filesystem>




namespace
{
    bool ProjectRelativePath(const std::string& value)
    {
        const std::filesystem::path path(value);
        if (path.empty() || path.is_absolute() || path.has_root_name()) return false;
        for (const auto& part : path)
            if (part == "..") return false;
        return true;
    }
}


namespace AcornData
{
    
    bool TextureImportSettings::Validate(std::string& error) const
    {
        error.clear();
        
        if (wrapS < TextureWrap::Repeat || wrapS > TextureWrap::ClampToEdge
            || wrapT < TextureWrap::Repeat || wrapT > TextureWrap::ClampToEdge
            || minFilter < TextureMinFilter::Nearest || minFilter > TextureMinFilter::LinearMipmapLinear
            || magFilter < TextureMagFilter::Nearest || magFilter > TextureMagFilter::Linear)
        { error = "Unknown texture sampling setting."; return false; }
        
        if (!generateMipmaps && minFilter >= TextureMinFilter::NearestMipmapNearest)
        { error = "A mipmap minification filter requires generated mipmaps."; return false; }
        
        return true;
    }
    
    
    bool NativeTextureAsset::Validate(std::string& error) const
    {
        error.clear();
        
        if (!id.value.IsAssigned()) { error = "Texture asset ID is unassigned."; return false; }
        if (!ProjectRelativePath(imagePath))
        { error = "Texture image path must be project-relative."; return false; }
        
        const std::filesystem::path image(imagePath);
        const std::filesystem::path withinContent = image.lexically_relative(
            std::filesystem::path("assets") / "content");
        
        if (withinContent.empty() || withinContent == "." || *withinContent.begin() == "..")
        { error = "Texture image must live in assets/content."; return false; }
        if (reimportSourcePath && !ProjectRelativePath(*reimportSourcePath))
        { error = "Texture reimport source must be project-relative."; return false; }
        
        return settings.Validate(error);
    }
    
}
