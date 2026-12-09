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
    
    // Validate meshes and write the versioned binary .acmesh payload through
    // a temporary file before publishing it.
    [[nodiscard]] bool SaveNativeGeometry(const std::filesystem::path& path,
        AcornData::ModelAssetId id, std::uint64_t revision,
        const std::vector<AcornData::CpuMeshData>& meshes, std::string& error);
    
    // Read .acmesh only if its header matches the expected model ID and
    // revision; enforce size limits and validate the decoded meshes.
    [[nodiscard]] std::optional<std::vector<AcornData::CpuMeshData>> LoadNativeGeometry(
        const std::filesystem::path& path, AcornData::ModelAssetId expectedId,
        std::uint64_t expectedRevision, std::string& error);
    
}
