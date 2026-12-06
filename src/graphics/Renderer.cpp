#include "Renderer.h"


// Project headers 
#include "AssetAccess.h"
#include "Camera.h"
#include "GpuModel.h"
#include "NativeModelInstance.h"
#include "NativeGpuResidency.h"
#include "NativeTextureResidency.h"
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
        glUniform1i(shader.GetBasicUniformLocations().textureLocation, 0);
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
                    { materialId = overrideValue.material; break; }
                }
                std::string materialError; 
                const auto* material = materialId.value.IsAssigned()
                    ? assets.LoadMaterial(materialId, materialError) : nullptr;
                
                const auto& mesh = geometry->meshes[part.meshIndex];
                
                const GLuint image = material && material->diffuseImagePath
                    ? images.GetOrLoad(*material->diffuseImagePath) : 0;
                
                const bool diagnostic = !material 
                    || (material->diffuseImagePath && (image == 0 || !mesh.hasUVs));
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
    
    
    
    void SetBasicShaderUniforms_Placement(
        const BasicUniformLocations& uniforms,
        const glm::mat4& model,
        const glm::mat4& view,
        const glm::mat4& projection)
    {
        // updates uniforms on the currently active program using the saved uniform locations 
        glUniformMatrix4fv(uniforms.modelLocation, 1 ,GL_FALSE,  glm::value_ptr(model));
        glUniformMatrix4fv(uniforms.viewLocation, 1 ,GL_FALSE,  glm::value_ptr(view));
        glUniformMatrix4fv(uniforms.projectionLocation, 1 ,GL_FALSE,  glm::value_ptr(projection));
    }
    
    void SetBasicShaderUniforms_Visuals(
        const BasicUniformLocations& uniforms,
        bool colorOverride,
        glm::vec3 color,
        float colorAmount,
        bool useTexture,
        float textureColorTintAmount)
    {
        glUniform1i(uniforms.overrideColorLocation, colorOverride);
        glUniform3fv(uniforms.colorLocation, 1, glm::value_ptr(color)); 
        glUniform1f(uniforms.colorAmountLocation, colorAmount);
        
        glUniform1i(uniforms.useTextureLocation, useTexture);
        glUniform1f(uniforms.tintTextureColorAmountLocation, textureColorTintAmount);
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
        const BasicUniformLocations& uniforms = shader.GetBasicUniformLocations();
        
        SetBasicShaderUniforms_Placement(uniforms, model, view, projection);
        SetBasicShaderUniforms_Visuals(uniforms, colorOverride, color, colorAmount, useTexture, textureColorTintAmount); 
        CheckOpenGLErrors("setting geometry Uniform's");
    }
    
    
    
    
    void DrawMesh(const AcornData::GpuMesh& mesh)
    {
        assert(mesh.vao != 0);
        
        glBindVertexArray(mesh.vao);
        glDrawElements(GL_TRIANGLES, mesh.index_count, GL_UNSIGNED_INT, nullptr);
        
        glBindVertexArray(0);
        CheckOpenGLErrors("drawing mesh");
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
        
        const auto& uniforms = shader.GetBasicUniformLocations();
        
        // This function requires a shader with these active uniforms.
        assert(uniforms.overrideColorLocation != -1);
        assert(uniforms.colorLocation != -1);
        
        glUniform1i(uniforms.overrideColorLocation, GL_TRUE);
        
        for (std::size_t face = 0; face < faces.size(); ++face)
        {
            const AcornData::FaceRange& range = faces[face];
            const std::size_t offsetBytes = range.firstIndex * sizeof(unsigned int);
            
            glUniform3fv(uniforms.colorLocation, 1, glm::value_ptr(faceColors[face]));
            
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(range.indexCount), GL_UNSIGNED_INT, reinterpret_cast<const void*>(offsetBytes));
        }
        
        glUniform1i(uniforms.overrideColorLocation, GL_FALSE);
        glBindVertexArray(0);
        CheckOpenGLErrors("drawing mesh with different face colors");
    }
    
    
}

