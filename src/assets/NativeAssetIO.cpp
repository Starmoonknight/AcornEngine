#include "NativeAssetIO.h"

// Project headers
#include "serialization/JsonNumbers.h"
#include "serialization/JsonWrite.h"
#include "NativeGeometryIO.h"

// Standard library
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <system_error>

// Third-party libraries
#include <nlohmann/json.hpp>

// Platform headers
#ifdef _WIN32
#include <windows.h>
#endif




namespace
{
    
    using Json = nlohmann::json;
    constexpr std::uint32_t Version = 1;
    constexpr std::uint32_t MaterialVersion = 2;
    constexpr std::uintmax_t MaxDefinitionBytes = 8'388'608;
    constexpr std::size_t MaxNodes = 100'000;
    
    
    // Convert a mesh merge mode to its stable JSON spelling.
    const char* MergeModeName(AcornData::MeshMergeMode mode)
    {
        switch (mode)
        {
        case AcornData::MeshMergeMode::KeepParts: return "keepParts";
        case AcornData::MeshMergeMode::MergeCompatible: return "mergeCompatible";
        case AcornData::MeshMergeMode::TrySinglePart: return "trySinglePart";
        }
        throw std::runtime_error("Unknown mesh merge mode.");
    }
    
    // Parse the saved merge mode and reject unknown spellings.
    AcornData::MeshMergeMode ReadMergeMode(const Json& value)
    {
        const auto name = value.get<std::string>();
        if (name == "keepParts") return AcornData::MeshMergeMode::KeepParts;
        if (name == "mergeCompatible") return AcornData::MeshMergeMode::MergeCompatible;
        if (name == "trySinglePart") return AcornData::MeshMergeMode::TrySinglePart;
        throw std::runtime_error("Unknown mesh merge mode.");
    }
    
    
    // Declare the enum-to-JSON conversion used by the specializations below.
    template<class Enum> const char* TextureSettingName(Enum value);
    
    // Name a texture wrap choice for the saved definition.
    template<> const char*  TextureSettingName(AcornData::TextureWrap value)
    {
        switch (value)
        {
        case AcornData::TextureWrap::Repeat: return "repeat";
        case AcornData::TextureWrap::MirroredRepeat: return "mirroredRepeat";
        case AcornData::TextureWrap::ClampToEdge: return "clampToEdge";
        }
        throw std::runtime_error("Unknown texture wrap.");
    }
    // Name a minification filter for the saved definition.
    template<> const char* TextureSettingName(AcornData::TextureMinFilter value)
    {
        switch (value)
        {
        case AcornData::TextureMinFilter::Nearest: return "nearest";
        case AcornData::TextureMinFilter::Linear: return "linear";
        case AcornData::TextureMinFilter::NearestMipmapNearest: return "nearestMipmapNearest";
        case AcornData::TextureMinFilter::LinearMipmapNearest: return "linearMipmapNearest";
        case AcornData::TextureMinFilter::NearestMipmapLinear: return "nearestMipmapLinear";
        case AcornData::TextureMinFilter::LinearMipmapLinear: return "linearMipmapLinear";
        }
        throw std::runtime_error("Unknown texture min filter.");
    }
    // Name a magnification filter for the saved definition.
    template<> const char* TextureSettingName(AcornData::TextureMagFilter value)
    {
        switch (value)
        {
        case AcornData::TextureMagFilter::Nearest: return "nearest";
        case AcornData::TextureMagFilter::Linear: return "linear";
        }
        throw std::runtime_error("Unknown texture mag filter.");
    }
    
    // Find the enum matching a saved setting name, or reject it.
    template<class Enum> Enum ReadTextureSetting(const Json& value,
        std::initializer_list<std::pair<const char*, Enum>> choices)
    {
        const auto name = value.get<std::string>();
        for (const auto& [text, setting] : choices)
            if (name == text) return setting;
        throw std::runtime_error("Unknown texture setting: " + name);
    }
    
    
    
    
    using Serialization::IdText;
    using Serialization::Vec;
    using Serialization::Quat;
    using Serialization::Pose;
    

    // Parse the fixed-width hexadecimal ID text into its two integer halves.
    AcornData::AssetId ParseId(const std::string& value)
    {
        if (value.size() != 33 || value[16] != '-')
            throw std::runtime_error("Invalid asset ID text.");
        
        AcornData::AssetId id;
        auto first = std::from_chars(value.data(), value.data() + 16, id.high, 16);
        auto second = std::from_chars(value.data() + 17, value.data() + 33, id.low, 16);
        
        if (first.ec != std::errc{} || first.ptr != value.data() + 16
            || second.ec != std::errc{} || second.ptr != value.data() + 33)
        {
            throw std::runtime_error("Invalid asset ID digits.");
        }

        return id;
    }
    
    
    // Read three finite numeric JSON values into a vector.
    glm::vec3 ReadVec3(const Json& a)
    {
        if (!a.is_array() || a.size() != 3)
            { throw std::runtime_error("Expected a three-number vector."); }
        
        glm::vec3 v{a[0].get<float>(), a[1].get<float>(), a[2].get<float>()};
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
            { throw std::runtime_error("Non-finite vector."); }
        
        return v;
    }
    
    // Read a nonzero, finite quaternion from four JSON values.
    glm::quat ReadQuat(const Json& a)
    {
        if (!a.is_array() || a.size() != 4)
            throw std::runtime_error("Expected a four-number quaternion.");
        
        glm::quat q{a[0].get<float>(), a[1].get<float>(), a[2].get<float>(), a[3].get<float>()};
        const float length2 = glm::dot(q, q);
        if (!std::isfinite(length2) || length2 <= 1.0e-12f)
            throw std::runtime_error("Invalid quaternion.");
        
        return q;
    }
    
    // Build a transform from saved position, orientation and scale.
    ECS::Transform ReadPose(const Json& j)
    {
        return ECS::Transform::FromOrientation(
            ReadVec3(j.at("position")), ReadQuat(j.at("orientation")), ReadVec3(j.at("scale")));
    }

    // Accept only a local .acmesh filename, never a directory path.
    bool ValidGeometryName(const std::filesystem::path& file)
    {
        return !file.empty() && file.filename() == file
            && file.extension() == ".acmesh" && file != "." && file != "..";
    }

    // Check definition size, open the file and parse its JSON.
    Json ReadJson(const std::filesystem::path& path)
    {
        std::error_code ec;
        const auto bytes = std::filesystem::file_size(path, ec);
        if (ec || bytes > MaxDefinitionBytes)
            throw std::runtime_error("Definition missing or exceeds size limit.");
        
        std::ifstream in(path);
        if (!in) throw std::runtime_error("Could not open definition.");
        
        return Json::parse(in);
    }
    
    
    // Replace the destination only after a temporary definition is complete.
    bool Publish(const std::filesystem::path& temporary,
        const std::filesystem::path& target, std::string& error)
    {
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), target.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        { error = "Could not publish definition."; return false; }
#else
        std::error_code ec;
        std::filesystem::rename(temporary, target, ec);
        if (ec) { error = ec.message(); return false; }
#endif
        return true;
    }

    // Write formatted JSON to a sibling temporary file, then publish it.
    bool WriteJson(const std::filesystem::path& path, const Json& j, std::string& error)
    {
        auto temporary = path;
        temporary += ".tmp";
        std::ofstream out(temporary, std::ios::trunc);
        if (!out) { error = "Could not create definition."; return false; }
        
        out << j.dump(2) << '\n';
        out.flush();
        const bool complete = out.good();
        out.close();
        if (!complete) { error = "Could not finish definition."; return false; }
        
        return Publish(temporary, path, error);
    }
    
    
    
    // Serialize model metadata, hierarchy, slots and reimport recipe.
    Json ModelJson(const Assets::NativeModelDefinition& definition)
    {
        const auto& asset = definition.asset;
        Json j;
        j["format"] = "AcornModel";
        j["version"] = Version;
        j["id"] = IdText(asset.id.value);
        j["name"] = asset.name;
        j["geometry"] = {{"file", definition.geometryFile.generic_string()},
            {"revision", definition.geometryRevision}};
        j["reimport"] = asset.reimportRecipe
            ? Json{{"source", asset.reimportRecipe->sourcePath}, {"flipUVs", asset.reimportRecipe->settings.flipUVs},
                {"mergeMode", MergeModeName(asset.reimportRecipe->settings.mergeMode)}}
            : Json(nullptr);
        j["orientationCorrection"] = Quat(asset.orientationCorrection);
        j["defaultInstanceTransform"] = Pose(asset.defaultInstanceTransform);
        j["materialSlots"] = Json::array();
        for (const auto& slot : asset.materialSlots)
        {
            j["materialSlots"].push_back({{"slotId", slot.slotId},
                {"name", slot.name}, {"defaultMaterial", IdText(slot.defaultMaterial.value)}});
        }
        j["nodes"] = Json::array();
        for (const auto& node : asset.nodes)
        {
            Json n{{"nodeId", node.nodeId}, {"name", node.name},
                {"parentIndex", node.parentIndex 
                    ? Json(*node.parentIndex) 
                    : Json(nullptr)},
                {"localTransform", Pose(node.localTransform)}};
            n["parts"] = Json::array();
            for (const auto& part : node.parts)
            {
                n["parts"].push_back({{"meshIndex", part.meshIndex},
                    {"materialSlotId", part.materialSlotId}});
            }
            j["nodes"].push_back(std::move(n));
        }
        
        return j;
    }
    
    
    // Parse and validate a model definition without loading mesh arrays.
    Assets::NativeModelDefinition ParseModel(const Json& j)
    {
        if (j.at("format") != "AcornModel" || Assets::ReadUnsignedInteger(j.at("version")) != Version)
            { throw std::runtime_error("Unsupported model definition version."); }
        
        Assets::NativeModelDefinition definition;
        auto& asset = definition.asset;
        asset.id.value = ParseId(j.at("id").get<std::string>());
        if (!asset.id.value.IsAssigned()) throw std::runtime_error("Unassigned model ID.");
        
        asset.name = j.at("name").get<std::string>();
        const auto& g = j.at("geometry");
        definition.geometryFile = g.at("file").get<std::string>();
        definition.geometryRevision = Assets::ReadUnsignedInteger(g.at("revision"));
        if (!ValidGeometryName(definition.geometryFile) || definition.geometryRevision == 0)
            throw std::runtime_error("Unsafe or missing geometry reference.");
        
        if (!j.at("reimport").is_null())
        {
            const auto& reimport = j.at("reimport");
            AcornData::ModelImportRecipe recipe;
            recipe.sourcePath = j.at("reimport").at("source").get<std::string>();
            recipe.settings.flipUVs= j.at("reimport").at("flipUVs").get<bool>();
            if (reimport.contains("mergeMode"))
                recipe.settings.mergeMode = ReadMergeMode(reimport.at("mergeMode"));
            asset.reimportRecipe = std::move(recipe);
        }
        
        asset.orientationCorrection = ReadQuat(j.at("orientationCorrection"));
        asset.defaultInstanceTransform = ReadPose(j.at("defaultInstanceTransform"));
        const auto& slots = j.at("materialSlots");
        const auto& nodes = j.at("nodes");
        
        if (!slots.is_array() || !nodes.is_array()
            || slots.size() > MaxNodes || nodes.size() > MaxNodes)
        {
            throw std::runtime_error("Invalid model array size.");
        }        
        for (const auto& s : slots)
        {
            AcornData::NativeMaterialSlot slot;
            slot.slotId = Assets::ReadUnsignedInteger(s.at("slotId"));
            slot.name = s.at("name").get<std::string>();
            slot.defaultMaterial.value = ParseId(s.at("defaultMaterial").get<std::string>());
            asset.materialSlots.push_back(std::move(slot));
        }        
        for (const auto& n : nodes)
        {
            AcornData::NativeModelNode node;
            node.nodeId = Assets::ReadUnsignedInteger(n.at("nodeId"));
            node.name = n.at("name").get<std::string>();
            if (!n.at("parentIndex").is_null())
            {
                node.parentIndex = Assets::ReadIndex(n.at("parentIndex"));
            }
            
            node.localTransform = ReadPose(n.at("localTransform"));
            const auto& parts = n.at("parts");
            if (!parts.is_array() || parts.size() > 10'000'000)
            {
                throw std::runtime_error("Invalid parts array size.");
            }
            for (const auto& p : parts)
            {
                node.parts.push_back({Assets::ReadIndex(p.at("meshIndex")),
                    Assets::ReadUnsignedInteger(p.at("materialSlotId"))});
            }
            asset.nodes.push_back(std::move(node));
        }
        
        return definition;
    }
    
    
}






namespace Assets
{
    
    // Read lightweight identity metadata for catalogue scanning.
    std::optional<NativeAssetHeader> ReadNativeAssetHeader(
        const std::filesystem::path& path, std::string& error)
    {
        error.clear();
        try
        {
            const Json j = ReadJson(path);
            const std::string format = j.at("format").get<std::string>();
            
            NativeAssetKind kind;
            if (format == "AcornModel") kind = NativeAssetKind::Model;
            else if (format == "AcornMaterial") kind = NativeAssetKind::Material;
            else if (format == "AcornTexture") kind = NativeAssetKind::Texture;
            else throw std::runtime_error("Unknown asset kind.");
            
            const auto version = Assets::ReadUnsignedInteger(j.at("version"));
            if (version != (kind == NativeAssetKind::Material ? MaterialVersion : Version))
                throw std::runtime_error("Unsupported " + format + " version.");
            
            const auto id = ParseId(j.at("id").get<std::string>());
            if (!id.IsAssigned()) throw std::runtime_error("Unassigned asset ID.");
            
            NativeAssetHeader h{kind, id, static_cast<std::uint32_t>(version), j.at("name").get<std::string>()};
            if (kind == NativeAssetKind::Model)
                h.geometryRevision = Assets::ReadUnsignedInteger(j.at("geometry").at("revision"));
            
            return h;
        }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return std::nullopt; }
    }
    
    
    // Read only the .acmodel definition and report parse errors via error.
    std::optional<NativeModelDefinition> LoadNativeModelDefinition(
        const std::filesystem::path& path, std::string& error)
    {
        error.clear();
        
        try { return ParseModel(ReadJson(path)); }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return std::nullopt; }
    }
    
    
    // Join .acmodel metadata with its matching .acmesh and validate both.
    std::optional<AcornData::NativeModelAsset> LoadNativeModel(
        const std::filesystem::path& path, std::string& error)
    {
        auto definition = LoadNativeModelDefinition(path, error);
        if (!definition) return std::nullopt;
        
        auto meshes = LoadNativeGeometry(path.parent_path() / definition->geometryFile,
            definition->asset.id, definition->geometryRevision, error);
        if (!meshes)
        {
            error = path.string() + ": " + error; return std::nullopt;
        }
        definition->asset.meshes = std::move(*meshes);
        if (!definition->asset.Validate(error))
        {
            error = path.string() + ": " + error; return std::nullopt;
        }
        return std::move(definition->asset);
    }
    
    
    // Validate the referenced existing geometry before saving metadata only.
    bool SaveNativeModelDefinition(const std::filesystem::path& path,
        const NativeModelDefinition& definition, std::string& error)
    {
        error.clear();
        if (!ValidGeometryName(definition.geometryFile) || definition.geometryRevision == 0)
        { error = "Invalid geometry reference."; return false; }
        
        auto meshes = LoadNativeGeometry(path.parent_path() / definition.geometryFile,
            definition.asset.id, definition.geometryRevision, error);
        if (!meshes) return false;
        
        auto validated = definition.asset;
        validated.meshes = std::move(*meshes);
        if (!validated.Validate(error)) return false;
        
        return WriteJson(path, ModelJson(definition), error);
    }
    
    // Validate the full model, save a new .acmesh revision, then publish .acmodel.
    bool SaveNativeModel(const std::filesystem::path& path,
        const AcornData::NativeModelAsset& asset, std::string& error)
    {
        if (!asset.Validate(error)) return false;
        std::uint64_t revision = 1;
        if (std::filesystem::exists(path))
        {
            auto old = LoadNativeModelDefinition(path, error);
            if (!old || old->asset.id.value != asset.id.value
                || old->geometryRevision == (std::numeric_limits<std::uint64_t>::max)())
            {
                if (error.empty()) error = "Existing model ID differs or revision exhausted.";
                return false;
            }
            revision = old->geometryRevision + 1;
        }
        std::string geometryFile;
        std::filesystem::path geometryPath;
        // A failed previous publication can leave an orphan payload. Do not
        // overwrite it; advance to a new generation instead.
        for (;;)
        {
            std::ostringstream generation;
            generation << std::setw(8) << std::setfill('0') << revision;
            geometryFile = path.stem().string() + ".g" + generation.str() + ".acmesh";
            geometryPath = path.parent_path() / geometryFile;
            
            if (!std::filesystem::exists(geometryPath)) break;
            if (revision == (std::numeric_limits<std::uint64_t>::max)())
            {
                error = "Geometry revision exhausted."; return false;
            }
            ++revision;
        }
        if (!SaveNativeGeometry(geometryPath, asset.id, revision, asset.meshes, error)) return false;
        NativeModelDefinition definition{asset, geometryFile, revision};
        return WriteJson(path, ModelJson(definition), error);
    }
    
    
    // Validate and serialize material values and the albedo texture ID.
    bool SaveNativeMaterial(const std::filesystem::path& path,
        const AcornData::NativeMaterialAsset& asset, std::string& error)
    {
        if (!asset.Validate(error)) return false;
        error.clear();
        
        Json j{{"format", "AcornMaterial"}, {"version", MaterialVersion},
            {"id", IdText(asset.id.value)}, {"name", asset.name},
            {"baseColor", Vec(asset.baseColor)},
            {"vertexColorWeight", asset.vertexColorWeight},
            {"textureTintStrength", asset.textureTintStrength},
            {"albedoTextureId", asset.albedoTexture
                ? Json(IdText(asset.albedoTexture->value)) 
                : Json(nullptr)}};
        
        return WriteJson(path, j, error);
    }

    
    // Parse and validate a material definition; reject legacy image paths.
    std::optional<AcornData::NativeMaterialAsset> LoadNativeMaterial(
        const std::filesystem::path& path, std::string& error)
    {
        error.clear();
        try
        {
            const Json j = ReadJson(path);
            if (j.at("format") != "AcornMaterial" || Assets::ReadUnsignedInteger(j.at("version")) != MaterialVersion)
                throw std::runtime_error("Unsupported material definition version.");
            
            AcornData::NativeMaterialAsset asset;
            asset.id.value = ParseId(j.at("id").get<std::string>());
            asset.name = j.at("name").get<std::string>();
            asset.baseColor = ReadVec3(j.at("baseColor"));
            asset.vertexColorWeight = j.at("vertexColorWeight").get<float>();
            asset.textureTintStrength = j.at("textureTintStrength").get<float>();
            
            if (j.contains("diffuseImagePath"))
                throw std::runtime_error("Legacy diffuseImagePath must be migrated to a texture asset ID.");
            if (!j.at("albedoTextureId").is_null())
                asset.albedoTexture = AcornData::TextureAssetId{
                    ParseId(j.at("albedoTextureId").get<std::string>())};
            if (!asset.Validate(error)) throw std::runtime_error(error);
            
            return asset;
        }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return std::nullopt; }
    }

    
    // Validate and serialize a texture's image path and import settings.
    bool SaveNativeTexture(const std::filesystem::path& path, const AcornData::NativeTextureAsset& asset,
        std::string& error)
    {
        if (!asset.Validate(error)) return false;
        
        const auto& s = asset.settings;
        Json j{{"format", "AcornTexture"}, {"version", Version},
            {"id", IdText(asset.id.value)}, {"name", asset.name},
            {"imagePath", asset.imagePath},
            {"reimportSourcePath", asset.reimportSourcePath
                ? Json(*asset.reimportSourcePath) 
                : Json(nullptr)},
            {"settings", {{"wrapS", TextureSettingName(s.wrapS)},
                {"wrapT", TextureSettingName(s.wrapT)},
                {"minFilter", TextureSettingName(s.minFilter)},
                {"magFilter", TextureSettingName(s.magFilter)},
                {"generateMipmaps", s.generateMipmaps},
                {"flipVertically", s.flipVertically}}}};
        error.clear();
        
        return WriteJson(path, j, error);
    }

    
    // Parse and validate texture metadata without loading image pixels.
    std::optional<AcornData::NativeTextureAsset> LoadNativeTexture(const std::filesystem::path& path,
        std::string& error)
    {
        error.clear();
        try
        {
            const Json j = ReadJson(path);
            if (j.at("format") != "AcornTexture" || Assets::ReadUnsignedInteger(j.at("version")) != Version)
                throw std::runtime_error("Unsupported texture definition version.");
            
            AcornData::NativeTextureAsset asset;
            asset.id.value = ParseId(j.at("id").get<std::string>());
            asset.name = j.at("name").get<std::string>();
            asset.imagePath = j.at("imagePath").get<std::string>();
            if (!j.at("reimportSourcePath").is_null())
                asset.reimportSourcePath = j.at("reimportSourcePath").get<std::string>();
            
            const auto& s = j.at("settings");
            asset.settings.wrapS = ReadTextureSetting<AcornData::TextureWrap>(s.at("wrapS"),
                {{"repeat", AcornData::TextureWrap::Repeat}, {"mirroredRepeat", AcornData::TextureWrap::MirroredRepeat},
                    {"clampToEdge", AcornData::TextureWrap::ClampToEdge}});
            asset.settings.wrapT = ReadTextureSetting<AcornData::TextureWrap>(s.at("wrapT"),
                {{"repeat", AcornData::TextureWrap::Repeat}, {"mirroredRepeat", AcornData::TextureWrap::MirroredRepeat},
                    {"clampToEdge", AcornData::TextureWrap::ClampToEdge}});
            asset.settings.minFilter = ReadTextureSetting<AcornData::TextureMinFilter>(s.at("minFilter"),
                {{"nearest", AcornData::TextureMinFilter::Nearest}, {"linear", AcornData::TextureMinFilter::Linear},
                    {"nearestMipmapNearest", AcornData::TextureMinFilter::NearestMipmapNearest},
                    {"linearMipmapNearest", AcornData::TextureMinFilter::LinearMipmapNearest},
                    {"nearestMipmapLinear", AcornData::TextureMinFilter::NearestMipmapLinear},
                    {"linearMipmapLinear", AcornData::TextureMinFilter::LinearMipmapLinear}});
            asset.settings.magFilter = ReadTextureSetting<AcornData::TextureMagFilter>(s.at("magFilter"),
                {{"nearest", AcornData::TextureMagFilter::Nearest}, {"linear", AcornData::TextureMagFilter::Linear}});
            asset.settings.generateMipmaps = s.at("generateMipmaps").get<bool>();
            asset.settings.flipVertically = s.at("flipVertically").get<bool>();
            
            if (!asset.Validate(error)) throw std::runtime_error(error);
            return asset;
        }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return std::nullopt; }
    }
    
    
}
