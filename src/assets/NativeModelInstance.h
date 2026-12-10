#pragma once

// Project headers 
#include "NativeModelAsset.h"

// Standard libraries 
#include <optional>
#include <string>
#include <vector>


namespace AcornData
{
    
    // One authored placement. The sibling entity Transform is its whole-model pose.
    // The Native prefix distinguishes the active route from retained historical
    // ModelInstance source; revisit it when that source is retired.
    struct NativeModelInstance
    {
        struct NodeOverride
        {
            std::uint64_t nodeId = 0;
            ECS::Transform pose{};
        };
        
        struct MaterialOverride
        {
            std::uint64_t slotId = 0;
            MaterialAssetId material{};
        };
        
        ModelAssetId asset{};
        bool visible = true;
        bool lightingRequested = false;
        // Empty, or one optional authored replacement per asset node.
        std::vector<NodeOverride> nodeOverrides;
        std::vector<MaterialOverride> materialOverrides;

        [[nodiscard]] bool ValidateAgainst(const NativeModelAsset& definition,
            std::string& error) const;
        
        // Call after ValidateAgainst; converts stable IDs to temporary positions.
        [[nodiscard]] std::vector<std::optional<ECS::Transform>> OrderedNodeOverrides(
            const NativeModelAsset& definition) const;
    };
    
    
}
