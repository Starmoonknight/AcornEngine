#include "JsonRead.h"

// Standard libraries
#include <charconv>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

// Third-party libraries
#include <glm/geometric.hpp>



namespace Serialization
{
    Json ReadJsonFile(const std::filesystem::path& path, std::uintmax_t maxBytes)
    {
        std::error_code ec;
        const auto bytes = std::filesystem::file_size(path, ec);
        if (ec) throw std::runtime_error("File missing or unreadable.");
        if (bytes > maxBytes) throw std::runtime_error("File exceeds size limit.");
        
        std::ifstream in(path);
        if (!in) throw std::runtime_error("Could not open file.");
        
        return Json::parse(in);
    }
    
    
    
    AcornData::AssetId ReadId_FromJson_AllowUnassigned(const Json& value)
    {
        const auto text = value.get<std::string>();
        if (text.size() != 33 || text[16] != '-')
            { throw std::runtime_error("Invalid asset ID."); }
        
        AcornData::AssetId id;
        const auto first = std::from_chars(text.data(), text.data() + 16, id.high, 16);
        const auto second = std::from_chars(text.data() + 17, text.data() + 33, id.low, 16);
        
        if (first.ec != std::errc{} || first.ptr != text.data() + 16
            || second.ec != std::errc{} || second.ptr != text.data() + 33)
        {
            throw std::runtime_error("Invalid asset ID.");
        }
        
        return id;
    }
    
    AcornData::AssetId ReadId_FromJson(const Json& value)
    {
        const auto id = ReadId_FromJson_AllowUnassigned(value);
        if (!id.IsAssigned()) throw std::runtime_error("Asset ID is unassigned.");

        return id;
    }
    
    
    glm::vec3 ReadVec3_FromJson(const Json& j)
    {
        if (!j.is_array() || j.size() != 3) 
            { throw std::runtime_error("Expected vec3."); }
            
        glm::vec3 v{j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
            throw std::runtime_error("Non-finite vec3.");
        
        return v;
    }
    
    
    glm::quat ReadQuat_FromJson(const Json& j)
    {
        if (!j.is_array() || j.size() != 4) 
            { throw std::runtime_error("Expected quaternion."); }
        
        glm::quat q{j[0].get<float>(), j[1].get<float>(), j[2].get<float>(), j[3].get<float>()};
        const float length2 = glm::dot(q, q);
        if (!std::isfinite(length2) || length2 <= 1e-12f)
            throw std::runtime_error("Invalid quaternion.");
        
        return q;
    }
    
    
    ECS::Transform ReadPose_FromJson(const Json& j)
    {
        const auto position = ReadVec3_FromJson(j.at("position"));
        const auto orientation = ReadQuat_FromJson(j.at("orientation"));
        const auto scale = ReadVec3_FromJson(j.at("scale"));
        
        if (scale.x == 0 || scale.y == 0 || scale.z == 0)
            { throw std::runtime_error("Zero transform scale."); }
        
        return ECS::Transform::FromOrientation(position, orientation, scale);
    }
    
    
    
}
