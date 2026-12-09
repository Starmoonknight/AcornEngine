#pragma once

// Project headers
#include "NativeModelAsset.h"
#include "NativeMaterialAsset.h"
#include "NativeTextureAsset.h"

// Standard libraries 
#include <filesystem>
#include <optional>
#include <string>




namespace Assets
{
    
    enum class NativeAssetKind { Model, Material, Texture };
    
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
    
    
    // Reads JSON definition metadata; kind, ID, version, name and geometry revision for catalogue scans, 
    // without loading the binary geometry payload.
    [[nodiscard]] std::optional<NativeAssetHeader> ReadNativeAssetHeader(
        const std::filesystem::path& path, std::string& error);
    
    
    // Read model metadata without loading vertex and index arrays.
    [[nodiscard]] std::optional<NativeModelDefinition> LoadNativeModelDefinition(
        const std::filesystem::path& path, std::string& error);
    
    // Load .acmodel plus its matching .acmesh payload and validate the result.
    [[nodiscard]] std::optional<AcornData::NativeModelAsset> LoadNativeModel(
        const std::filesystem::path& path, std::string& error);
    
    
    // Save metadata edits against the existing validated payload without
    // producing another geometry revision.
    [[nodiscard]] bool SaveNativeModelDefinition(
        const std::filesystem::path& path, const NativeModelDefinition& definition,
        std::string& error);
    
    // All operations report ordinary file/validation failures through error.
    // Writes use a sibling temporary file and publish only after validation.
    // Validate and save a complete model: write a new .acmesh revision, then
    // publish the .acmodel definition that refers to it.
    [[nodiscard]] bool SaveNativeModel(const std::filesystem::path& path,
        const AcornData::NativeModelAsset& asset, std::string& error);
    
    
    
    // Validate a material and publish its .acmat JSON definition.
    [[nodiscard]] bool SaveNativeMaterial(const std::filesystem::path& path,
        const AcornData::NativeMaterialAsset& asset, std::string& error);
    
    // Parse and validate .acmat; a legacy image path is rejected.
    [[nodiscard]] std::optional<AcornData::NativeMaterialAsset> LoadNativeMaterial(
        const std::filesystem::path& path, std::string& error);
    
    
    // Save .actexture metadata and settings; the image bytes are separate.
    [[nodiscard]] bool SaveNativeTexture(const std::filesystem::path& path,
        const AcornData::NativeTextureAsset& asset, std::string& error);
    
    // Parse .actexture metadata; does not decode or upload the image.
    [[nodiscard]] std::optional<AcornData::NativeTextureAsset> LoadNativeTexture(
        const std::filesystem::path& path, std::string& error);
    
    
}
