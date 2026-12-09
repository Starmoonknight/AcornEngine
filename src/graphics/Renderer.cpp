#include "Renderer.h"

// Project headers 
#include "AssetAccess.h"
#include "Camera.h"
#include "GpuModel.h"
#include "assets/NativeModelInstance.h"
#include "assets/NativeGpuResidency.h"
#include "assets/NativeTextureResidency.h"
#include "OpenGLErrors.h"
#include "ShaderProgram.h"

// Standard library
#include <cassert>                          // assert checks
#include <cstddef>                          // std::size_t and offsetof for vertex attributes
#include <iostream>

// Third-party libraries
#include <glm/gtc/type_ptr.hpp>             // glm::value_ptr for OpenGL uniforms




namespace Rendering
{
    
    
    bool DrawNativeModel(Assets::AssetService& assets, Assets::NativeGpuResidency& gpu, 
        Assets::NativeTextureResidency& images, 
        const ShaderProgram& shader, const CameraMatrices& viewMatrices, 
        const AcornData::NativeModelInstance& instance,
        const glm::mat4& instanceWorld, std::string& error)
    {
        error.clear(); 
        
        if (!instance.visible) return true;
        const auto* asset = assets.LoadModel(instance.asset, error);
        if (!asset) return false;
        if (!instance.ValidateAgainst(*asset, error)) return false;
        const auto* geometry = gpu.GetOrUpload(assets, instance.asset, error);
        if (!geometry) return false;
        if (geometry->meshes.size() != asset->meshes.size()) 
        { error = "GPU mesh count differs from model definition."; return false; }
        
        // Array positions are temporary implementation details, never saved scene references.
        const auto orderedOverrides = instance.OrderedNodeOverrides(*asset);
        std::vector<glm::mat4> nodeMatrices;
        asset->BuildNodeMatrices(instanceWorld, orderedOverrides, nodeMatrices);
        shader.use();
        glUniform1i(shader.UniformLocation("uTexture2D"), 0);
        glActiveTexture(GL_TEXTURE0);
        for (std::size_t nodeIndex = 0; nodeIndex < asset->nodes.size(); ++nodeIndex)
        {
            for (const auto& part : asset->nodes[nodeIndex].parts)
            {
                const AcornData::NativeMaterialSlot* slot = nullptr;
                for (const auto& candidate : asset->materialSlots)
                    if (candidate.slotId == part.materialSlotId) { slot = &candidate; break; }
                if (!slot || part.meshIndex >= geometry->meshes.size())
                { error = "Model part has an invalid slot or mesh."; return false; }
             
                AcornData::MaterialAssetId materialId = slot->defaultMaterial;
                for (const auto& overrideValue : instance.materialOverrides)
                {
                    if (overrideValue.slotId == slot->slotId)
                    { 
                        materialId = overrideValue.material; 
                        break; 
                    }
                }
                std::string materialError; 
                const auto* material = materialId.value.IsAssigned()
                    ? assets.LoadMaterial(materialId, materialError) : nullptr;
                
                const auto& mesh = geometry->meshes[part.meshIndex];
                
                std::string imageError;
                const GLuint image = material && material->albedoTexture
                    ? images.GetOrLoad(assets, *material->albedoTexture, imageError) : 0;
                const bool wantsImage = material && material->albedoTexture.has_value();
                
                const bool diagnostic = !material || (wantsImage && (image == 0 || !mesh.hasUVs));
                const glm::vec3 color = diagnostic
                    ? glm::vec3(1.0f, 0.0f, 1.0f) : material->baseColor;
                const float vertexWeight = !diagnostic && mesh.colorVBO != 0
                    ? material->vertexColorWeight : 0.0f;
                
                glBindTexture(GL_TEXTURE_2D, diagnostic ? 0 : image);
                SetBasicShaderUniforms(shader, nodeMatrices[nodeIndex],
                    viewMatrices.view, viewMatrices.projection,
                    true, color, 1.0f - vertexWeight, !diagnostic && image != 0,
                    material ? material->textureTintStrength : 0.0f);
                
                shader.SetBool("uUseLighting", !diagnostic
                    && instance.lightingRequested && mesh.hasNormals);
                
                DrawMesh(mesh);
            }
        }
        
        return true;
    }
    
    
    
    void ApplyRenderSettings(const RenderSettings& settings)
    {
        glPolygonMode(
            GL_FRONT_AND_BACK,
            settings.wireframe ? GL_LINE : GL_FILL);

        if (settings.cullFaces)
            glEnable(GL_CULL_FACE);
        else
            glDisable(GL_CULL_FACE);
    }
    
    
    
    void SetBasicShaderUniforms(
        const ShaderProgram& shader,
        const glm::mat4& model,
        const glm::mat4& view,
        const glm::mat4& projection,
        bool colorOverride,
        glm::vec3 color,
        float colorAmount,
        bool useTexture,
        float textureColorTintAmount)
    {
        shader.use();
        // These names belong to this draw path. Other ShaderProgram instances
        // may use different uniforms and are not required to provide them.
        glUniformMatrix4fv(shader.UniformLocation("uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(shader.UniformLocation("uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(shader.UniformLocation("uProjection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniform1i(shader.UniformLocation("uColorOverride"), colorOverride);
        glUniform3fv(shader.UniformLocation("uObjectColor"), 1, glm::value_ptr(color));
        glUniform1f(shader.UniformLocation("uColorAmount"), colorAmount);
        glUniform1i(shader.UniformLocation("uUseTexture"), useTexture);
        glUniform1f(shader.UniformLocation("uTintTextureColorAmount"), textureColorTintAmount);
    }
    
    
    
    
    void DrawMesh(const AcornData::GpuMesh& mesh)
    {
        assert(mesh.vao != 0);
        
        glBindVertexArray(mesh.vao);
        glDrawElements(GL_TRIANGLES, mesh.index_count, GL_UNSIGNED_INT, nullptr);
        
        glBindVertexArray(0);
    }
    
    
    
    
    void DrawMesh_FaceColors(
        const ShaderProgram& shader, 
        const AcornData::GpuMesh& mesh,  
        const std::vector<glm::vec3>& faceColors)
    {
        assert(mesh.vao != 0);
        assert(mesh.index_count >= 0);
        
        const auto& faces = mesh.faces;
        
        assert(!faces.empty());
        assert(faces.size() == faceColors.size());
        
        const std::size_t totalIndexCount = static_cast<std::size_t>(mesh.index_count);
        
        // Check that each range fits within the uploaded index list.
        for (const AcornData::FaceRange& range : faces)
        {
            assert(range.indexCount > 0);
            assert(range.indexCount % 3 == 0);
            assert(range.firstIndex <= totalIndexCount);
            assert(range.indexCount <= totalIndexCount - range.firstIndex);
        }
        
        
        shader.use(); 
        glBindVertexArray(mesh.vao);
        
        const GLint overrideLocation = shader.UniformLocation("uColorOverride");
        const GLint colorLocation = shader.UniformLocation("uObjectColor");
        // This legacy draw path requires these two active uniforms.
        assert(overrideLocation != -1 && colorLocation != -1);
        glUniform1i(overrideLocation, GL_TRUE);
                
        for (std::size_t face = 0; face < faces.size(); ++face)
        {
            const AcornData::FaceRange& range = faces[face];
            const std::size_t offsetBytes = range.firstIndex * sizeof(unsigned int);
            
            glUniform3fv(colorLocation, 1, glm::value_ptr(faceColors[face]));
            
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(range.indexCount), GL_UNSIGNED_INT, reinterpret_cast<const void*>(offsetBytes));
        }
        
        glUniform1i(overrideLocation, GL_FALSE);
        glBindVertexArray(0);
        CheckOpenGLErrors("drawing mesh with different face colors");
    }
    
    
}

