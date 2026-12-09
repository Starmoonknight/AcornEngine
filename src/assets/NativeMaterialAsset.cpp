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
        
        if (albedoTexture && !albedoTexture->value.IsAssigned())
        { error = "Albedo texture ID is unassigned."; return false; }
        
        return true;
    }
    
}


