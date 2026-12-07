#pragma once

// Project headers
#include "NativeModelAsset.h"
#include "NativeMaterialAsset.h"

// Standard libraries 
#include <filesystem>
#include <optional>
#include <string>




namespace Assets
{
    
    enum class NativeAssetKind { Model, Material };
    
    struct NativeAssetHeader
    {
        NativeAssetKind kind;
        AcornData::AssetId id;
        std::uint32_t version;
        std::string name;
        std::uint64_t geometryRevision = 0; // Zero for materials.
    };
    
    // Definition data can be inspected without reading vertex/index arrays.
    struct NativeModelDefinition
    {
        AcornData::NativeModelAsset asset;  // meshes remain empty here.
        std::filesystem::path geometryFile;
        std::uint64_t geometryRevision = 0; 
    };
    
    
    
    // All operations report ordinary file/validation failures through error.
    // Writes use a sibling temporary file and publish only after validation.
    [[nodiscard]] bool SaveNativeModel(const std::filesystem::path& path,
        const AcornData::NativeModelAsset& asset, std::string& error);
    
    [[nodiscard]] std::optional<AcornData::NativeModelAsset> LoadNativeModel(
        const std::filesystem::path& path, std::string& error);
    
    [[nodiscard]] std::optional<NativeModelDefinition> LoadNativeModelDefinition(
        const std::filesystem::path& path, std::string& error);
    
    
    // Save metadata edits against the existing validated payload without
    // producing another geometry revision.
    [[nodiscard]] bool SaveNativeModelDefinition(
        const std::filesystem::path& path, const NativeModelDefinition& definition,
        std::string& error);
    
    [[nodiscard]] bool SaveNativeMaterial(const std::filesystem::path& path,
        const AcornData::NativeMaterialAsset& asset, std::string& error);
    
    [[nodiscard]] std::optional<AcornData::NativeMaterialAsset> LoadNativeMaterial(
        const std::filesystem::path& path, std::string& error);
    
    
    // Reads JSON definition metadata without loading the binary geometry payload.
    [[nodiscard]] std::optional<NativeAssetHeader> ReadNativeAssetHeader(
        const std::filesystem::path& path, std::string& error);
    
    
}
