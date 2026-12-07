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
    // Temporary, CPU-only result of importing a source model. No GL objects or
    // Flecs entities. Conversion into NativeModelAsset is a separate operation.
    struct ModelImportData
    {
        std::vector<CpuMeshData> meshes;
        // Original Assimp mesh index -> compacted meshes index. Empty for the
        // custom OBJ importer, whose output is already sequential.
        std::vector<std::optional<std::size_t>> sourceMeshToImported;
        std::string sourcePath;
        bool flipUVs = false;

        [[nodiscard]] bool Validate(std::string& error) const;
    };
}


namespace Assets
{
    // First milestone: flat OBJ parts. The original source is required only
    // during import or an explicit reimport, never for native asset loading.
    [[nodiscard]] std::optional<AcornData::ModelImportData> ImportFlatObj(
        const char* path, bool flipUVs, std::string& error);
}
