#pragma once


// Project headers
#include "AcornMath.h"
#include "graphics/ModelCache.h" 
#include "graphics/Camera.h"
#include "graphics/GpuModel.h"
#include "graphics/Renderer.h"
#include "graphics/ModelInstance.h"
#include "graphics/Texture.h"
#include "Palette.h"


// Standard library


// Third-party libraries
#include <glfw/glfw3.h>
#include <glm/glm.hpp>     
#include "stb_image.h"

namespace AcornData
{
    struct SceneDescription;
}

struct Scene;
struct SceneCamera;

namespace Demo
{
    
    
    struct GeometryRuntimeValues_Inputs
    {
        bool bPreviousPress_Space = false;
        
        // Scale
        bool bPreviousPress_Q = false;
        bool bPreviousPress_W = false;
        bool bPreviousPress_E = false;
        
        // Rotation
        bool bPreviousPress_A = false;
        bool bPreviousPress_S = false;
        bool bPreviousPress_D = false;
        
        // Location
        bool bPreviousPress_Z = false;
        bool bPreviousPress_X = false;
        bool bPreviousPress_C = false;
    };
    
    
    struct GeometryRuntimeValues_Transforms
    {   
        // Scale
        bool bScaleX = false;
        bool bScaleY = false;
        bool bScaleZ = false;
        
        glm::vec3 scale = glm::vec3(1.0f);
        
        bool bGrowingX = true;
        bool bGrowingY = true;
        bool bGrowingZ = true;
    
        // Rotation
        bool bRotateX = false;
        bool bRotateY = false;
        bool bRotateZ = false;
    
        glm::vec3 rotationDegrees = glm::vec3 (0.0f);
    
        // Location
        bool bTranslateX = false;
        bool bTranslateY = false;
        bool bTranslateZ = false;
        
        glm::vec3 translation = glm::vec3 (0.0f);
        
        bool bPositivMovementX = true; 
        bool bPositivMovementY = true; 
        bool bPositivMovementZ = true; 
    };
    
    
    
    
    void HandleRuntimeInputs(
        GLFWwindow* window, 
        GeometryRuntimeValues_Inputs& inputs, 
        GeometryRuntimeValues_Transforms& values);
    
    
    
    void Update_Transforms(GeometryRuntimeValues_Transforms& values, float deltaTime);
    
    
    
    
    
    
    void UpdateModelPair(
        GLFWwindow* window,
        GeometryRuntimeValues_Inputs& inputs,
        GeometryRuntimeValues_Transforms& animation,
        AcornData::ModelInstance& left,
        AcornData::ModelInstance& right,
        float deltaTime); 
    
    
    
    
    void SetCameraOrbitPose(
        Rendering::CameraData& camera,
        const glm::vec3& target,
        float angleDegrees,
        glm::vec3 startingOffset);
    
    
    
    void UpdateOrbitingCamera(SceneCamera& camera, float deltaTime);
    
    
    void UpdateCameraPos(
        GLFWwindow* window, 
        Rendering::CameraData& cameraData, 
        float cameraSpeed, 
        float deltaTime);
    
    
    
    // move to scene? 
    glm::vec3 SpinTheSun(float deltaTime, float& sunAngleDegrees);
    
    
    
    
    
    
    
    
    // Run a compact model-hierarchy and scene-lifetime check.
    // Borrows application services from the supplied scene.
    // Does not change that scene's entities or cameras.
    // Requires a current OpenGL context.
    bool RunModelChecks(Scene& applicationScene);
    
    
    // Temporary visual test for the named car's generated flat mesh nodes.
    // Replaces this instance's node overrides; does not edit the shared asset.
    // Call once per frame before drawing.
    void AnimateNodeSeparation(Scene& scene, float timeSeconds);
    
    
    
    
    // Create two scene-owned player entities from the retained starting poses.
    // Uses shared model geometry and scene-owned private materials.
    // Binds each player to its input slot and scene camera.
    // Requires a freshly loaded scene with two cameras.
    // A model-load failure clears the partially constructed scene.
    bool CreatePlayers(
        Scene& scene,
        AcornData::TextureEntityId texture,
        const std::string& filePath);
    
    
    
    std::array<AcornData::SceneDescription, 3> MakeDemoScenes(); 
    
    
    
    // Add importer-comparison placements using a shared texture reference.
    // The scene owns the placements; application services own shared assets.
    void PopulateComparison_Backpack(
        Scene& loaded,
        AcornData::TextureEntityId texture);
    
    void PopulateComparison_Teapot(
        Scene& loaded,
        AcornData::TextureEntityId texture);
    
    
    void PopulateComparison_Ipshead(
        Scene& loaded,
        AcornData::TextureEntityId texture);
    
    
    void PopulateComparison_Cube(
        Scene& loaded,
        AcornData::TextureEntityId texture);
    
    
    void PopulateComparison_Pine(
        Scene& loaded,
        AcornData::TextureEntityId texture);
    
    
    void PopulateComparison_SportsCar(
        Scene& loaded,
        AcornData::TextureEntityId texture);
    
    
    
    
    // --------------- Making Scenes --------------------
    
    // Structs to make a scene, that will then be used to save a scene as a file, 
    // that can then be used to load scenes instead of using these hardcode structs. 
    
    
    struct ForestScene
    {
        static AcornData::SceneDescription Build();
    };

    struct TeapotScene
    {
        static AcornData::SceneDescription Build();
    };
    
    struct PillarScene
    {
        static AcornData::SceneDescription Build();
    };
    
}

