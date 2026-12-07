#include "NativeModelInstance.h"

// Standard libraries 
#include <cmath>
#include <unordered_set>



namespace AcornData
{
    
    
    bool NativeModelInstance::ValidateAgainst(const NativeModelAsset& definition, std::string& error) const
    {
        error.clear();
        
        if (!asset.value.IsAssigned() || asset.value != definition.id.value)
        { error = "Placed model references a different or unassigned asset."; return false; }
        
        std::unordered_set<std::uint64_t> nodeIds;
        for (const auto& node : definition.nodes) nodeIds.insert(node.nodeId);
        std::unordered_set<std::uint64_t> overriddenNodes;
        
        for (const auto& overrideValue : nodeOverrides)
        {
            if (overrideValue.nodeId == 0 || !nodeIds.contains(overrideValue.nodeId)
                || !overriddenNodes.insert(overrideValue.nodeId).second)
            { error = "Unknown or duplicate node override ID."; return false; }
            
            const auto& position = overrideValue.pose.GetPosition();
            const auto& scale = overrideValue.pose.GetScale();
            const auto& orientation = overrideValue.pose.GetOrientation();
            const float length2 = glm::dot(orientation, orientation);
            
            if (!std::isfinite(position.x) || !std::isfinite(position.y)
                || !std::isfinite(position.z) || !std::isfinite(scale.x)
                || !std::isfinite(scale.y) || !std::isfinite(scale.z)
                || scale.x == 0 || scale.y == 0 || scale.z == 0
                || !std::isfinite(length2) || std::abs(length2 - 1.0f) >= 1.0e-3f)
            { error = "Invalid authored node override transform."; return false; }
        }
        
        std::unordered_set<std::uint64_t> slots;
        for (const auto& slot : definition.materialSlots) slots.insert(slot.slotId);
        std::unordered_set<std::uint64_t> overridden;
        for (const auto& overrideValue : materialOverrides)
        {
            if (!overrideValue.material.value.IsAssigned()
                || !slots.contains(overrideValue.slotId)
                || !overridden.insert(overrideValue.slotId).second)
            { error = "Unknown or duplicate material override slot."; return false; }
        }
        return true;
    }

    std::vector<std::optional<ECS::Transform>> NativeModelInstance::OrderedNodeOverrides(
        const NativeModelAsset& definition) const
    {
        std::vector<std::optional<ECS::Transform>> ordered(definition.nodes.size());
        for (const auto& overrideValue : nodeOverrides)
        {
            for (std::size_t i = 0; i < definition.nodes.size(); ++i)
            {
                if (definition.nodes[i].nodeId == overrideValue.nodeId)
                { ordered[i] = overrideValue.pose; break; }
            }
        }

        return ordered;
    }
}
