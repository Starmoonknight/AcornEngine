#include "ScenePersistence.h"

// Project headers
#include "AcornMath.h"
#include "Scene.h"
#include "SceneFile.h"

// Standard library
#include <algorithm>
#include <cmath>
#include <utility>


namespace
{

    bool CanSaveTransform(const AcornData::EulerTransform& transform)
    {
        return AcornMath::IsFinite(transform.position)
            && AcornMath::IsFinite(transform.rotationDegrees)
            && AcornMath::IsFinite(transform.scale)
            && transform.scale.x > 0.0f
            && transform.scale.y > 0.0f
            && transform.scale.z > 0.0f;
    }
    
}




namespace ScenePersistence
{
    
    
    bool CaptureLevel(const Scene& scene, AcornData::SceneDescription& output, std::string& error)
    {
        error.clear();

        if (!scene.playersReady || scene.ownedSceneRoot == 0)
        {
            error = "Cannot capture a level that is not fully loaded.";
            return false;
        }

        AcornData::SceneDescription result{};
        result.name = scene.name;
        result.sceneID = scene.sceneID;
        result.settings = scene.settings;
        result.playerStarts = scene.playerStarts;
        result.goalPosition = scene.goalPosition;
        
        
        /* The lambda below could also be written in two steps like this: 
         * 
         *      auto processEntity =
         *          [&](flecs::entity entity, const ECS::SceneMember& membership)
         *          {
         *              // Work on this matching entity.
         *          };
         *      
         *      scene.world.each(processEntity);
         */
        
        scene.world.each(
            [&](flecs::entity entity,
                const ECS::SceneMember& membership)
            {
                if (!error.empty() ||
                    membership.sceneRoot != scene.ownedSceneRoot)
                {
                    return;
                }
                
                // Player starts recreate these separately during loading.
                if (entity.has<ECS::Player>())
                    return;
                
                const auto* mesh = entity.try_get<ECS::Mesh>();

                // This format captures placed models, not every possible
                // gameplay-only entity a future scene might contain.
                if (mesh == nullptr)
                    return;
                
                const auto fail = [&](const std::string& message)
                {
                    error = "Entity " + std::to_string(entity.id())
                          + ": " + message;
                };
                
                
                const auto* transform = entity.try_get<AcornData::EulerTransform>();
                const auto* name = entity.try_get<ECS::Name>();
                const auto* source = entity.try_get<Assets::ModelSource>();
                
                if (transform == nullptr || 
                    name == nullptr || 
                    source == nullptr)
                {
                    fail("Placed model lacks Transform, Name, or ModelSource.");
                    return;
                }
                
                const auto& model = mesh->model;
                
                if (source->filePath.empty())
                {
                    fail("Model source path is empty.");
                    return;
                }
                
                if (!CanSaveTransform(*transform) || 
                    !CanSaveTransform(model.transform))
                {
                    fail("Transforms must be finite and have positive scales.");
                    return;
                }
                
                
                // Version 2 cannot represent per-instance node overrides.
                const bool hasNodeOverrides = std::any_of(
                    model.nodeOverrides.begin(), 
                    model.nodeOverrides.end(),
                    [](const auto& value)
                    {
                        return value.has_value();
                    });
                    
                if (hasNodeOverrides)
                {
                    fail("Scene format version 2 cannot save node overrides.");
                    return;
                }
                    
                // AddObject currently gives each placement one whole-model
                // material. Capture that actual material, not old tint inputs.
                const auto* material = 
                    Assets::Find<AcornData::Material>(
                    scene.world,
                    model.wholeMaterialOverride.value);
                
                if (material == nullptr)
                {
                    fail("Expected a valid whole-model material for object \"" 
                        + name->value + "\".");
                    return;
                }
                
                if (!AcornMath::IsUnitValueInterval(material->baseColor.r) ||
                    !AcornMath::IsUnitValueInterval(material->baseColor.g) ||
                    !AcornMath::IsUnitValueInterval(material->baseColor.b) ||
                    !AcornMath::IsUnitValueInterval(material->vertexColorWeight) ||
                    !AcornMath::IsUnitValueInterval(material->textureTintStrength))
                {
                    fail("Material values are outside the scene format's range.");
                    return;
                }
                
                AcornData::SceneObjectDescription sceneObject; 
                sceneObject.name = name->value;
                sceneObject.source = *source;
                sceneObject.transform = *transform;
                sceneObject.visualTransform = model.transform;
                
                sceneObject.appearance.visible = 
                    model.renderSettings.visible;
                sceneObject.appearance.lightingRequested =
                    model.renderSettings.lightingRequested;
               
                // Reverse the existing MakeMaterial conversion.
                sceneObject.appearance.overrideColor = true;
                sceneObject.appearance.tintColor = material->baseColor;
                sceneObject.appearance.tintAlpha =  1.0f - material->vertexColorWeight;
                sceneObject.appearance.tintTextureAlpha = material->textureTintStrength;
                sceneObject.appearance.textureExpected = material->textureExpected;
               
                if (material->diffuseTexture.value != 0)
                {
                    const auto* texture = Assets::Find<AcornData::Texture>(
                        scene.world,
                        material->diffuseTexture.value);
                    
                    if (texture == nullptr || texture->path.empty())
                    {
                        fail("Texture reference has no recoverable source path.");
                        return;
                    }
                    
                    sceneObject.textureFilePath = texture->path;
                }
                else if (material->textureExpected)
                {
                    // A failed path lookup currently loses the requested
                    // path in runtime data. Do not silently save it away.
                    fail("A requested texture is missing its source record.");
                    return;
                }
                
                result.objects.push_back(std::move(sceneObject));
            });
            
        
        if (!error.empty())
        {
            return false;
        }
        
        if (result.objects.empty())
        {
            error = "The current scene format requires at least one placed object.";
            return false;
        }
        
        output = std::move(result);
        return true; 
    }

    
    
    bool SaveLevel(const Scene& scene, const std::filesystem::path& path, std::string& error)
    {
        AcornData::SceneDescription description;

        if (!CaptureLevel(scene, description, error))
            return false;

        const auto directory = path.parent_path();
        
        if (!directory.empty())
        {
            std::error_code directoryError;
            std::filesystem::create_directories(directory, directoryError);
            
            if (directoryError)
            {
                error = "Cannot create save directory: "
                      + directoryError.message();
                return false;
            }
        }
        
        return SceneFile::Write(path, description, error);
    }
    
    
}
