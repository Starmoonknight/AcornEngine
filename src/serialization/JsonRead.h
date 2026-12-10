#pragma once

// Project headers
#include "assets/AssetIds.h"
#include "ecs/Transform.h"

// Standard libraries
#include <cstdint>
#include <filesystem>

// Third-party libraries
#include <glm/vec3.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>




namespace Serialization
{
    using Json = nlohmann::json;
 
    
    // Largest JSON definition (scene or asset) that is read or written. 
    // The reader refuses bigger files and the writer refuses to produce them, 
    // so anything that was saved can be loaded again.
    inline constexpr std::uintmax_t MaxJsonFileBytes = 8'388'608;
    
    // Check the file size, open the file and parse it. Throws on failure.
    Json ReadJsonFile(const std::filesystem::path& path, std::uintmax_t maxBytes = MaxJsonFileBytes);
    
    
    // Parse "<16 hex digits>-<16 hex digits>". Throws if malformed. The
    // all-zero (unassigned) ID is accepted: use only where "no ID yet" is legal.
    AcornData::AssetId ReadId_FromJson_AllowUnassigned(const Json& value);
    // Parse "<16 hex digits>-<16 hex digits>". Throws if malformed. 
    // Additionally, rejects the all-zero (unassigned) ID. This is the default.
    AcornData::AssetId ReadId_FromJson(const Json& value); 
    
    // Three finite numbers.
    glm::vec3 ReadVec3_FromJson(const Json& j);
    
    // Four numbers in w, x, y, z order (matches Quat_ToJson in
    // JsonWrite.h). Rejects zero/non-finite, preserves components.
    glm::quat ReadQuat_FromJson(const Json& j);
    
    // {"position", "orientation", "scale"}; rejects a zero scale component.
    ECS::Transform ReadPose_FromJson(const Json& j);
    
    
    
}
