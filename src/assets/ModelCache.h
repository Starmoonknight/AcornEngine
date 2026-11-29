#pragma once

// Project headers
#include "rendering/GpuModel.h"

// Standard library
#include <deque>
#include <filesystem>
#include <string>




namespace Assets
{
    
    enum class EModelImporter
    {
        CustomObj,
        Assimp
    };
    
    
    struct ModelImportSettings
    {
        EModelImporter importer = EModelImporter::Assimp;
        bool flipUVs = false;
        
        // Only used by the custom OBJ importer.
        bool skipInvalidFaces = false;

        // Compare every member when checking for a matching request.
        // The compiler generates the comparison in C++20.
        bool operator==(const ModelImportSettings&) const = default;
    };

    
    struct ModelSource
    {
        std::string filePath;
        //std::filesystem::path filePath;       why not use this here to? 
        ModelImportSettings importSettings{};
    };
    
    
    
    // Owns uploaded GPU geometry and reuses it for matching load requests.
    // Materials and default colors are assigned separately by model assets
    // and instances, they are not part of this geometry cache.
    struct ModelCache
    {
        // projectRoot must be an absolute directory.
        // Relative model paths are resolved against this fixed directory.
        explicit ModelCache(std::filesystem::path projectRoot);
        
        // Destroying the entries automatically destroys their GPU models.
        // A suitable OpenGL context must still exist.
        ~ModelCache() = default;
        
        // This owner must remain at a stable location.
        ModelCache(const ModelCache&) = delete;
        ModelCache& operator=(const ModelCache&) = delete;
        ModelCache(ModelCache&&) = delete;
        ModelCache& operator=(ModelCache&&) = delete;
        
        
        // Return borrowed geometry for this source.
        // On a miss, import and upload it before storing the owner.
        // Return nullptr for reported path/import failures.
        const AcornData::GpuModel* GetOrLoad(
            const ModelSource& source,
            bool verboseLogs = false);

        
        // Destroy all cached GPU geometry.
        // Every geometry pointer previously returned by GetOrLoad becomes invalid.
        //
        // Before calling, retire all model assets and instances using this geometry,
        // and discard the associated FlatModelAssets lookup: its keys are addresses
        // of the geometry being destroyed.
        //
        // Do not call during ordinary scene switching; shared geometry survives it.
        // Requires a current OpenGL context.
        void Clear();
        
        
    private:
        
        struct Entry
        {
            std::filesystem::path resolvedPath;
            ModelImportSettings settings;
            AcornData::GpuModel model;
        };
        
        std::filesystem::path projectRoot_;
        
        // Append-only between Clear calls.
        // Appending preserves addresses of the existing entries.
        // std::deque stores segmented memory in non-sequential way managed by an internal 
        // pointer map of fixed-size contiguous chunks rather than a single contiguous array.
        std::deque<Entry> entries_;
    };
    
}



