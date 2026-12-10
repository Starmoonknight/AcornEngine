#include "FilePublish.h"

// Standard libraries
#include <system_error>

// Platform headers
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif




namespace Serialization
{
    
    bool PublishFile(const std::filesystem::path& temporary, const std::filesystem::path& target, std::string& error)
    {
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), target.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            error = "Could not publish file (Windows error "
                + std::to_string(static_cast<unsigned long>(GetLastError())) + ").";
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
#else
        std::error_code ec;
        std::filesystem::rename(temporary, target, ec);
        if (ec)
        {
            error = ec.message();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
#endif
        return true;
    }
    
    
}
