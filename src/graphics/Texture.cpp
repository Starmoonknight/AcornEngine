#include "Texture.h"

// Standard library
#include <iostream>

// Third-party libraries
#include <glad/glad.h>
#include "stb_image.h"



namespace Assets
{
    
    
    namespace
    {
        GLint Wrap(AcornData::TextureWrap value)
        {
            switch (value)
            {
            case AcornData::TextureWrap::Repeat: return GL_REPEAT;
            case AcornData::TextureWrap::MirroredRepeat: return GL_MIRRORED_REPEAT;
            case AcornData::TextureWrap::ClampToEdge: return GL_CLAMP_TO_EDGE;
            }
            return GL_REPEAT;
        }
        GLint MinFilter(AcornData::TextureMinFilter value)
        {
            switch (value)
            {
            case AcornData::TextureMinFilter::Nearest: return GL_NEAREST;
            case AcornData::TextureMinFilter::Linear: return GL_LINEAR;
            case AcornData::TextureMinFilter::NearestMipmapNearest: return GL_NEAREST_MIPMAP_NEAREST;
            case AcornData::TextureMinFilter::LinearMipmapNearest: return GL_LINEAR_MIPMAP_NEAREST;
            case AcornData::TextureMinFilter::NearestMipmapLinear: return GL_NEAREST_MIPMAP_LINEAR;
            case AcornData::TextureMinFilter::LinearMipmapLinear: return GL_LINEAR_MIPMAP_LINEAR;
            }
            return GL_LINEAR_MIPMAP_LINEAR;
        }
    }
    
    
    GLuint LoadTexture2D(const char* filePath)
    { return LoadTexture2D(filePath, AcornData::TextureImportSettings{}); }
    
    GLuint LoadTexture2D(const char* filePath, const AcornData::TextureImportSettings& settings)
    {
        std::string error;
        if (!settings.Validate(error)) return 0;
        
        stbi_set_flip_vertically_on_load(settings.flipVertically);
        int width = 0;
        int height = 0;
        int channelsInFile = 0;
            
        // Return four bytes per pixel (RGBA), regardless of the file's channels.  Should work with both .jpg and .png 
        unsigned char *pixels = stbi_load(filePath, &width, &height, &channelsInFile, STBI_rgb_alpha);  
            
        if (!pixels)
        {
            std::cerr << "Failed to load texture: " << filePath << '\n';
            return 0;
        }
            
        GLuint textureID = 0;
        glGenTextures(1, &textureID);  
        glBindTexture(GL_TEXTURE_2D, textureID);
            
        // set the texture wrapping/filtering options (on the currently bound texture object)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, Wrap(settings.wrapS));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, Wrap(settings.wrapT));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, MinFilter(settings.minFilter));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
            settings.magFilter == AcornData::TextureMagFilter::Nearest ? GL_NEAREST : GL_LINEAR);
            
        // load and generate the texture
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        if (settings.generateMipmaps) glGenerateMipmap(GL_TEXTURE_2D);
            
        // releases the CPU-side pixel array returned by stbi_load() after glTexImage2D() has consumed the pixels for the OpenGL texture
        stbi_image_free(pixels);

        return textureID;
    }

    
}
