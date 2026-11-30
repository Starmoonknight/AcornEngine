#pragma once

// Standard libraries 
#include <filesystem>
#include <string>

struct Scene;

namespace AcornData
{
    struct SceneDescription;
}


namespace ScenePersistence
{
    // Collect current placed-model components and retained player starts.
    // Excludes runtime player bodies from the ordinary-object list.
    // Shared model definitions are reconstructed from source paths/settings.
    // On failure, output is unchanged and error explains the problem.
    bool CaptureLevel(
        const Scene& scene,
        AcornData::SceneDescription& output,
        std::string& error);

    // Capture the level, create the destination directory, and write it.
    // Callable by keyboard input, UI, or another application command.
    bool SaveLevel(
        const Scene& scene,
        const std::filesystem::path& path,
        std::string& error);
}


