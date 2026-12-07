#include "AssetService.h"

// Standard libraries 
#include <random>
#include <fstream>




namespace
{
    std::uint64_t Fingerprint(const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        std::uint64_t hash = 14695981039346656037ull;
        char byte;
        while (in.get(byte))
        {
            hash ^= static_cast<unsigned char>(byte);
            hash *= 1099511628211ull;
        }
        return hash;
    }
}



namespace Assets
{
    
    
    AssetService::AssetService(std::filesystem::path contentRoot)
        : root_(std::move(contentRoot)) {}

    
    bool AssetService::Scan(std::string& error) { return Rescan(error); }

    
    AcornData::AssetId AssetService::NewAssetId() const
    {
        std::random_device random;
        for (;;)
        {
            AcornData::AssetId id{
                (std::uint64_t(random()) << 32) | random(),
                (std::uint64_t(random()) << 32) | random()};
            if (id.IsAssigned() && !Find(id)) return id;
        }
    }
    
    
    bool AssetService::Rescan(std::string& error)
    {
        error.clear();
        std::error_code ec;
        
        if (!std::filesystem::is_directory(root_, ec))
        { error = "Asset content root is not a directory."; return false; }
        decltype(entries_) next;
        
        for (std::filesystem::recursive_directory_iterator it(root_, ec), end;
             !ec && it != end; it.increment(ec))
        {
            if (!it->is_regular_file(ec)) continue;
            const auto extension = it->path().extension();
            if (extension != ".acmodel" && extension != ".acmat") continue;
            
            std::string fileError;
            auto header = ReadNativeAssetHeader(it->path(), fileError);
            if (!header || (extension == ".acmodel") != (header->kind == NativeAssetKind::Model))
            { error = "Invalid asset header: " + it->path().string(); return false; }
            
            auto relative = std::filesystem::relative(it->path(), root_, ec);
            if (ec) break;
            const auto modified = std::filesystem::last_write_time(it->path(), ec);
            const auto bytes = std::filesystem::file_size(it->path(), ec);
            
            if (ec) break;
            if (!next.emplace(header->id, AssetCatalogueEntry{
                    header->kind, relative, header->name, header->geometryRevision,
                    modified, bytes, Fingerprint(it->path())}).second)
            { error = "Duplicate persistent asset ID: " + it->path().string(); return false; }
        }
        
        if (ec) { error = "Could not scan asset directory: " + ec.message(); return false; }
        
        for (const auto& [id, previous] : entries_)
        {
            const auto found = next.find(id);
            const bool changed = found == next.end()
                || previous.kind != found->second.kind
                || previous.relativePath != found->second.relativePath
                || previous.modifiedAt != found->second.modifiedAt
                || previous.fileSize != found->second.fileSize
                || previous.contentFingerprint != found->second.contentFingerprint
                || previous.geometryRevision != found->second.geometryRevision;
            if (changed) { models_.erase(id); materials_.erase(id); }
        }
        
        entries_ = std::move(next);
        return true;
    }
    
    
    const AssetCatalogueEntry* AssetService::Find(AcornData::AssetId id) const
    {
        auto it = entries_.find(id); return it == entries_.end() ? nullptr : &it->second;
    }
    
    const AcornData::NativeModelAsset* AssetService::LoadModel(
        AcornData::ModelAssetId id, std::string& error)
    {
        error.clear();
        auto entry = Find(id.value);
        if (!entry || entry->kind != NativeAssetKind::Model)
        { error = "Model asset ID not catalogued."; return nullptr; }
        if (auto it = models_.find(id.value); it != models_.end()) return &it->second;
        auto asset = LoadNativeModel(root_ / entry->relativePath, error);
        if (!asset || asset->id.value != id.value)
        { if (error.empty()) error = "Model file ID changed since scan."; return nullptr; }
        return &models_.emplace(id.value, std::move(*asset)).first->second;
    }
    
    std::optional<NativeModelDefinition> AssetService::LoadModelDefinition(
        AcornData::ModelAssetId id, std::string& error) const
    {
        error.clear();
        
        const auto* entry = Find(id.value);
        if (!entry || entry->kind != NativeAssetKind::Model)
        { error = "Model asset ID not catalogued."; return std::nullopt; }
        
        auto definition = Assets::LoadNativeModelDefinition(root_ / entry->relativePath, error);
        if (!definition) return std::nullopt;
        
        if (definition->asset.id.value != id.value)
        { error = "Model definition ID changed since scan."; return std::nullopt; }
        
        return definition;
    }
    
    const AcornData::NativeMaterialAsset* AssetService::LoadMaterial(
        AcornData::MaterialAssetId id, std::string& error)
    {
        error.clear();
        auto entry = Find(id.value);
        if (!entry || entry->kind != NativeAssetKind::Material)
        { error = "Material asset ID not catalogued."; return nullptr; }
        if (auto it = materials_.find(id.value); it != materials_.end()) return &it->second;
        auto asset = LoadNativeMaterial(root_ / entry->relativePath, error);
        if (!asset || asset->id.value != id.value)
        { if (error.empty()) error = "Material file ID changed since scan."; return nullptr; }
        return &materials_.emplace(id.value, std::move(*asset)).first->second;
    }
    
    const AcornData::NativeMaterialAsset* AssetService::ResolveMaterial(
        const AcornData::NativeMaterialSlot& slot, std::string& error)
    {
        if (!slot.defaultMaterial.value.IsAssigned())
        { error = "Material slot has no assigned material asset."; return nullptr; }
        return LoadMaterial(slot.defaultMaterial, error);
    }
    
    bool AssetService::HasDiffuseImage(const AcornData::NativeMaterialAsset& material) const
    {
        if (!material.diffuseImagePath) return false;
        std::error_code ec;
        // External images are project-relative; native definitions live in asset/content/.
        return std::filesystem::is_regular_file(root_.parent_path().parent_path() / *material.diffuseImagePath, ec);
    }
    
    void AssetService::UnloadModel(AcornData::ModelAssetId id) { models_.erase(id.value); }
    
    void AssetService::UnloadMaterial(AcornData::MaterialAssetId id) { materials_.erase(id.value); }
    
    std::uint64_t AssetService::Revision(AcornData::ModelAssetId id) const
    { 
        auto entry = Find(id.value); return entry && entry->kind == NativeAssetKind::Model
        ? entry->geometryRevision : 0; 
    }
    
    
    
    
}