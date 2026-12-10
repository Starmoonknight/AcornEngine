#include "SceneDefinition.h"

// Project headers 
#include "serialization/JsonNumbers.h"
#include "serialization/JsonWrite.h"
#include "serialization/JsonRead.h"

// Standard libraries 
#include <charconv>
#include <cmath>
#include <fstream>
#include <limits>
#include <unordered_set>
#include <stdexcept>

// Third-party libraries
//#include <glm/glm.hpp>                // add these?
//#include <glm/gtc/quaternion.hpp>     // add these? 
#include <flecs.h>
#include <nlohmann/json.hpp>


// NOTE: 
//      Look into moving read and write definitions of components away from scene to where each is defined?  
//      For example these migh go into the springarm settings/data; 
//          - ECS::SpringArm ReadArm(const Json& j)
//          - Json Arm(const ECS::SpringArm& arm)
//
//      They might be needed for an asset editor tab and not in a scene? 
//      Should the generic ones like ReadId, ReadVec and ReadQuat go into an AcornsData script? 
//          Both the NativeAssetIO.cpp and this script have a function:     glm::quat ReadQuat(const Json& j)
//          and they need to be the same in the future as well.
//         Yep, should move over to serialization folder 
//
//      Or the SceneDefinition might use the NativeAssetsIO more? 




namespace 
{
    constexpr std::size_t MaxPlacements = 100'000;
    
    using Serialization::Json;
    
    using Serialization::ReadId_FromJson;
    using Serialization::ReadVec3_FromJson;
    using Serialization::ReadPose_FromJson;
    
    using Serialization::Id_ToJson;
    using Serialization::Vec3_ToJson;
    using Serialization::Quat_ToJson;
    using Serialization::Pose_ToJson;
    
    
    
    // move to the JsonWrite? or to a model data?   
    Json Instance(const AcornData::NativeModelInstance& m)
    {
        Json j{{"assetId", Id_ToJson(m.asset.value)}, {"visible", m.visible},
            {"lightingRequested", m.lightingRequested}, {"nodeOverrides", Json::array()},
            {"materialOverrides", Json::array()}};
        for (const auto& overrideValue : m.nodeOverrides)
        {
            j["nodeOverrides"].push_back({{"nodeId", overrideValue.nodeId},
                {"pose", Pose_ToJson(overrideValue.pose)}});
        }
        for (const auto& overrideValue : m.materialOverrides)
        {
            j["materialOverrides"].push_back({{"slotId", overrideValue.slotId},
                {"materialId", Id_ToJson(overrideValue.material.value)}});
        }
        return j;
    }
    
    // move to the JsonRead? or to a model data?  
    AcornData::NativeModelInstance ReadInstance(const Json& j)
    {
        AcornData::NativeModelInstance model;
        model.asset.value = ReadId_FromJson(j.at("assetId"));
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
            model.nodeOverrides.push_back({Serialization::ReadUnsignedInteger(value.at("nodeId")),
                ReadPose_FromJson(value.at("pose"))});
        }
        for (const auto& value : materials)
        {
            model.materialOverrides.push_back({Serialization::ReadUnsignedInteger(value.at("slotId")),
                {ReadId_FromJson(value.at("materialId"))}});
        }
        return model;
    }
    
    
    // move to the JsonWrite? or to a arm data? 
    Json Arm(const ECS::SpringArm& arm)
    {
        const auto& settings = arm.settings; 
        const auto& lag = arm.lag;
        return Json{{"length", arm.length}, {"targetOffsetWorld", Vec3_ToJson(arm.targetOffsetWorld)},
            {"socketOffsetLocal", Vec3_ToJson(arm.socketOffsetLocal)},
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
    
    // move to the JsonRead? or to a arm data? 
    ECS::SpringArm ReadArm(const Json& j)
    {
        ECS::SpringArm arm;
        arm.length = j.at("length").get<float>();
        arm.targetOffsetWorld = ReadVec3_FromJson(j.at("targetOffsetWorld"));
        arm.socketOffsetLocal = ReadVec3_FromJson(j.at("socketOffsetLocal"));
        const auto& s = j.at("settings"); auto& settings = arm.settings;
        settings.bInheritTargetRotation = s.at("inheritTargetRotation").get<bool>();
        settings.inheritanceMode = static_cast<CameraInheritanceMode>(Serialization::ReadEnumInteger(s.at("inheritanceMode")));
        settings.bInheritPitch = s.at("inheritPitch").get<bool>();
        settings.bInheritYaw = s.at("inheritYaw").get<bool>();
        settings.bInheritRoll = s.at("inheritRoll").get<bool>();
        settings.mountRotation = static_cast<CameraMountRotation>(Serialization::ReadEnumInteger(s.at("mountRotation")));
        settings.movementMode = static_cast<CameraMovementMode>(Serialization::ReadEnumInteger(s.at("movementMode")));
        settings.aimMode = static_cast<CameraAimMode>(Serialization::ReadEnumInteger(s.at("aimMode")));
        settings.orbitDrive = static_cast<CameraOrbitDrive>(Serialization::ReadEnumInteger(s.at("orbitDrive")));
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
    
    // move to the JsonWrite? or to a settings data? 
    Json Projection(const Rendering::ProjectionSettings& p)
    { 
        return Json{{"type", static_cast<int>(p.projectionType)}, {"fov", p.verticalFovDegrees},
        {"orthographicHeight", p.orthographicHeight}, {"near", p.nearPlane}, {"far", p.farPlane}}; 
    }
    
    // move to the JsonRead? or to a settings data? 
    Rendering::ProjectionSettings ReadProjection(const Json& j)
    {
        Rendering::ProjectionSettings project;
        project.projectionType = static_cast<Rendering::ProjectionType>(Serialization::ReadEnumInteger(j.at("type")));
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
    
    
    // stays here
    Json SceneJson(const AcornData::SceneDefinition& scene)
    {
        Json j{{"format", "AcornScene"}, {"version", 2}, {"name", scene.name},
            {"backgroundColor", Vec3_ToJson(scene.backgroundColor)},
            {"viewLayout", static_cast<int>(scene.viewLayout)},
            {"goalPosition", scene.goalPosition ? Vec3_ToJson(*scene.goalPosition) : Json(nullptr)},
            {"goalRadius", scene.goalRadius}, {"models", Json::array()},
            {"players", Json::array()}};
        
        for (const auto& model : scene.models)
        {
            j["models"].push_back({{"placementId", model.placementId}, {"name", model.name}, {"pose", Pose_ToJson(model.pose)},
                {"model", Instance(model.model)}});
        }
        for (const auto& player : scene.players)
        {
            j["players"].push_back({{"placementId", player.placementId}, {"name", player.name}, {"pose", Pose_ToJson(player.pose)},
                {"moveSpeed", player.settings.moveSpeed}, {"lookSpeed", player.settings.lookSpeed},
                {"eyeOffset", Vec3_ToJson(player.settings.eyeOffset)},
                {"invertHorizontal", player.settings.lookControls.bInvertHorizontal},
                {"invertVertical", player.settings.lookControls.bInvertVertical},
                {"arm", Arm(player.arm)}, {"armMount", Pose_ToJson(player.armMount)},
                {"projection", Projection(player.projection)}, {"enabled", player.enabled},
                {"backgroundColor", Vec3_ToJson(player.backgroundColor)},
                {"bodyModel", player.bodyModel ? Instance(*player.bodyModel) : Json(nullptr)},
                {"bodyLocal", Pose_ToJson(player.bodyLocal)}});
        }
        return j;
    }
    
    // stays here
    AcornData::SceneDefinition ParseScene(const Json& j)
    {
        const auto version = Serialization::ReadUnsignedInteger(j.at("version"));
        if (j.at("format") != "AcornScene" || (version != 1 && version != 2))
            throw std::runtime_error("Unsupported scene format/version.");
        
        AcornData::SceneDefinition scene;
        scene.name = j.at("name").get<std::string>();
        scene.backgroundColor = ReadVec3_FromJson(j.at("backgroundColor"));
        const int layout = Serialization::ReadEnumInteger(j.at("viewLayout"));
        if (layout < 0 || layout > 2) throw std::runtime_error("Invalid scene view layout.");
        scene.viewLayout = static_cast<AcornData::SceneViewLayout>(layout);
        
        if (!j.at("goalPosition").is_null())
            scene.goalPosition = ReadVec3_FromJson(j.at("goalPosition"));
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
                ReadPose_FromJson(value.at("pose")), ReadInstance(value.at("model"))});
            if (version == 2)
                scene.models.back().placementId = Serialization::ReadUnsignedInteger(value.at("placementId"));
        }

        for (const auto& value : players)
        {
            AcornData::PlayerPlacement player;
            
            if (version == 2)
                player.placementId = Serialization::ReadUnsignedInteger(value.at("placementId"));
            
            player.name = value.at("name").get<std::string>(); player.pose = ReadPose_FromJson(value.at("pose"));
            player.settings.moveSpeed = value.at("moveSpeed").get<float>();
            player.settings.lookSpeed = value.at("lookSpeed").get<float>();
            player.settings.eyeOffset = ReadVec3_FromJson(value.at("eyeOffset"));
            player.settings.lookControls.bInvertHorizontal = value.at("invertHorizontal").get<bool>();
            player.settings.lookControls.bInvertVertical = value.at("invertVertical").get<bool>();
            player.arm = ReadArm(value.at("arm")); player.armMount = ReadPose_FromJson(value.at("armMount"));
            player.projection = ReadProjection(value.at("projection"));
            player.enabled = value.at("enabled").get<bool>();
            player.backgroundColor = ReadVec3_FromJson(value.at("backgroundColor"));
            if (!value.at("bodyModel").is_null()) player.bodyModel = ReadInstance(value.at("bodyModel"));
            player.bodyLocal = ReadPose_FromJson(value.at("bodyLocal"));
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
    
    ModelPlacement NewModelPlacement(const NativeModelAsset& asset, std::string name)
    {
        ModelPlacement placement;
        placement.name = std::move(name);
        placement.pose = asset.defaultInstanceTransform;
        placement.model.asset = asset.id;
        return placement;
    }
    
}






namespace SceneDefinitionIO
{
    
    bool Read(const std::filesystem::path& path, AcornData::SceneDefinition& output, std::string& error)
    {
        error.clear();
        try
        {
            AcornData::SceneDefinition proposed = ParseScene(Serialization::ReadJsonFile(path));
            output = std::move(proposed);
            return true;
        }
        catch (const std::exception& e)
        {
            error = path.string() + ": " + e.what(); 
            return false;
        }
    }
    
    
    bool Write(const std::filesystem::path& path, const AcornData::SceneDefinition& definition, std::string& error)
    {
        error.clear();
        try
        {
            AcornData::SceneDefinition prepared = definition; 
            if (!AcornData::PreparePlacementIds(prepared, error)) return false;
            
            const Json j = SceneJson(prepared);
            (void)ParseScene(j);    // Apply the same structural checks as the reader.
            std::string writeError; 
            if (!Serialization::WriteJsonFile(path, j, writeError)) 
                throw std::runtime_error(writeError);
            
            return true;
        }
        catch (const std::exception& e)
        {
            error = path.string() + ": " + e.what(); 
            return false;
        }
    }
    
    
}
