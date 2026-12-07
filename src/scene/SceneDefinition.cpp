// Platform headers
#ifdef _WIN32
#include <windows.h>        // Before GLAD headers brought in by SceneDefinition.h.
#endif

// need to have this under windows to avoid a:  Warning C4005 : 'APIENTRY': macro redefinition   from GLAD being included before windows 
#include "SceneDefinition.h"

// Project headers 
#include "serialization/JsonNumbers.h"
#include "serialization/JsonWrite.h"

// Standard libraries 
#include <charconv>
#include <cmath>
#include <fstream>
#include <limits>
#include <unordered_set>
#include <stdexcept>

// Third-party libraries
#include <nlohmann/json.hpp>




namespace 
{
    using Json = nlohmann::json;
    constexpr std::uintmax_t MaxFileBytes = 8'388'608;
    constexpr std::size_t MaxPlacements = 100'000;
    
    using Serialization::IdText;
    using Serialization::Vec;
    using Serialization::Quat;
    using Serialization::Pose;
    
    
    AcornData::AssetId ReadId(const Json& value)
    {
        const auto text = value.get<std::string>();
        if (text.size() != 33 || text[16] != '-') throw std::runtime_error("Invalid asset ID.");
        AcornData::AssetId id;
        const auto first = std::from_chars(text.data(), text.data() + 16, id.high, 16);
        const auto second = std::from_chars(text.data() + 17, text.data() + 33, id.low, 16);
        
        if (first.ec != std::errc{} || first.ptr != text.data() + 16
            || second.ec != std::errc{} || second.ptr != text.data() + 33
            || !id.IsAssigned())
        {
            throw std::runtime_error("Invalid asset ID.");
        }

        return id;
    }
    
    glm::vec3 ReadVec(const Json& j)
    {
        if (!j.is_array() || j.size() != 3) throw std::runtime_error("Expected vec3.");
        
        glm::vec3 v{j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
            throw std::runtime_error("Non-finite vec3.");
        return v;
    }
    
    glm::quat ReadQuat(const Json& j)
    {
        if (!j.is_array() || j.size() != 4) throw std::runtime_error("Expected quaternion.");
        
        glm::quat q{j[0].get<float>(), j[1].get<float>(), j[2].get<float>(), j[3].get<float>()};
        const float length2 = glm::dot(q, q);
        if (!std::isfinite(length2) || length2 <= 1e-12f)
            throw std::runtime_error("Invalid quaternion.");
        return glm::normalize(q);
    }
    
    ECS::Transform ReadPose(const Json& j)
    {
        auto scale = ReadVec(j.at("scale"));
        if (scale.x == 0 || scale.y == 0 || scale.z == 0)
            throw std::runtime_error("Zero transform scale.");
        return ECS::Transform::FromOrientation(ReadVec(j.at("position")), ReadQuat(j.at("orientation")), scale);
    }
    
    Json Instance(const AcornData::NativeModelInstance& m)
    {
        Json j{{"assetId", IdText(m.asset.value)}, {"visible", m.visible},
            {"lightingRequested", m.lightingRequested}, {"nodeOverrides", Json::array()},
            {"materialOverrides", Json::array()}};
        for (const auto& overrideValue : m.nodeOverrides)
        {
            j["nodeOverrides"].push_back({{"nodeId", overrideValue.nodeId},
                {"pose", Pose(overrideValue.pose)}});
        }
        for (const auto& overrideValue : m.materialOverrides)
        {
            j["materialOverrides"].push_back({{"slotId", overrideValue.slotId},
                {"materialId", IdText(overrideValue.material.value)}});
        }
        return j;
    }
    
    AcornData::NativeModelInstance ReadInstance(const Json& j)
    {
        AcornData::NativeModelInstance model;
        model.asset.value = ReadId(j.at("assetId"));
        model.visible = j.at("visible").get<bool>();
        model.lightingRequested = j.at("lightingRequested").get<bool>();
        const auto& nodes = j.at("nodeOverrides");
        const auto& materials = j.at("materialOverrides");
        if (!nodes.is_array() || !materials.is_array()
            || nodes.size() > MaxPlacements || materials.size() > MaxPlacements)
        {
            throw std::runtime_error("Invalid override array.");
        }
        for (const auto& value : nodes)
        {
            model.nodeOverrides.push_back({Assets::ReadUnsignedInteger(value.at("nodeId")),
                ReadPose(value.at("pose"))});
        }
        for (const auto& value : materials)
        {
            model.materialOverrides.push_back({Assets::ReadUnsignedInteger(value.at("slotId")),
                {ReadId(value.at("materialId"))}});
        }
        return model;
    }
    
    Json Arm(const ECS::SpringArm& arm)
    {
        const auto& settings = arm.settings; 
        const auto& lag = arm.lag;
        return Json{{"length", arm.length}, {"targetOffsetWorld", Vec(arm.targetOffsetWorld)},
            {"socketOffsetLocal", Vec(arm.socketOffsetLocal)},
            {"settings", {{"inheritTargetRotation", settings.bInheritTargetRotation},
                {"inheritanceMode", static_cast<int>(settings.inheritanceMode)},
                {"inheritPitch", settings.bInheritPitch}, {"inheritYaw", settings.bInheritYaw},
                {"inheritRoll", settings.bInheritRoll}, {"mountRotation", static_cast<int>(settings.mountRotation)},
                {"movementMode", static_cast<int>(settings.movementMode)}, {"aimMode", static_cast<int>(settings.aimMode)},
                {"orbitDrive", static_cast<int>(settings.orbitDrive)},
                {"orbitDegreesPerSecond", settings.orbitDegreesPerSecond}}},
            {"lag", {{"positionEnabled", lag.enableCameraLag},
                {"rotationEnabled", lag.enableCameraRotationLag}, {"positionSpeed", lag.cameraLagSpeed},
                {"rotationSpeed", lag.cameraRotationLagSpeed}, {"maxDistance", lag.cameraLagMaxDistance}}}};
    }
    
    ECS::SpringArm ReadArm(const Json& j)
    {
        ECS::SpringArm arm;
        arm.length = j.at("length").get<float>();
        arm.targetOffsetWorld = ReadVec(j.at("targetOffsetWorld"));
        arm.socketOffsetLocal = ReadVec(j.at("socketOffsetLocal"));
        const auto& s = j.at("settings"); auto& settings = arm.settings;
        settings.bInheritTargetRotation = s.at("inheritTargetRotation").get<bool>();
        settings.inheritanceMode = static_cast<CameraInheritanceMode>(Assets::ReadEnumInteger(s.at("inheritanceMode")));
        settings.bInheritPitch = s.at("inheritPitch").get<bool>();
        settings.bInheritYaw = s.at("inheritYaw").get<bool>();
        settings.bInheritRoll = s.at("inheritRoll").get<bool>();
        settings.mountRotation = static_cast<CameraMountRotation>(Assets::ReadEnumInteger(s.at("mountRotation")));
        settings.movementMode = static_cast<CameraMovementMode>(Assets::ReadEnumInteger(s.at("movementMode")));
        settings.aimMode = static_cast<CameraAimMode>(Assets::ReadEnumInteger(s.at("aimMode")));
        settings.orbitDrive = static_cast<CameraOrbitDrive>(Assets::ReadEnumInteger(s.at("orbitDrive")));
        settings.orbitDegreesPerSecond = s.at("orbitDegreesPerSecond").get<float>();
        const auto& l = j.at("lag"); auto& lag = arm.lag;
        lag.enableCameraLag = l.at("positionEnabled").get<bool>();
        lag.enableCameraRotationLag = l.at("rotationEnabled").get<bool>();
        lag.cameraLagSpeed = l.at("positionSpeed").get<float>();
        lag.cameraRotationLagSpeed = l.at("rotationSpeed").get<float>();
        lag.cameraLagMaxDistance = l.at("maxDistance").get<float>();
        
        if (!std::isfinite(arm.length) || arm.length < 0
            || !std::isfinite(settings.orbitDegreesPerSecond)
            || !std::isfinite(lag.cameraLagSpeed) || lag.cameraLagSpeed < 0
            || !std::isfinite(lag.cameraRotationLagSpeed) || lag.cameraRotationLagSpeed < 0
            || !std::isfinite(lag.cameraLagMaxDistance) || lag.cameraLagMaxDistance < 0
            || static_cast<int>(settings.inheritanceMode) < 0 || static_cast<int>(settings.inheritanceMode) > 1
            || static_cast<int>(settings.mountRotation) < 0 || static_cast<int>(settings.mountRotation) > 1
            || static_cast<int>(settings.movementMode) < 0 || static_cast<int>(settings.movementMode) > 2
            || static_cast<int>(settings.aimMode) < 0 || static_cast<int>(settings.aimMode) > 3
            || static_cast<int>(settings.orbitDrive) < 0 || static_cast<int>(settings.orbitDrive) > 1)
        {
            throw std::runtime_error("Invalid spring arm settings.");
        }
        return arm;
    }
    
    Json Projection(const Rendering::ProjectionSettings& p)
    { 
        return Json{{"type", static_cast<int>(p.projectionType)}, {"fov", p.verticalFovDegrees},
        {"orthographicHeight", p.orthographicHeight}, {"near", p.nearPlane}, {"far", p.farPlane}}; 
    }
    
    Rendering::ProjectionSettings ReadProjection(const Json& j)
    {
        Rendering::ProjectionSettings project;
        project.projectionType = static_cast<Rendering::ProjectionType>(Assets::ReadEnumInteger(j.at("type")));
        project.verticalFovDegrees = j.at("fov").get<float>();
        project.orthographicHeight = j.at("orthographicHeight").get<float>();
        project.nearPlane = j.at("near").get<float>(); project.farPlane = j.at("far").get<float>();
        
        if (static_cast<int>(project.projectionType) < 0 || static_cast<int>(project.projectionType) > 1
            || !std::isfinite(project.nearPlane) || !std::isfinite(project.farPlane)
            || project.nearPlane <= 0 || project.farPlane <= project.nearPlane
            || !std::isfinite(project.verticalFovDegrees) || project.verticalFovDegrees <= 0 || project.verticalFovDegrees >= 180
            || !std::isfinite(project.orthographicHeight) || project.orthographicHeight <= 0)
        {
            throw std::runtime_error("Invalid camera projection.");
        }
        return project;
    }
    
    Json SceneJson(const AcornData::SceneDefinition& scene)
    {
        Json j{{"format", "AcornScene"}, {"version", 2}, {"name", scene.name},
            {"backgroundColor", Vec(scene.backgroundColor)},
            {"viewLayout", static_cast<int>(scene.viewLayout)},
            {"goalPosition", scene.goalPosition ? Vec(*scene.goalPosition) : Json(nullptr)},
            {"goalRadius", scene.goalRadius}, {"models", Json::array()},
            {"players", Json::array()}};
        
        for (const auto& model : scene.models)
        {
            j["models"].push_back({{"placementId", model.placementId}, {"name", model.name}, {"pose", Pose(model.pose)},
                {"model", Instance(model.model)}});
        }
        for (const auto& player : scene.players)
        {
            j["players"].push_back({{"placementId", player.placementId}, {"name", player.name}, {"pose", Pose(player.pose)},
                {"moveSpeed", player.settings.moveSpeed}, {"lookSpeed", player.settings.lookSpeed},
                {"eyeOffset", Vec(player.settings.eyeOffset)},
                {"invertHorizontal", player.settings.lookControls.bInvertHorizontal},
                {"invertVertical", player.settings.lookControls.bInvertVertical},
                {"arm", Arm(player.arm)}, {"armMount", Pose(player.armMount)},
                {"projection", Projection(player.projection)}, {"enabled", player.enabled},
                {"backgroundColor", Vec(player.backgroundColor)},
                {"bodyModel", player.bodyModel ? Instance(*player.bodyModel) : Json(nullptr)},
                {"bodyLocal", Pose(player.bodyLocal)}});
        }
        return j;
    }
    
    AcornData::SceneDefinition ParseScene(const Json& j)
    {
        const auto version = Assets::ReadUnsignedInteger(j.at("version"));
        if (j.at("format") != "AcornScene" || (version != 1 && version != 2))
            throw std::runtime_error("Unsupported scene format/version.");
        
        AcornData::SceneDefinition scene;
        scene.name = j.at("name").get<std::string>();
        scene.backgroundColor = ReadVec(j.at("backgroundColor"));
        const int layout = Assets::ReadEnumInteger(j.at("viewLayout"));
        if (layout < 0 || layout > 2) throw std::runtime_error("Invalid scene view layout.");
        scene.viewLayout = static_cast<AcornData::SceneViewLayout>(layout);
        
        if (!j.at("goalPosition").is_null())
            scene.goalPosition = ReadVec(j.at("goalPosition"));
        scene.goalRadius = j.at("goalRadius").get<float>();
        if (!std::isfinite(scene.goalRadius) || scene.goalRadius <= 0)
            throw std::runtime_error("Invalid scene goal radius.");
        
        const auto& models = j.at("models"); const auto& players = j.at("players");
        if (!models.is_array() || !players.is_array()
            || models.size() > MaxPlacements || players.size() > MaxPlacements)
        {
            throw std::runtime_error("Invalid placement arrays.");
        }
        for (const auto& value : models)
        {
            scene.models.push_back({0, value.at("name").get<std::string>(),
                ReadPose(value.at("pose")), ReadInstance(value.at("model"))});
            if (version == 2)
                scene.models.back().placementId = Assets::ReadUnsignedInteger(value.at("placementId"));
        }

        for (const auto& value : players)
        {
            AcornData::PlayerPlacement player;
            
            if (version == 2)
                player.placementId = Assets::ReadUnsignedInteger(value.at("placementId"));
            
            player.name = value.at("name").get<std::string>(); player.pose = ReadPose(value.at("pose"));
            player.settings.moveSpeed = value.at("moveSpeed").get<float>();
            player.settings.lookSpeed = value.at("lookSpeed").get<float>();
            player.settings.eyeOffset = ReadVec(value.at("eyeOffset"));
            player.settings.lookControls.bInvertHorizontal = value.at("invertHorizontal").get<bool>();
            player.settings.lookControls.bInvertVertical = value.at("invertVertical").get<bool>();
            player.arm = ReadArm(value.at("arm")); player.armMount = ReadPose(value.at("armMount"));
            player.projection = ReadProjection(value.at("projection"));
            player.enabled = value.at("enabled").get<bool>();
            player.backgroundColor = ReadVec(value.at("backgroundColor"));
            if (!value.at("bodyModel").is_null()) player.bodyModel = ReadInstance(value.at("bodyModel"));
            player.bodyLocal = ReadPose(value.at("bodyLocal"));
            if (!std::isfinite(player.settings.moveSpeed) || player.settings.moveSpeed < 0
                || !std::isfinite(player.settings.lookSpeed) || player.settings.lookSpeed < 0)
                throw std::runtime_error("Invalid player settings.");
            scene.players.push_back(std::move(player));
        }
        if (version == 2)
        {
            for (const auto& model : scene.models)
                if (model.placementId == 0) throw std::runtime_error("Missing model placement ID.");
            for (const auto& player : scene.players)
                if (player.placementId == 0) throw std::runtime_error("Missing player placement ID.");
        }
        
        std::string idError;
        if (!AcornData::PreparePlacementIds(scene, idError)) throw std::runtime_error(idError);
        return scene;
    }
    
}





namespace AcornData
{
    ModelPlacement NewModelPlacement(const NativeModelAsset& asset, std::string name)
    {
        ModelPlacement placement;
        placement.name = std::move(name);
        placement.pose = asset.defaultInstanceTransform;
        placement.model.asset = asset.id;
        return placement;
    }

    bool PreparePlacementIds(SceneDefinition& scene, std::string& error)
    {
        error.clear();
        
        std::unordered_set<std::uint64_t> used;
        std::uint64_t next = 1;
        auto registerId = [&](std::uint64_t id)
        {
            if (id == 0) return true;
            if (!used.insert(id).second) { error = "Duplicate scene placement ID."; return false; }
            if (id >= next && id != (std::numeric_limits<std::uint64_t>::max)()) next = id + 1;
            return true;
        };
        
        for (const auto& model : scene.models) if (!registerId(model.placementId)) return false;
        for (const auto& player : scene.players) if (!registerId(player.placementId)) return false;
        auto assign = [&](std::uint64_t& id)
        {
            if (id != 0) return true;
            while (used.contains(next) && next != (std::numeric_limits<std::uint64_t>::max)()) ++next;
            if (used.contains(next)) { error = "Scene placement IDs exhausted."; return false; }
            id = next;
            used.insert(next);
            if (next != (std::numeric_limits<std::uint64_t>::max)()) ++next;
            return true;
        };
        for (auto& model : scene.models) if (!assign(model.placementId)) return false;
        for (auto& player : scene.players) if (!assign(player.placementId)) return false;
        
        return true;
    }
}






namespace SceneDefinitionIO
{
    
    bool Read(const std::filesystem::path& path, AcornData::SceneDefinition& output, std::string& error)
    {
        error.clear();
        
        try
        {
            std::error_code ec;
            const auto bytes = std::filesystem::file_size(path, ec);
            if (ec || bytes > MaxFileBytes) throw std::runtime_error("Scene missing or too large.");
            std::ifstream in(path);
            if (!in) throw std::runtime_error("Cannot open scene.");
            auto proposed = ParseScene(Json::parse(in));
            output = std::move(proposed);
            return true;
        }
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return false; }
    }

    
    bool Write(const std::filesystem::path& path, const AcornData::SceneDefinition& definition, std::string& error)
    {
        error.clear();
        try
        {
            const Json j = SceneJson(definition);
            (void)ParseScene(j); // Apply the same structural checks as the reader.
            const std::string contents = j.dump(2) + '\n';
            if (contents.size() > MaxFileBytes)
                throw std::runtime_error("Scene exceeds file size limit.");
            
            auto temporary = path; temporary += ".tmp";
            std::ofstream out(temporary, std::ios::trunc);
            if (!out) throw std::runtime_error("Cannot create scene temporary file.");
            out << contents; out.flush(); const bool complete = out.good(); out.close();
            
            if (!complete) throw std::runtime_error("Cannot finish scene file.");
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), path.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Cannot publish scene file.");
#else
            std::filesystem::rename(temporary, path);
#endif
            return true;
        }
        
        catch (const std::exception& e)
        { error = path.string() + ": " + e.what(); return false; }
    }
    
    
}
