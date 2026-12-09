#include "NativeGeometryIO.h"

// Project headers
#include "ModelImportData.h"

// Standard libraries 
#include <bit>
#include <fstream>
#include <limits>
#include <string_view>
#include <system_error>
#include <utility>

// Platform headers
#ifdef _WIN32
#include <windows.h>
#endif




namespace
{
    constexpr std::uint32_t Version = 1;
    constexpr std::uint32_t MaxMeshes = 100'000;
    constexpr std::uint32_t MaxElements = 10'000'000;
    
    struct Writer
    {
        std::ostream& out;
        // Write one unsigned byte to the stream.
        void U8(std::uint8_t v) { out.put(static_cast<char>(v)); }
        
        // NOTE: 
        // v >> (8 * i) shifts the next byte into the lowest eight bits, the cast keeps that byte, 
        // and U8 writes it. The matching reader must use the same byte and component order.

        // Write a 32-bit unsigned integer, least-significant byte first.
        void U32(std::uint32_t v) { for (int i = 0; i < 4; ++i) U8(static_cast<std::uint8_t>(v >> (8 * i))); }
        // Write a 64-bit unsigned integer, least-significant byte first.
        void U64(std::uint64_t v) { for (int i = 0; i < 8; ++i) U8(static_cast<std::uint8_t>(v >> (8 * i))); }
        // Write the float's 32-bit bit pattern without converting it to an integer value.
        void F(float v) { U32(std::bit_cast<std::uint32_t>(v)); }
        // Write the vector's two float components in x, y order.
        void Vec2(glm::vec2 v) { F(v.x); F(v.y); }
        // Write the vector's three float components in x, y, z order.
        void Vec3(glm::vec3 v) { F(v.x); F(v.y); F(v.z); }
    };
    
    
    struct Reader
    {
        std::istream& in;
        
        // Remembers whether any read or count check has failed.
        bool ok = true;
        // Read one byte; mark the reader invalid if the stream ends early.
        std::uint8_t U8() { int v = in.get(); if (v == EOF) { ok = false; return 0; } return static_cast<std::uint8_t>(v); }
        
        // NOTE: 
        // The matching reader must use the same byte and component order as the Writer.
        
        // Rebuild a 32-bit unsigned integer from four bytes, least-significant byte first.
        std::uint32_t U32() { std::uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= std::uint32_t(U8()) << (8 * i); return v; }
        // Rebuild a 64-bit unsigned integer from eight bytes in the same order.            (a little-endian 64-bit integer?)
        std::uint64_t U64() { std::uint64_t v = 0; for (int i = 0; i < 8; ++i) v |= std::uint64_t(U8()) << (8 * i); return v; }
        // Interpret the next 32 bits as a float, reversing Writer::F.
        float F() { return std::bit_cast<float>(U32()); }
        // Read two floats in x, y order.
        glm::vec2 Vec2() { return {F(), F()}; }
        // Read three floats in x, y, z order.
        glm::vec3 Vec3() { return {F(), F(), F()}; }
        // Read an array count and reject it if it exceeds this field's limit.
        std::uint32_t Count(std::uint32_t limit) { auto n = U32(); if (n > limit) ok = false; return ok ? n : 0; }
    };
    
    
    
    // Replace the destination with the completed temporary payload.
    bool Publish(const std::filesystem::path& temporary,
    const std::filesystem::path& target, std::string& error)
    {
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        { error = "Could not publish geometry payload."; return false; }
#else
        std::error_code ec;
        std::filesystem::rename(temporary, target, ec);
        if (ec) { error = ec.message(); return false; }
#endif
        return true;
    }
    
    
}






namespace Assets
{
    
    // Validate and write a versioned geometry payload before publishing it.
    bool SaveNativeGeometry(const std::filesystem::path& path, AcornData::ModelAssetId id, std::uint64_t revision,
        const std::vector<AcornData::CpuMeshData>& meshes, std::string& error)
    {
        error.clear();
        
        AcornData::ModelImportData validation;
        validation.meshes = meshes;
        if (!id.value.IsAssigned() || revision == 0 || !validation.Validate(error)) return false;
        if (meshes.size() > MaxMeshes) { error = "Too many meshes."; return false; }
        for (const auto& mesh : meshes)
        {
            if (mesh.vertices.size() > MaxElements || mesh.indices.size() > MaxElements
               || mesh.colors.size() > MaxElements || mesh.faces.size() > MaxElements)
            { error = "Mesh exceeds format limits."; return false; }
        }
        
        auto temporary = path; temporary += ".tmp";     // temporary file publishes only after a successful write.
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) { error = "Could not create geometry payload."; return false; }
        
        Writer writer{out};
        out.write("ACGM", 4);                                 // "ACGM" marker
        writer.U32(Version);                                          // geometry format version
        writer.U64(id.value.high); writer.U64(id.value.low);            // model asset ID
        writer.U64(revision);                                           // geometry revision
        writer.U32(static_cast<std::uint32_t>(meshes.size()));          // mesh count
        
        for (const auto& mesh : meshes)                                 // for each mesh:
        {
            writer.U8(mesh.hasNormals ? 1 : 0); writer.U8(mesh.hasUVs ? 1 : 0);         // normals/UV flags
            
            writer.U32(static_cast<std::uint32_t>(mesh.vertices.size()));               // vertices
            for (const auto& vertex : mesh.vertices)
            {
                writer.Vec3(vertex.position); writer.Vec3(vertex.normal); writer.Vec2(vertex.uv);
            }
            
            writer.U32(static_cast<std::uint32_t>(mesh.indices.size()));                 // indices
            for (auto index : mesh.indices) writer.U32(index);
            {
                writer.U32(static_cast<std::uint32_t>(mesh.colors.size()));
            }
            for (auto color : mesh.colors)                                          // colors
            {
                writer.Vec3(color);
            }
            
            writer.U32(static_cast<std::uint32_t>(mesh.faces.size()));                   // face ranges
            for (auto face : mesh.faces)
            {
                writer.U64(face.firstIndex); writer.U64(face.indexCount);
            }
        }
        out.flush(); bool complete = out.good(); out.close();
        if (!complete) { error = "Could not finish geometry payload."; return false; }
        return Publish(temporary, path, error);
    }

    
    // Read geometry only when header ID/revision match, check limits and meshes.
    std::optional<std::vector<AcornData::CpuMeshData>> LoadNativeGeometry(
        const std::filesystem::path& path, AcornData::ModelAssetId expectedId, 
        std::uint64_t expectedRevision, std::string& error)
    {
        error.clear();
        
        std::ifstream in(path, std::ios::binary);
        if (!in) { error = "Could not open geometry payload."; return std::nullopt; }
        
        Reader reader{in};
        char magic[4]{}; 
        if (!in.read(magic, 4)) reader.ok = false;
        if (!reader.ok || std::string_view(magic, 4) != "ACGM" || reader.U32() != Version
            || reader.U64() != expectedId.value.high || reader.U64() != expectedId.value.low
            || reader.U64() != expectedRevision)
        { error = "Geometry header does not match model definition."; return std::nullopt; }
        
        std::vector<AcornData::CpuMeshData> meshes;
        for (std::uint32_t i = 0, count = reader.Count(MaxMeshes); reader.ok && i < count; ++i)
        {
            AcornData::CpuMeshData mesh;
            std::uint8_t normals = reader.U8(), uvs = reader.U8();
            if (normals > 1 || uvs > 1) reader.ok = false;
            mesh.hasNormals = normals != 0; mesh.hasUVs = uvs != 0;
            for (std::uint32_t j = 0, n = reader.Count(MaxElements); reader.ok && j < n; ++j)
                mesh.vertices.push_back({reader.Vec3(), reader.Vec3(), reader.Vec2()});
            for (std::uint32_t j = 0, n = reader.Count(MaxElements); reader.ok && j < n; ++j)
                mesh.indices.push_back(reader.U32());
            for (std::uint32_t j = 0, n = reader.Count(MaxElements); reader.ok && j < n; ++j)
                mesh.colors.push_back(reader.Vec3());
            for (std::uint32_t j = 0, n = reader.Count(MaxElements); reader.ok && j < n; ++j)
            {
                std::uint64_t first = reader.U64(), length = reader.U64();
                if (first > MaxElements || length > MaxElements) reader.ok = false;
                mesh.faces.push_back({static_cast<std::size_t>(first), static_cast<std::size_t>(length)});
            }
            meshes.push_back(std::move(mesh));
        }
        
        if (!reader.ok || in.peek() != EOF)
        { error = "Truncated or trailing geometry payload."; return std::nullopt; }
        
        AcornData::ModelImportData validation;
        validation.meshes = meshes;
        if (!validation.Validate(error)) return std::nullopt;
        return meshes;
    }
}
