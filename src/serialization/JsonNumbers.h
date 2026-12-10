#pragma once

// Standard libraries
#include <cstdint>
#include <cstddef>
#include <limits>
#include <stdexcept>

// Third-party libraries
#include <nlohmann/json.hpp>


namespace Serialization
{
    
    // Validate the JSON number before C++ converts it (for example 7.5 to 7).
    inline std::uint64_t ReadUnsignedInteger(const nlohmann::json& value)
    {
        if (value.is_number_unsigned()) return value.get<std::uint64_t>();
        if (value.is_number_integer())
        {
            const auto signedValue = value.get<std::int64_t>();
            if (signedValue >= 0) return static_cast<std::uint64_t>(signedValue);
        }
        throw std::runtime_error("Expected a nonnegative whole number.");
    }

    
    inline std::size_t ReadIndex(const nlohmann::json& value)
    {
        const auto number = ReadUnsignedInteger(value);
        if (number > (std::numeric_limits<std::size_t>::max)())
            throw std::runtime_error("Index is too large.");
        
        return static_cast<std::size_t>(number);
    }

    
    inline int ReadEnumInteger(const nlohmann::json& value)
    {
        if (!value.is_number_integer())
            throw std::runtime_error("Expected an integer enum value.");
        if (value.is_number_unsigned())
        {
            const auto number = value.get<std::uint64_t>();
            if (number > static_cast<std::uint64_t>((std::numeric_limits<int>::max)()))
                throw std::runtime_error("Enum value is out of range.");
            return static_cast<int>(number);
        }
        const auto number = value.get<std::int64_t>();
        if (number < (std::numeric_limits<int>::min)()
            || number > (std::numeric_limits<int>::max)())
        {
            throw std::runtime_error("Enum value is out of range.");
        }
        
        return static_cast<int>(number);
    }
    
    
}
