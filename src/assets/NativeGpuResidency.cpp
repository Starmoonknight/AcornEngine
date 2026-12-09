#include "NativeGpuResidency.h"

// Standard libraries 
#include <limits>


namespace Assets
{
    
    const AcornData::GpuModel* NativeGpuResidency::GetOrUpload(
        AssetService& assets, AcornData::ModelAssetId id, std::string& error)
    {
        error.clear();
        
        const std::uint64_t revision = assets.Revision(id);
        if (revision == 0) { error = "Model asset not catalogued."; return nullptr; }
        if (auto it = entries_.find(id.value); it != entries_.end())
        {
            if (it->second.revision == revision) return &it->second.gpu;
            // Replacement releases the previous GL buffers under this context.
            entries_.erase(it);
        }
        
        const AcornData::NativeModelAsset* model = assets.LoadModel(id, error);
        if (!model) return nullptr;
        for (const auto& mesh : model->meshes)
        {
            if (mesh.indices.size() > static_cast<std::size_t>((std::numeric_limits<GLsizei>::max)())
                || mesh.vertices.size() > static_cast<std::size_t>((std::numeric_limits<GLsizeiptr>::max)()) / sizeof(AcornData::Vertex)
                || mesh.colors.size() > static_cast<std::size_t>((std::numeric_limits<GLsizeiptr>::max)()) / sizeof(glm::vec3))
            { error = "Native mesh exceeds OpenGL buffer limits."; return nullptr; }
        }
        
        AcornData::GpuModel gpu = Rendering::CreateGpuModel(model->meshes);
        if (gpu.meshes.size() != model->meshes.size())
        { error = "GPU upload did not produce every mesh."; return nullptr; }
        for (const auto& mesh : gpu.meshes)
            if (mesh.vao == 0) { error = "GPU upload failed to create a vertex array."; return nullptr; }
        
        return &entries_.emplace(id.value, Entry{revision, std::move(gpu)}).first->second.gpu;
    }
    
    
    void NativeGpuResidency::Unload(AcornData::ModelAssetId id) { entries_.erase(id.value); }
    
    void NativeGpuResidency::Clear() { entries_.clear(); }
    
    
}
