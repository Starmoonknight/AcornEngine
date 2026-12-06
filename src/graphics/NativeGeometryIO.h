#pragma once

#include "AssetIds.h"
#include "CpuMeshData.h"
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>



// NOTE:    This binary payload is currently a fixed-order format


namespace Assets
{
    
    // Internal binary payload, paired with a readable .acmodel definition.
    [[nodiscard]] bool SaveNativeGeometry(const std::filesystem::path& path,
        AcornData::ModelAssetId id, std::uint64_t revision,
        const std::vector<AcornData::CpuMeshData>& meshes, std::string& error);
    
    [[nodiscard]] std::optional<std::vector<AcornData::CpuMeshData>> LoadNativeGeometry(
        const std::filesystem::path& path, AcornData::ModelAssetId expectedId,
        std::uint64_t expectedRevision, std::string& error);
    
}
