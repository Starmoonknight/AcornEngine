#pragma once

// Project headers
#include "AssetIds.h"
#include "CpuMeshData.h"
#include "ModelImportData.h"
#include "ecs/Transform.h"

// Standard libraries 
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Third-party libraries 
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>



namespace AcornData 
{
    struct NativeMaterialSlot
    {
        // Stable within this model across reimport. Never use array position as
        // the persistent identity of an instance's material override.
        std::uint64_t slotId = 0;
        std::string name;
        MaterialAssetId defaultMaterial{};
    };
    
    struct NativeModelPart
    {
        std::size_t meshIndex = 0;
        std::uint64_t materialSlotId = 0;
    };

    struct NativeModelNode
    {
        // Stable within this model; scene overrides refer to this ID, not array order.
        std::uint64_t nodeId = 0;
        std::string name;
        std::optional<std::size_t> parentIndex;
        ECS::Transform localTransform{};
        std::vector<NativeModelPart> parts;
    };
    
    

    // Shared, CPU-resident definition to be stored in an Acorn model file.
    // It owns processed geometry and never contains a Flecs entity or GL handle.
    struct NativeModelAsset
    {
        ModelAssetId id{};
        std::string name;
        // Optional reimport recipe. Native loading never opens this path.
        std::optional<std::string> reimportSourcePath;
        bool reimportFlipUVs = false;
        std::vector<CpuMeshData> meshes;
        std::vector<NativeMaterialSlot> materialSlots;
        std::vector<NativeModelNode> nodes;
        
        // Shared asset correction. Fixes the imported model's facing direction.
        // Does not appear as rotation on a placed entity.
        glm::quat orientationCorrection{1.0f, 0.0f, 0.0f, 0.0f};

        // Initial entity pose show in editor, copied when a new instance is placed.
        // Existing instances retain their own Transform when this changes.
        ECS::Transform defaultInstanceTransform{};
        
        [[nodiscard]] bool Validate(std::string& error) const;
        
        // instanceWorld * orientationCorrection * accumulated node-local transforms.
        // defaultInstanceTransform is copied into a new entity at placement time,
        // then included in instanceWorld; it is not multiplied here again.
        // Override entries replace node defaults, they are authored values.
        void BuildNodeMatrices(
            const glm::mat4& instanceWorld,
            std::span<const std::optional<ECS::Transform>> localOverrides,
            std::vector<glm::mat4>& output) const;        
    };
    
    
    
    
    
}





namespace Assets
{
    // Creates the GPU-independent flat definition. Caller supplies a newly
    // generated persistent ID; conversion itself does not mint identities.
    [[nodiscard]] std::optional<AcornData::NativeModelAsset> MakeFlatNativeModelAsset(
        AcornData::ModelImportData imported,
        AcornData::ModelAssetId id,
        std::string name,
        AcornData::MaterialAssetId defaultMaterial,
        std::string& error);
}
