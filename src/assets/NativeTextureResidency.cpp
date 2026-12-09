#include "NativeTextureResidency.h"

// Project headers 
#include "graphics/Texture.h"




namespace Assets
{
    
    GLuint NativeTextureResidency::GetOrLoad(AssetService& assets, AcornData::TextureAssetId id, std::string& error)
    {
        error.clear();
        
        if (const auto found = assetImages_.find(id.value); found != assetImages_.end())
            return found->second;
        const auto* asset = assets.LoadTexture(id, error);
        if (!asset) return 0;
        const auto image = LoadTexture2D((projectRoot_ / asset->imagePath).string().c_str(),
            asset->settings);
        if (image == 0) error = "Could not load texture image: " + asset->imagePath;
        assetImages_.emplace(id.value, image);
        
        return image;
    }

    
    void NativeTextureResidency::Clear()
    {
        for (const auto& [id, image] : assetImages_)
            if (image != 0) glDeleteTextures(1, &image);
        assetImages_.clear();
    }
    
}
