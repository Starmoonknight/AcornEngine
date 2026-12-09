#pragma once

// Project headers
#include "AssetIds.h"

// Standard library
#include <optional>
#include <string>






namespace AcornData
{
    
    enum class TextureWrap { Repeat, MirroredRepeat, ClampToEdge };
    enum class TextureMinFilter 
    { 
        Nearest, 
        Linear, 
        NearestMipmapNearest,
        LinearMipmapNearest, 
        NearestMipmapLinear, 
        LinearMipmapLinear 
    };
    enum class TextureMagFilter { Nearest, Linear };

    struct TextureImportSettings
    {
        TextureWrap wrapS = TextureWrap::Repeat;
        TextureWrap wrapT = TextureWrap::Repeat;
        TextureMinFilter minFilter = TextureMinFilter::LinearMipmapLinear;
        TextureMagFilter magFilter = TextureMagFilter::Linear;
        bool generateMipmaps = true;
        bool flipVertically = true;
        
        // NOTE TO SELF:
        //      The current upload uses RGBA8. Color-space choices belong to a later
        //      material-channel design. Remember to not silently treat data maps as sRGB ! 
        [[nodiscard]] bool Validate(std::string& error) const;
    };
    
    struct NativeTextureAsset
    {
        TextureAssetId id{};
        std::string name;
        // Project-relative image owned by assets/content, never a GL handle.
        std::string imagePath;
        // Optional provenance for explicit future reimport, runtime never opens it.
        std::optional<std::string> reimportSourcePath;
        TextureImportSettings settings{};
        
        [[nodiscard]] bool Validate(std::string& error) const;
    };
    
}
