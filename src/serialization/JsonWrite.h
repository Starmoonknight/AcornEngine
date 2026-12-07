#pragma once

// Project headers
#include "ecs/Transform.h"
#include "assets/AssetIds.h"

// Standard libraries
#include <iomanip>
#include <sstream>

// Third-party libraries
#include <nlohmann/json.hpp>




namespace Serialization
{
    
    // Shared JSON *writing* representation for scene and asset files.
    // Each format keeps its own reader because its validation rules differ.
    inline std::string IdText(AcornData::AssetId id)
    {
        std::ostringstream stream;
        stream << std::hex << std::setfill('0') << std::setw(16) << id.high 
            << '-' << std::setw(16) << id.low;
        return stream.str();        
    }
    
    inline nlohmann::json Vec(glm::vec3 value)
    { return nlohmann::json::array({value.x, value.y, value.z}); }

    inline nlohmann::json Quat(glm::quat value)
    { return nlohmann::json::array({value.w, value.x, value.y, value.z}); }
    
    inline nlohmann::json Pose(const ECS::Transform& value)
    {
        return nlohmann::json{{"position", Vec(value.GetPosition())},
            {"orientation", Quat(value.GetOrientation())},
            {"scale", Vec(value.GetScale())}};
    }    
    
}