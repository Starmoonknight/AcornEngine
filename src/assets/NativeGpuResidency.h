#pragma once

#include "AssetService.h"
#include "graphics/GpuModel.h"



namespace Assets
{
    
    // Session-only OpenGL resource owner. Call only while a context is current;
    // Clear must run before that context is destroyed. No GL IDs go to disk.
    class NativeGpuResidency
    {
    public:
        [[nodiscard]] const AcornData::GpuModel* GetOrUpload(
            AssetService& assets, AcornData::ModelAssetId id, std::string& error);
        void Unload(AcornData::ModelAssetId id);
        void Clear();
        
    private:
        struct Entry { std::uint64_t revision; AcornData::GpuModel gpu; };
        std::unordered_map<AcornData::AssetId, Entry, AssetIdHash> entries_;
    };
    
}