#pragma once

// Project headers
#include "ecs/Transform.h"
#include "assets/AssetIds.h"

// Standard libraries
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string>
#include <string>

// Third-party libraries
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>




namespace Serialization
{
    
    // Shared JSON *writing* representation for scene and asset files.
    // Each format keeps its own reader because its validation rules differ.
    inline std::string Id_ToJson(AcornData::AssetId id)
    {
        std::ostringstream stream;
        stream << std::hex << std::setfill('0') << std::setw(16) << id.high 
            << '-' << std::setw(16) << id.low;
        return stream.str();        
    }
    
    
    inline nlohmann::json Vec3_ToJson(glm::vec3 value)
    { return nlohmann::json::array({value.x, value.y, value.z}); }

    
    inline nlohmann::json Quat_ToJson(glm::quat value)
    { return nlohmann::json::array({value.w, value.x, value.y, value.z}); }
    
    
    inline nlohmann::json Pose_ToJson(const ECS::Transform& value)
    {
        return nlohmann::json{{"position", Vec3_ToJson(value.GetPosition())},
            {"orientation", Quat_ToJson(value.GetOrientation())},
            {"scale", Vec3_ToJson(value.GetScale())}};
    }    
    
    
    // Dump `j` (indented) to a sibling temporary file and publish it over `path`.
    // Fails, without touching `path`, if the text would exceed MaxJsonFileBytes
    // (see JsonRead.h) or cannot be serialized (e.g. invalid UTF-8 in a name).
    // Never throws; `error` carries no path prefix, the caller adds context.
    [[nodiscard]] bool WriteJsonFile(const std::filesystem::path& path,
        const nlohmann::json& j, std::string& error);
    
}