#include "JsonWrite.h"
 
// Project headers
#include "FilePublish.h"
#include "JsonRead.h"       // MaxJsonFileBytes
 
// Standard libraries
#include <exception>
#include <fstream>
#include <system_error>





namespace Serialization
{   
    
    
    [[nodiscard]] bool WriteJsonFile(const std::filesystem::path& path,
        const nlohmann::json& j, std::string& error)
    {
        error.clear();
        
        std::string contents;
        try { contents = j.dump(2); contents += '\n'; }
        catch (const std::exception& e)
        { error = std::string("Could not serialize JSON: ") + e.what(); return false; }
        
        if (contents.size() > MaxJsonFileBytes)
        { error = "Definition exceeds file size limit."; return false; }
        
        auto temporary = path;
        temporary += ".tmp";
        
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);   // so the 8 MiB check matches the bytes written on Windows.
        if (!out) { error = "Could not create temporary file."; return false; }
        
        out << contents;
        out.close();            // close() flushes, so fail() below sees write errors
        if (out.fail())
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            error = "Could not finish file.";
            return false;
        }
        
        return PublishFile(temporary, path, error);
    }
    
    
}
