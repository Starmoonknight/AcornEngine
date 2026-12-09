#include "NativeModelAsset.h"

// Standard libraries 
#include <cassert>
#include <cmath>
#include <unordered_set>
#include <utility>



namespace
{
    bool ValidPose(const ECS::Transform& pose)
    {
        const auto& p = pose.GetPosition();
        const auto& s = pose.GetScale();
        const auto& q = pose.GetOrientation();
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)
            && std::isfinite(s.x) && std::isfinite(s.y) && std::isfinite(s.z)
            && std::isfinite(q.w) && std::isfinite(q.x) && std::isfinite(q.y)
            && std::isfinite(q.z) && s.x != 0 && s.y != 0 && s.z != 0
            && std::abs(glm::dot(q, q) - 1.0f) < 1.0e-3f;
    }
}




namespace AcornData
{
    bool NativeModelAsset::Validate(std::string& error) const
    {
        error.clear();
        if (!id.value.IsAssigned()) { error = "Model asset ID is unassigned."; return false; }
        if (reimportRecipe && (reimportRecipe->sourcePath.empty()
            || (reimportRecipe->settings.mergeMode != MeshMergeMode::KeepParts
                && reimportRecipe->settings.mergeMode != MeshMergeMode::MergeCompatible
                && reimportRecipe->settings.mergeMode != MeshMergeMode::TrySinglePart)))
        { error = "Unknown reimport merge mode."; return false; }
        
        ModelImportData geometryCheck;
        geometryCheck.meshes = meshes;
        if (!geometryCheck.Validate(error)) return false;
        if (nodes.empty()) { error = "Model has no nodes."; return false; }
        
        const float correctionLengthSquared = 
            glm::dot(orientationCorrection, orientationCorrection);

        if (!std::isfinite(correctionLengthSquared)
            || correctionLengthSquared <= 1.0e-12f)
        {
            error = "Invalid orientation correction.";
            return false;
        }

        if (!ValidPose(defaultInstanceTransform))
        {
            error = "Invalid default instance transform.";
            return false;
        }
        
        std::unordered_set<std::uint64_t> slots;
        for (const auto& slot : materialSlots)
        {
            if (slot.slotId == 0 || !slots.insert(slot.slotId).second)
            {
                error = "Missing or duplicate material slot ID."; 
                return false;
            }
        }
        
        std::unordered_set<std::uint64_t> nodeIds;
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            const auto& node = nodes[i];
            if (node.nodeId == 0 || !nodeIds.insert(node.nodeId).second
                || (node.parentIndex && *node.parentIndex >= i) || !ValidPose(node.localTransform))
            {
                error = "Invalid node ID, parent, or transform.";
                return false;
            }
            for (const auto& part : node.parts)
            {
                if (part.meshIndex >= meshes.size() || !slots.contains(part.materialSlotId))
                {
                    error = "Invalid mesh or material slot reference."; 
                    return false;
                }
            }
        }
        return true;
    }

    
    
    void NativeModelAsset::BuildNodeMatrices(const glm::mat4& instanceWorld,
        std::span<const std::optional<ECS::Transform>> localOverrides, std::vector<glm::mat4>& output) const
    {
        assert(localOverrides.empty() || localOverrides.size() == nodes.size());
        
        output.resize(nodes.size());
        const glm::mat4 root = 
            instanceWorld * glm::mat4_cast(glm::normalize(orientationCorrection));
        
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            const auto& node = nodes[i];
            
            const ECS::Transform& local =  !localOverrides.empty() && localOverrides[i]
                ? *localOverrides[i] : node.localTransform;
            
            const glm::mat4 parent = node.parentIndex ? output[*node.parentIndex] : root;
            output[i] = parent * local.ToLocalMatrix();
        }        
    }
    
    
}





namespace Assets
{
    std::optional<AcornData::NativeModelAsset> MakeFlatNativeModelAsset(AcornData::ModelImportData imported,
        AcornData::ModelAssetId id, std::string name, AcornData::MaterialAssetId defaultMaterial, std::string& error)
    {
        if (!imported.Validate(error)) return std::nullopt;
        
        AcornData::NativeModelAsset asset;
        asset.id = id;
        asset.name = std::move(name);
        if (!imported.sourcePath.empty())
            asset.reimportRecipe = AcornData::ModelImportRecipe{imported.sourcePath, imported.settings};
        
        asset.meshes = std::move(imported.meshes);
        asset.materialSlots.push_back({1, "Default", defaultMaterial});
        asset.nodes.push_back({1, "Root", std::nullopt, {}, {}});
        
        if (imported.settings.mergeMode != AcornData::MeshMergeMode::KeepParts)
        {
            for (std::size_t i = 0; i < asset.meshes.size(); ++i)
                asset.nodes.front().parts.push_back({i, 1});
        }
        else for (std::size_t i = 0; i < asset.meshes.size(); ++i)
        {
            AcornData::NativeModelNode node;
            node.nodeId = static_cast<std::uint64_t>(i) + 2;
            node.name = "Mesh " + std::to_string(i);
            node.parentIndex = 0;
            node.parts.push_back({i, 1});
            asset.nodes.push_back(std::move(node));          
        }
        
        if (!asset.Validate(error)) return std::nullopt;
        return asset;
    }
}

