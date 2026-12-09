#pragma once

// Project headers
#include "NativeAssetIO.h"

// Standard libraries 
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector> 


namespace Assets
{
    
    struct AssetIdHash
    {
        std::size_t operator()(AcornData::AssetId id) const noexcept
        { return std::hash<std::uint64_t>{}(id.high) ^ (std::hash<std::uint64_t>{}(id.low) << 1); }
    };
    struct AssetCatalogueEntry
    {
        NativeAssetKind kind;
        std::filesystem::path relativePath;
        std::string name;
        std::uint64_t geometryRevision = 0;
        std::filesystem::file_time_type modifiedAt{};
        std::uintmax_t fileSize = 0;
        std::uint64_t contentFingerprint = 0;
    };
    
    
    
    // Outlives scene worlds. Scan parses definition metadata and fingerprints
    // files, but does not load mesh geometry or create GPU resources.
    class AssetService
    {
    public:
        explicit AssetService(std::filesystem::path contentRoot);
        
        // Rebuild the catalogue from contentRoot, duplicate IDs fail the scan.
        [[nodiscard]] bool Scan(std::string& error);
        
        // Generate a candidate ID absent from this catalogue. Persist it by
        // saving the asset, then Rescan; do not generate twice for one asset.
        [[nodiscard]] AcornData::AssetId NewAssetId() const;
        [[nodiscard]] const AssetCatalogueEntry* Find(AcornData::AssetId id) const;
        
        [[nodiscard]] const AcornData::NativeModelAsset* LoadModel(
            AcornData::ModelAssetId id, std::string& error);
        // Metadata and node settings only. Rejects a file whose ID changed
        // since Scan; does not load its .acmesh payload.
        [[nodiscard]] std::optional<NativeModelDefinition> LoadModelDefinition(
            AcornData::ModelAssetId id, std::string& error) const;
        // Recipe equality suggests reusable definitions; it never defines identity.
        // Multiple IDs may match because deliberate duplicate imports are allowed.
        [[nodiscard]] std::optional<std::vector<AcornData::ModelAssetId>> FindModelsByRecipe(
            const AcornData::ModelImportRecipe& recipe, std::string& error) const;
        // Always creates a distinct ID and asset files, even for a matching recipe.
        // Source is project-relative or absolute within the project; target is
        // relative to the content root and must not already exist.
        [[nodiscard]] std::optional<AcornData::ModelAssetId> ImportNewFlatObj(
            const AcornData::ModelImportRecipe& recipe,
            const std::filesystem::path& targetRelativePath, std::string name,
            AcornData::MaterialAssetId defaultMaterial, std::string& error);
        
        [[nodiscard]] const AcornData::NativeMaterialAsset* LoadMaterial(
            AcornData::MaterialAssetId id, std::string& error);
        // Resolve a model slot's stable material reference. A missing material
        // returns nullptr so the renderer can draw with its visible fallback.
        [[nodiscard]] const AcornData::NativeMaterialAsset* ResolveMaterial(
            const AcornData::NativeMaterialSlot& slot, std::string& error);
        
        [[nodiscard]] const AcornData::NativeTextureAsset* LoadTexture(
            AcornData::TextureAssetId id, std::string& error);
        // Copy a project image into assets/content and create a distinct texture ID.
        [[nodiscard]] std::optional<AcornData::TextureAssetId> ImportNewTexture(
            const std::filesystem::path& sourcePath,
            const std::filesystem::path& targetRelativePath, std::string name,
            const AcornData::TextureImportSettings& settings, std::string& error);
        
        void UnloadModel(AcornData::ModelAssetId id);
        void UnloadMaterial(AcornData::MaterialAssetId id);
        void UnloadTexture(AcornData::TextureAssetId id);
        
        // Call after external changes. Only changed/removed loaded definitions
        // are invalidated; borrowed pointers to those entries become invalid.
        [[nodiscard]] bool Rescan(std::string& error);
        [[nodiscard]] std::uint64_t Revision(AcornData::ModelAssetId id) const;
        
    private:
        std::filesystem::path root_;
        std::unordered_map<AcornData::AssetId, AssetCatalogueEntry, AssetIdHash> entries_;
        std::unordered_map<AcornData::AssetId, AcornData::NativeModelAsset, AssetIdHash> models_;
        std::unordered_map<AcornData::AssetId, AcornData::NativeMaterialAsset, AssetIdHash> materials_;
        std::unordered_map<AcornData::AssetId, AcornData::NativeTextureAsset, AssetIdHash> textures_;
    };
    
    
    
}