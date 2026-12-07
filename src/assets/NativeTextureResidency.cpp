#include "NativeTextureResidency.h"

#include "graphics/Texture.h"
#include <stb_image.h>




namespace Assets
{
    
    GLuint NativeTextureResidency::GetOrLoad(const std::string& relativePath)
    {
        if (relativePath.empty()) return 0;
        
        if (const auto found = images_.find(relativePath); found != images_.end())
            return found->second;
        
        const auto path = std::filesystem::path(relativePath);
        if (path.is_absolute() || path.has_root_name()) return 0;
        for (const auto& part : path)
        {
            if (part == "..") return 0;
        }
        stbi_set_flip_vertically_on_load(true);
        const GLuint image = LoadTexture2D((root_ / path).string().c_str());
        images_.emplace(relativePath, image); // Also cache a failed load until Clear().
        
        return image;
    }

    void NativeTextureResidency::Clear()
    {
        for (const auto& [path, image] : images_)
        {
            if (image != 0) glDeleteTextures(1, &image);
        }
        images_.clear();
    }
    
}
