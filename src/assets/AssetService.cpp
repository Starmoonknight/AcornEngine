#include "AssetService.h"

// Standard libraries 
#include <algorithm>
#include <cctype>
#include <fstream>
#include <random>
#include <string_view>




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
    
    std::optional<std::string> NormalizeProjectSource(const std::filesystem::path& source,
        const std::filesystem::path& projectRoot, std::string_view kind,
        std::string& error)
    {
        if (source.empty())
        { error = "Empty " + std::string(kind) + " source path."; return std::nullopt; }
        
        std::error_code ec;
        const std::filesystem::path root = std::filesystem::weakly_canonical(projectRoot, ec);
        if (ec) { error = "Cannot resolve project root: " + ec.message(); return std::nullopt; }
        
        const std::filesystem::path absolute = std::filesystem::weakly_canonical(
            source.is_absolute() ? source : root / source, ec);
        if (ec)
        { error = "Cannot resolve " + std::string(kind) + " source: " + ec.message(); return std::nullopt; }
        
        const std::filesystem::path relative = absolute.lexically_relative(root);
        if (relative.empty() || *relative.begin() == ".." || relative == ".")
        { error = std::string(kind) + " source must be inside the project."; return std::nullopt; }
        
        return relative.generic_string();
    }
    
    std::optional<std::filesystem::path> ResolveContentTarget(
        const std::filesystem::path& contentRoot,
        const std::filesystem::path& relativePath,
        std::string_view extension, std::string_view kind, std::string& error)
    {
        if (relativePath.empty() || relativePath.is_absolute()
            || relativePath.extension() != extension)
        { error = std::string(kind) + " target must be a relative "
            + std::string(extension) + " path."; return std::nullopt; }
        
        std::error_code ec;
        const std::filesystem::path root = std::filesystem::weakly_canonical(contentRoot, ec);
        if (ec) { error = "Cannot resolve asset content root: " + ec.message(); return std::nullopt; }
        const std::filesystem::path target = std::filesystem::weakly_canonical(root / relativePath, ec);
        if (ec) { error = "Cannot resolve " + std::string(kind) + " target: "
            + ec.message(); return std::nullopt; }
        const std::filesystem::path relative = target.lexically_relative(root);
        
        if (relative.empty() || *relative.begin() == ".." || relative == ".")
        { error = std::string(kind) + " target must be inside assets/content.";
            return std::nullopt; }
        
        return target;
    }
    
    
    bool SameSourcePath(std::string left, std::string right)
    {
        // Windows paths are ordinarily case-insensitive while Linux paths are case-sensitive.
#ifdef _WIN32
        std::transform(left.begin(), left.end(), left.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        std::transform(right.begin(), right.end(), right.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
#endif
        return left == right;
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
        for (;;)        // Retry if the random ID is unassigned or already in the catalogue.  (;;) = forever loop / keep trying until explicit return.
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
            const std::filesystem::path extension = it->path().extension();
            if (extension != ".acmodel" && extension != ".acmat" && extension != ".actexture") continue;
            
            std::string fileError;
            auto header = ReadNativeAssetHeader(it->path(), fileError);
            if (!header || (extension == ".acmodel" && header->kind != NativeAssetKind::Model)
                || (extension == ".acmat" && header->kind != NativeAssetKind::Material)
                || (extension == ".actexture" && header->kind != NativeAssetKind::Texture))
            { error = "Invalid asset header: " + it->path().string(); return false; }
            
            auto relative = std::filesystem::relative(it->path(), root_, ec);
            if (ec) break;
            
            const std::filesystem::file_time_type modified = std::filesystem::last_write_time(it->path(), ec);
            const std::uintmax_t bytes = std::filesystem::file_size(it->path(), ec);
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
            if (changed) { models_.erase(id); materials_.erase(id); textures_.erase(id); }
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
        
        const AssetCatalogueEntry* entry = Find(id.value);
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
        
        const AssetCatalogueEntry* entry = Find(id.value);
        if (!entry || entry->kind != NativeAssetKind::Model)
        { error = "Model asset ID not catalogued."; return std::nullopt; }
        
        auto definition = Assets::LoadNativeModelDefinition(root_ / entry->relativePath, error);
        if (!definition) return std::nullopt;
        
        if (definition->asset.id.value != id.value)
        { error = "Model definition ID changed since scan."; return std::nullopt; }
        
        return definition;
    }

    std::optional<std::vector<AcornData::ModelAssetId>> AssetService::FindModelsByRecipe(
        const AcornData::ModelImportRecipe& recipe, std::string& error) const
    {
        error.clear();
        
        const auto projectRoot = root_.parent_path().parent_path();
        const auto wanted = NormalizeProjectSource(recipe.sourcePath, projectRoot, 
            "Model", error);
        if (!wanted) return std::nullopt; 
        
        std::vector<AcornData::ModelAssetId> matches;
        for (const auto& [id, entry] : entries_)
        {
            if (entry.kind != NativeAssetKind::Model) continue;
            auto definition = LoadModelDefinition({id}, error);
            if (!definition) return std::nullopt;
            const auto& asset = definition->asset;
            if (!asset.reimportRecipe) continue;
            
            std::string pathError;
            const auto stored = NormalizeProjectSource(asset.reimportRecipe->sourcePath, 
                projectRoot, "Model", pathError);
            if (stored && SameSourcePath(*stored, *wanted)
                && asset.reimportRecipe->settings == recipe.settings)
            {
                matches.push_back({id});
            }
        }
        
        std::sort(matches.begin(), matches.end(), [](auto a, auto b)
        { return a.value.high == b.value.high 
            ? a.value.low < b.value.low
            : a.value.high < b.value.high; });
        
        return matches;
    }

    std::optional<AcornData::ModelAssetId> AssetService::ImportNewFlatObj(const AcornData::ModelImportRecipe& recipe,
        const std::filesystem::path& targetRelativePath, std::string name, AcornData::MaterialAssetId defaultMaterial,
        std::string& error)
    {
        error.clear();
        
        const auto projectRoot = root_.parent_path().parent_path();
        const auto normalized = NormalizeProjectSource(recipe.sourcePath, projectRoot, 
            "Model", error);
        if (!normalized) return std::nullopt;
        const auto target = ResolveContentTarget(root_, targetRelativePath,
            ".acmodel", "Model", error);
        if (!target) return std::nullopt;
        
        std::error_code ec;
        if (std::filesystem::exists(*target, ec) || ec)
        { error = ec ? ec.message() : "Target model asset already exists."; return std::nullopt; }
        
        const auto source = std::filesystem::weakly_canonical(
            std::filesystem::path(recipe.sourcePath).is_absolute()
                ? std::filesystem::path(recipe.sourcePath) 
                : projectRoot / recipe.sourcePath, ec);
        if (ec) { error = ec.message(); return std::nullopt; }
        
        auto imported = Assets::ImportFlatObj(source.string().c_str(), recipe.settings, error);
        if (!imported) return std::nullopt;
        imported->sourcePath = *normalized;
        AcornData::ModelAssetId id{NewAssetId()};
        auto asset = Assets::MakeFlatNativeModelAsset(std::move(*imported), id,
            std::move(name), defaultMaterial, error);
        if (!asset) return std::nullopt;
        
        std::filesystem::create_directories(target->parent_path(), ec);
        if (ec) { error = ec.message(); return std::nullopt; }
        if (!SaveNativeModel(*target, *asset, error) || !Rescan(error)) return std::nullopt;
        
        return id;
    }

    const AcornData::NativeMaterialAsset* AssetService::LoadMaterial(
        AcornData::MaterialAssetId id, std::string& error)
    {
        error.clear();
        const AssetCatalogueEntry* entry = Find(id.value);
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

    const AcornData::NativeTextureAsset* AssetService::LoadTexture(AcornData::TextureAssetId id, std::string& error)
    {
        error.clear();
        
        const AssetCatalogueEntry* entry = Find(id.value);
        if (!entry || entry->kind != NativeAssetKind::Texture)
        { error = "Texture asset ID not catalogued."; return nullptr; }
        
        if (auto it = textures_.find(id.value); it != textures_.end()) return &it->second;
        auto asset = LoadNativeTexture(root_ / entry->relativePath, error);
        if (!asset || asset->id.value != id.value)
        { if (error.empty()) error = "Texture file ID changed since scan."; return nullptr; }
        
        return &textures_.emplace(id.value, std::move(*asset)).first->second;
    }

    std::optional<AcornData::TextureAssetId> AssetService::ImportNewTexture(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& targetRelativePath, std::string name,
        const AcornData::TextureImportSettings& settings, std::string& error)
    {
        error.clear();
        
        if (!settings.Validate(error)) return std::nullopt;
        const auto projectRoot = root_.parent_path().parent_path();
        const auto normalized = NormalizeProjectSource(sourcePath, projectRoot, 
            "Texture", error);
        if (!normalized) return std::nullopt;
        
        const auto extension = sourcePath.extension(); 
        if (extension != ".png" && extension != ".jpg" && extension != ".jpeg")
        { error = "Texture source must be PNG or JPEG."; return std::nullopt; }
        
        const auto target = ResolveContentTarget(root_, targetRelativePath,
            ".actexture", "Texture", error);
        if (!target) return std::nullopt;
        
        std::error_code ec;
        auto image = *target;
        image.replace_extension(extension);
        if (std::filesystem::exists(*target, ec) || std::filesystem::exists(image, ec) || ec)
        { error = ec ? ec.message() : "Target texture asset or image already exists."; return std::nullopt; }
        const auto source = std::filesystem::weakly_canonical(projectRoot / *normalized, ec);
        if (ec || !std::filesystem::is_regular_file(source, ec))
        { error = ec ? ec.message() : "Texture source is not a file."; return std::nullopt; }
        if (source == image)
        { error = "Source and target image paths must differ."; return std::nullopt; }
        
        AcornData::NativeTextureAsset asset;
        asset.id = {NewAssetId()};
        asset.name = std::move(name);
        asset.imagePath = std::filesystem::relative(image, projectRoot, ec).generic_string();
        if (ec) { error = ec.message(); return std::nullopt; }
        asset.reimportSourcePath = *normalized;
        asset.settings = settings;
        if (!asset.Validate(error)) return std::nullopt;
        
        std::filesystem::create_directories(target->parent_path(), ec);
        if (ec) { error = ec.message(); return std::nullopt; }
        if (!std::filesystem::copy_file(source, image, std::filesystem::copy_options::none, ec))
        { error = ec ? ec.message() : "Could not copy texture image."; return std::nullopt; }
        if (!SaveNativeTexture(*target, asset, error))
        { std::filesystem::remove(image, ec); return std::nullopt; }
        if (!Rescan(error)) return std::nullopt;
        
        return asset.id;
    }    
    
    
    void AssetService::UnloadModel(AcornData::ModelAssetId id) { models_.erase(id.value); }
    void AssetService::UnloadMaterial(AcornData::MaterialAssetId id) { materials_.erase(id.value); }
    void AssetService::UnloadTexture(AcornData::TextureAssetId id) { textures_.erase(id.value); }

    std::uint64_t AssetService::Revision(AcornData::ModelAssetId id) const
    { 
        const AssetCatalogueEntry* entry = Find(id.value); return entry && entry->kind == NativeAssetKind::Model
        ? entry->geometryRevision : 0; 
    }
    
    
    
}