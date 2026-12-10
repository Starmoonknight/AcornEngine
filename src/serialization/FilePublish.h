#pragma once

// Standard libraries
#include <filesystem>
#include <string>




namespace Serialization
{
    
    // Replace `target` with the finished `temporary` file. 
    // Used for both JSON definitions and the binary .acmesh payload. 
    // On failure the temporary file is removed and `error` is set. 
    [[nodiscard]] bool PublishFile(const std::filesystem::path& temporary,
        const std::filesystem::path& target, std::string& error);
    
}






/*
 * Note: Deliberately keeps <windows.h> out of headers because of earlier problem.
 *       Need to have the SceneDefinition.h header file include 
 *       under windows inside SceneDefinition.cpp to avoid a:  
 *
 *      // Platform headers
 *      #ifdef _WIN32
 *      #include <windows.h>        // Before GLAD headers brought in by SceneDefinition.h.
 *      #endif
 *
 *  // need to have this under windows to avoid a:  Warning C4005 : 'APIENTRY': macro redefinition   from GLAD being included before windows 
 *  #include "SceneDefinition.h" 
 *
 *
 */