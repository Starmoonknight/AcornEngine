#pragma once

// Project headers
#include "AcornData.h"
#include "AcornMath.h"
#include "ecs/Transform.h"
#include "Material.h"

// Standard libraries 
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Third-party libraries
#include <flecs.h>
#include <glm/mat4x4.hpp> 



namespace AcornData
{
    
    struct GpuModel;
    
    
    
    struct ModelEntityId
    {
        // Session-only Flecs entity containing the old ModelAsset component.
        // Zero means no entity. Never write this ID into a native asset file.
        flecs::entity_t value = 0;
    };
    
    
    
    struct MaterialSlot
    {
        std::string name;
        MaterialEntityId material;
    };
    
    
    
    struct ModelPart
    {
        std::size_t meshIndex = 0;          // Selects an entry in the referenced GpuModel::meshes.
        std::size_t materialSlotIndex = 0;  // Selects an entry in the asset's material slots.
    };


    // Note: If two pieces must move independently, give them separate nodes.
    struct ModelNode
    {
        std::string name;
        std::optional<std::size_t> parentIndex; // Selects another node in this same asset. No parent means the node is a root.
        EulerTransform localTransform{};        // Places the node relative to its parent.
        std::vector<ModelPart> parts;           // Contains the geometry/material assignments drawn at that node.
    };
    
    
    
    // Upgrading this, or making an editor asset and a game asset seperate things? 
    struct ModelAsset
    {
        /*
        explicit ModelAsset(flecs::entity entity)
            : entity_(entity),
              transform_(entity)
        {            
        }
        
        flecs::entity Entity() const
        {
            return entity_;
        }
        
        ModelAssetId EntityId() const
        {
            return ModelAssetId{entity_.id()}; 
        }

        ECS::Transform& Pose()
        {
            return *transform_.get();
        }
        */
        
        std::string name = "Unnamed"; 
        
        // Borrowed from ModelCache.
        const GpuModel* geometry = nullptr;

        EulerTransform assetTransform{};            // remove this? but how?
        std::vector<MaterialSlot> materialSlots;
        std::vector<ModelNode> nodes;

        // Un-assigned means use the normal part assignments.
        MaterialEntityId wholeMaterialOverride{};
        
        // Check structural references before rendering:
        // geometry exists, nodes exist, parents precede children,
        // and every part refers to a valid mesh and material slot.
        //
        // Returns false with an explanation in error.
        // Does not check whether referenced material entities are alive,
        // and cannot detect a dangling geometry pointer.
        bool Validate(std::string& error) const;

        // Calculate one world-space drawing matrix for every node, output[i] corresponds to nodes[i].
        // instanceWorld already combines entity placement and model-local placement.
        // This function then applies the shared asset adjustment and node hierarchy.
        //
        // localOverrides must be empty or contain one entry per node.
        // Each populated override replaces that node's default local transform.
        // Parents must precede children.
        void BuildNodeMatrices(
            const glm::mat4& instanceWorld,
            std::span<const std::optional<EulerTransform>> localOverrides,
            std::vector<glm::mat4>& output) const;
        
        /*
    private:
        flecs::entity entity_;
        flecs::ref<ECS::Transform> transform_;        // Replace the use of assetTransform      // Adjustment to the complete asset
        */
    };
    
    
}


// Example of how maybe it could be done? But not sure if splitting it even more is not just stupid, 
// trying to not end up with a hundred different pieces and scripts to make one thing
/*
namespace ECS
{
    struct ModelAssetId
    {
        // Flecs entity containing ModelAsset.
        // Zero means no model asset is assigned.
        flecs::entity_t value = 0;
    };
    
    
    struct Mesh
    {
        explicit Mesh(flecs::entity entity)
            : entity_(entity),
              transform_(entity)
        {            
        }
        
        flecs::entity Entity() const
        {
            return entity_;
        }
        
        ModelAssetId EntityId() const
        {
            return ModelAssetId{entity_.id()}; 
        }

        ECS::Transform& Pose()
        {
            return *transform_.get();
        }
        
        
    private:
        flecs::entity entity_;
        flecs::ref<ECS::Transform> transform_;  // make the transform component be the EulerTransform assetTransform{} somehow? 
    };
    
}
*/



namespace Assets
{
    // Build an editable model definition around already-uploaded geometry.
    // Creates one identity root and one identity child per GPU mesh.
    // Each child draws its mesh using the same default material slot.
    //
    // "Flat" means every mesh node has the root as its direct parent.
    // This preserves the existing flat renderer's placement; it does not
    // recover hierarchy or material assignments from the original file.
    //
    // Useful until richer importing supplies the hierarchy.
    //
    // IMPORTANT: Borrows geometry, its owner must outlive the returned asset! 
    AcornData::ModelAsset MakeFlatModelAsset(
        const AcornData::GpuModel& geometry,
        std::string name,
        AcornData::MaterialEntityId defaultMaterial);
    
    
}


