#pragma once

#include <cstdint>




namespace AcornData
{
    
    // Persistent 128-bit asset ID stored as two 64-bit halves because standard C++
    // has std::uint64_t but no standard 128-bit unsigned integer type.
    // Both halves together identify one asset, they do not identify separate files.
    // Independently generated IDs have a very low chance of collision, and the
    // catalogue still checks for duplicates. All zero means unassigned.
    // Native asset files store this ID, while the catalogue maps it to the asset's
    // current path. 
    // It is not a Flecs entity ID or an OpenGL handle.
    struct AssetId
    {
        // high and low are the two halves of one 128-bit asset ID. Each half is a 64-bit unsigned integer.
        
        std::uint64_t high = 0;
        std::uint64_t low = 0;
        [[nodiscard]] bool IsAssigned() const { return high != 0 || low != 0; }
        friend bool operator==(const AssetId&, const AssetId&) = default;
    };

    // Distinct types prevent a material ID from being used as a model ID.
    struct ModelAssetId { AssetId value{}; };
    struct MaterialAssetId { AssetId value{}; };
    struct TextureAssetId { AssetId value{}; }; // Reserved for texture import.
    
    
}

