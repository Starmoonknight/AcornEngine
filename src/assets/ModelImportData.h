#pragma once

// Project headers
#include "CpuMeshData.h"

// Standard libraries 
#include <cstddef>
#include <optional>
#include <string>
#include <vector>


namespace AcornData
{

    enum class MeshMergeMode { KeepParts, MergeCompatible, TrySinglePart };
    
    struct ModelImportSettings
    {
        bool flipUVs = false;
        MeshMergeMode mergeMode = MeshMergeMode::KeepParts;
        
        bool operator==(const ModelImportSettings& other) const = default;
    };
    
    struct ModelImportRecipe
    {
        std::string sourcePath;
        ModelImportSettings settings{};
    };
    
    
    
    // Temporary, CPU-only result of importing a source model. No GL objects or
    // Flecs entities. Conversion into NativeModelAsset is a separate operation.
    struct ModelImportData
    {
        std::vector<CpuMeshData> meshes;
        // Original Assimp mesh index -> compacted meshes index. Empty for the
        // custom OBJ importer, whose output is already sequential.
        std::vector<std::optional<std::size_t>> sourceMeshToImported;
        std::string sourcePath;
        ModelImportSettings settings{};

        [[nodiscard]] bool Validate(std::string& error) const;
    };
}


namespace Assets
{
    
    // Merge already imported CPU meshes. Kept public so callers can verify or
    // transform importer output without touching the source file again.
    [[nodiscard]] bool MergeImportedMeshes(AcornData::ModelImportData& data, std::string& error);
    
    // First milestone: flat OBJ parts. The original source is required only
    // during import or an explicit reimport, never for native asset loading.
    [[nodiscard]] std::optional<AcornData::ModelImportData> ImportFlatObj(
        const char* path, AcornData::ModelImportSettings settings, std::string& error);
    
    
    // Historical callers use the unmerged mode.
    [[nodiscard]] std::optional<AcornData::ModelImportData> ImportFlatObj(
        const char* path, bool flipUVs, std::string& error);
    
}
