#include "ModelImportData.h"

// Project headers
#include "AssimpLoader.h"

// Standard libraries 
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <limits>
#include <utility>



namespace AcornData
{
    
    bool ModelImportData::Validate(std::string& error) const
    {
        error.clear();
        if (settings.mergeMode != MeshMergeMode::KeepParts
            && settings.mergeMode != MeshMergeMode::MergeCompatible
            && settings.mergeMode != MeshMergeMode::TrySinglePart)
        { error = "Unknown mesh merge mode."; return false; }
        
        if (meshes.empty()) { error = "No triangle meshes."; return false; }
        
        for (const CpuMeshData& mesh : meshes)
        {
            if (mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 != 0)
            { error = "A mesh has no complete triangles."; return false; }
            for (const Vertex& vertex : mesh.vertices)
            {
                for (float value : {vertex.position.x, vertex.position.y, vertex.position.z,
                                    vertex.normal.x, vertex.normal.y, vertex.normal.z,
                                    vertex.uv.x, vertex.uv.y})
                    if (!std::isfinite(value)) { error = "Non-finite vertex data."; return false; }
            }
            for (unsigned int index : mesh.indices)
            {
                if (index >= mesh.vertices.size()) { error = "Mesh index out of range."; return false; }
            }
            for (const FaceRange& face : mesh.faces)
            {
                if (face.firstIndex > mesh.indices.size()
                    || face.indexCount > mesh.indices.size() - face.firstIndex)
                { error = "Face range outside index buffer."; return false; }
            }
            if (!mesh.colors.empty() && mesh.colors.size() != mesh.vertices.size())
            { error = "Vertex color count differs from vertex count."; return false; }
            for (const auto& color : mesh.colors)
            {
                if (!std::isfinite(color.x) || !std::isfinite(color.y) || !std::isfinite(color.z))
                { error = "Non-finite vertex color."; return false; }
            }
        }
        for (const auto& index : sourceMeshToImported)
        {
            if (index && *index >= meshes.size())
            { error = "Source mesh mapping out of range."; return false; }
        }

        return true;
    }
    
}



namespace Assets
{
    namespace 
    {
        bool CheckMeshMergeCompatible(const AcornData::CpuMeshData& a, const AcornData::CpuMeshData& b)
        {
            return a.hasNormals == b.hasNormals && a.hasUVs == b.hasUVs && 
                a.colors.empty() == b.colors.empty();
        }
        
        bool MergeCompatibleMeshes(AcornData::ModelImportData& data, std::string& error)
        {
            std::vector<AcornData::CpuMeshData> groups;
            std::vector<std::size_t> oldGroup(data.meshes.size());
            
            for (std::size_t i = 0; i < data.meshes.size(); ++i)
            {
                const AcornData::CpuMeshData& mesh = data.meshes[i];
                std::size_t group = 0;
                // group was initialized above; the for-loop initializer is intentionally empty.
                for (; group < groups.size(); ++group)          // The first part of the for loop declaration is empty because group was initialized on the preceding line.     Same as:  while (group < groups.size()) {...} 
                {
                    // every mesh is checked against the existing groups from previous loops. 
                    // Search existing groups to see if this mesh can be merged into that group as well,
                    if (CheckMeshMergeCompatible(groups[group], mesh)) break;
                }
                if (group == groups.size())
                {
                    // if none fits, emplace_back() adds an empty group and copies its normal/UV availability flags.
                    groups.emplace_back();
                    groups.back().hasNormals = mesh.hasNormals;
                    groups.back().hasUVs = mesh.hasUVs;
                }
                
                AcornData::CpuMeshData& combined = groups[group];
                const std::size_t vertexBase = combined.vertices.size();
                const std::size_t indexBase = combined.indices.size();
                // Limit check ensures appending cannot exceed the index type’s capacity or the draw-count limit.
                if (mesh.vertices.size() > static_cast<std::size_t>((std::numeric_limits<unsigned int>::max)()) - vertexBase
                    || mesh.indices.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)()) - indexBase)       
                { error = "Merged mesh exceeds index or draw limits."; return false; }
                
                combined.vertices.insert(combined.vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
                combined.colors.insert(combined.colors.end(), mesh.colors.begin(), mesh.colors.end());
                for (auto index : mesh.indices)
                {
                    combined.indices.push_back(static_cast<unsigned int>(vertexBase + index));    
                }
                for (const auto& face : mesh.faces)
                {
                    combined.faces.push_back({indexBase + face.firstIndex, face.indexCount});
                }
                
                oldGroup[i] = group;    // remembers where this original mesh went.
            }
            
            if (data.settings.mergeMode == AcornData::MeshMergeMode::TrySinglePart && groups.size() != 1)
            { error = "Safe merge produced multiple parts; Try single part requires exactly one."; return false; }
            
            for (auto& index : data.sourceMeshToImported)
                if (index) *index = oldGroup[*index];
            
            data.meshes = std::move(groups); 
            return data.Validate(error);
        }
    }
    

    bool MergeImportedMeshes(AcornData::ModelImportData& data, std::string& error)
    {
        if (!data.Validate(error)) return false;
        if (data.settings.mergeMode == AcornData::MeshMergeMode::KeepParts) return true;
        return MergeCompatibleMeshes(data, error);
    }

    std::optional<AcornData::ModelImportData> ImportFlatObj(
        const char* path, AcornData::ModelImportSettings settings, std::string& error)
    {
        error.clear();
        if (!path || !*path) { error = "Empty OBJ path."; return std::nullopt; }
        
        // Accept .OBJ case-insensitively 
        std::string extension = std::filesystem::path(path).extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (extension != ".obj")
        {
            error = "ImportFlatObj requires an .obj file."; return std::nullopt;
        }
        
        AcornData::ModelImportData result;
        result.sourcePath = path;
        result.settings = settings;
        result.meshes = OBJ_Loader_Assimp::LoadMesh_Assimp(
            path, settings.flipUVs, &result.sourceMeshToImported);
        
        if (!MergeImportedMeshes(result, error)) return std::nullopt;
        return result;
    }

    std::optional<AcornData::ModelImportData> ImportFlatObj(
        const char* path, bool flipUVs, std::string& error)
    { return ImportFlatObj(path, AcornData::ModelImportSettings{flipUVs}, error); }
    
}

