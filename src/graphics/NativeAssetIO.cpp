#include "NativeAssetIO.h"

// Project headers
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
    constexpr std::uintmax_t MaxDefinitionBytes = 8'388'608;
    constexpr std::size_t MaxNodes = 100'000;
    
    
    std::string IdText(AcornData::AssetId id)
    {
        std::ostringstream out;
        out << std::hex << std::setfill('0') << std::setw(16) << id.high
            << '-' << std::setw(16) << id.low;
        return out.str();
    }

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
    
    Json Vec3(glm::vec3 v) { return Json::array({v.x, v.y, v.z}); }
    Json Quat(glm::quat q) { return Json::array({q.w, q.x, q.y, q.z}); }

    glm::vec3 ReadVec3(const Json& a)
    {
        if (!a.is_array() || a.size() != 3)
            { throw std::runtime_error("Expected a three-number vector."); }
        
        glm::vec3 v{a[0].get<float>(), a[1].get<float>(), a[2].get<float>()};
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
            { throw std::runtime_error("Non-finite vector."); }
        
        return v;
    }
    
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
    
    Json Pose(const ECS::Transform& p)
    {
        return Json{{"position", Vec3(p.GetPosition())},
            {"orientation", Quat(p.GetOrientation())}, {"scale", Vec3(p.GetScale())}};
    }

    ECS::Transform ReadPose(const Json& j)
    {
        return ECS::Transform::FromOrientation(
            ReadVec3(j.at("position")), ReadQuat(j.at("orientation")), ReadVec3(j.at("scale")));
    }

    bool ValidGeometryName(const std::filesystem::path& file)
    {
        return !file.empty() && file.filename() == file
            && file.extension() == ".acmesh" && file != "." && file != "..";
    }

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
        j["reimport"] = asset.reimportSourcePath
            ? Json{{"source", *asset.reimportSourcePath}, {"flipUVs", asset.reimportFlipUVs}}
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
                {"parentIndex", node.parentIndex ? Json(*node.parentIndex) : Json(nullptr)},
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
    
    
    
    Assets::NativeModelDefinition ParseModel(const Json& j)
    {
        if (j.at("format") != "AcornModel" || j.at("version") != Version)
           {  throw std::runtime_error("Unsupported model definition version."); }
        
        Assets::NativeModelDefinition definition;
        auto& a = definition.asset;
        a.id.value = ParseId(j.at("id").get<std::string>());
        if (!a.id.value.IsAssigned()) throw std::runtime_error("Unassigned model ID.");
        
        a.name = j.at("name").get<std::string>();
        const auto& g = j.at("geometry");
        definition.geometryFile = g.at("file").get<std::string>();
        definition.geometryRevision = g.at("revision").get<std::uint64_t>();
        if (!ValidGeometryName(definition.geometryFile) || definition.geometryRevision == 0)
            throw std::runtime_error("Unsafe or missing geometry reference.");
        
        if (!j.at("reimport").is_null())
        {
            a.reimportSourcePath = j.at("reimport").at("source").get<std::string>();
            a.reimportFlipUVs = j.at("reimport").at("flipUVs").get<bool>();
        }
        
        a.orientationCorrection = ReadQuat(j.at("orientationCorrection"));
        a.defaultInstanceTransform = ReadPose(j.at("defaultInstanceTransform"));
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
            slot.slotId = s.at("slotId").get<std::uint64_t>();
            slot.name = s.at("name").get<std::string>();
            slot.defaultMaterial.value = ParseId(s.at("defaultMaterial").get<std::string>());
            a.materialSlots.push_back(std::move(slot));
        }        
        for (const auto& n : nodes)
        {
            AcornData::NativeModelNode node;
            node.nodeId = n.at("nodeId").get<std::uint64_t>();
            node.name = n.at("name").get<std::string>();
            if (!n.at("parentIndex").is_null())
            {
                node.parentIndex = n.at("parentIndex").get<std::size_t>();
            }
            
            node.localTransform = ReadPose(n.at("localTransform"));
            const auto& parts = n.at("parts");
            if (!parts.is_array() || parts.size() > 10'000'000)
            {
                throw std::runtime_error("Invalid parts array size.");
            }
            for (const auto& p : parts)
            {
                node.parts.push_back({p.at("meshIndex").get<std::size_t>(),
                    p.at("materialSlotId").get<std::uint64_t>()});
            }
            a.nodes.push_back(std::move(node));
        }
        
        return definition;
    }
    
    
}






namespace Assets
{
    
    
    std::optional<NativeAssetHeader> ReadNativeAssetHeader(
        const std::filesystem::path& path, std::string& error)
    {
        error.clear();
        try
        {
            const Json j = ReadJson(path);
            const std::string format = j.at("format").get<std::string>();
            if (j.at("version") != Version) throw std::runtime_error("Unsupported version.");
            
            NativeAssetKind kind;
            if (format == "AcornModel") kind = NativeAssetKind::Model;
            else if (format == "AcornMaterial") kind = NativeAssetKind::Material;
            else throw std::runtime_error("Unknown asset kind.");
            
            const auto id = ParseId(j.at("id").get<std::string>());
            if (!id.IsAssigned()) throw std::runtime_error("Unassigned asset ID.");
            
            NativeAssetHeader h{kind, id, Version, j.at("name").get<std::string>()};
            if (kind == NativeAssetKind::Model)
                h.geometryRevision = j.at("geometry").at("revision").get<std::uint64_t>();
            
            return h;
        }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return std::nullopt; }
    }
    
    
    std::optional<NativeModelDefinition> LoadNativeModelDefinition(
        const std::filesystem::path& path, std::string& error)
    {
        error.clear();
        
        try { return ParseModel(ReadJson(path)); }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return std::nullopt; }
    }
    
    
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

    
    bool SaveNativeMaterial(const std::filesystem::path& path,
        const AcornData::NativeMaterialAsset& asset, std::string& error)
    {
        if (!asset.Validate(error)) return false;
        error.clear();
        Json j{{"format", "AcornMaterial"}, {"version", Version},
            {"id", IdText(asset.id.value)}, {"name", asset.name},
            {"baseColor", Vec3(asset.baseColor)},
            {"vertexColorWeight", asset.vertexColorWeight},
            {"textureTintStrength", asset.textureTintStrength},
            {"diffuseImagePath", asset.diffuseImagePath
                ? Json(*asset.diffuseImagePath) : Json(nullptr)}};
        return WriteJson(path, j, error);
    }

    std::optional<AcornData::NativeMaterialAsset> LoadNativeMaterial(
        const std::filesystem::path& path, std::string& error)
    {
        error.clear();
        try
        {
            const Json j = ReadJson(path);
            if (j.at("format") != "AcornMaterial" || j.at("version") != Version)
                throw std::runtime_error("Unsupported material definition version.");
            AcornData::NativeMaterialAsset asset;
            asset.id.value = ParseId(j.at("id").get<std::string>());
            asset.name = j.at("name").get<std::string>();
            asset.baseColor = ReadVec3(j.at("baseColor"));
            asset.vertexColorWeight = j.at("vertexColorWeight").get<float>();
            asset.textureTintStrength = j.at("textureTintStrength").get<float>();
            if (!j.at("diffuseImagePath").is_null())
                asset.diffuseImagePath = j.at("diffuseImagePath").get<std::string>();
            if (!asset.Validate(error)) throw std::runtime_error(error);
            return asset;
        }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return std::nullopt; }
    }

    
}
