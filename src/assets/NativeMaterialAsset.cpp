#include "NativeMaterialAsset.h"

// Standard libraries 
#include <cmath>
#include <filesystem>



namespace AcornData
{

    bool NativeMaterialAsset::Validate(std::string& error) const
    {
        error.clear();
        if (!id.value.IsAssigned()) { error = "Material asset ID is unassigned."; return false; }
        
        if (!std::isfinite(baseColor.x) || !std::isfinite(baseColor.y) || !std::isfinite(baseColor.z)
            || !std::isfinite(vertexColorWeight) || vertexColorWeight < 0 || vertexColorWeight > 1
            || !std::isfinite(textureTintStrength) || textureTintStrength < 0)
        {
            error = "Invalid material values."; return false;
        }
        
        if (diffuseImagePath)
        {
            const std::filesystem::path image(*diffuseImagePath);
            if (image.empty() || image.is_absolute() || image.has_root_name())
            { error = "Diffuse image path must be project-relative."; return false; }
            
            for (const auto& part : image)
            {
                if (part == "..")
                { error = "Diffuse image path cannot leave content project root."; return false; }
            }
        }
        return true;
    }
    
}


