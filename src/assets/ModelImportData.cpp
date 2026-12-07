#include "ModelImportData.h"

// Project headers
#include "AssimpLoader.h"

// Standard libraries 
#include <cmath>
#include <filesystem>
#include <utility>



namespace AcornData
{
    
    bool ModelImportData::Validate(std::string& error) const
    {
        error.clear();
        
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
    
    std::optional<AcornData::ModelImportData> ImportFlatObj(
        const char* path, bool flipUVs, std::string& error)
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
        result.flipUVs = flipUVs;
        result.meshes = OBJ_Loader_Assimp::LoadMesh_Assimp(
            path, flipUVs, &result.sourceMeshToImported);
        if (!result.Validate(error)) return std::nullopt;
        return result;
    }
    
}

