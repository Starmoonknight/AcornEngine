#pragma once

// Project headers
#include "AcornData.h"
#include "ecs/Components.h"
#include "graphics/AssetAccess.h"
#include "graphics/ModelCache.h"
#include "graphics/Camera.h"
#include "graphics/ModelInstance.h"
#include "input/InputContext.h"
#include "Palette.h"

// Standard library
#include <array>
#include <filesystem>
#include <unordered_map>
#include <string>
#include <vector>

// Third-party libraries
#include <glm/glm.hpp>     
#include <flecs.h>



class ShaderProgram;

namespace Assets
{
    class FlatModelAssets;
}



namespace AcornData
{
    
    
    struct Sun
    {
        glm::vec3 lightColor{1.0f};
        float lightStrength = 1.0f;
        float sunAngleDegrees = 0.0f;
    };


    // Initial world-space pose for one player.
    // rotationDegrees uses the existing XYZ convention: X acts first,
    // then Y, then Z. An unrotated camera faces -Z.
    // These starting values do not change when the player moves.
    struct PlayerStart
    {
        glm::vec3 position{0.0f};
        glm::vec3 rotationDegrees{0.0f};
    };

    enum class SplitScreenSettings
    {
        VerticalSplit,              // Vertical dividing lines: views arranged left to right.
        HorizontalSplit,            // Horizontal dividing lines: views arranged bottom to top.
        GridSplit,                  // Discord or Teams similar layout 
    };


    struct SceneSettings
    {
        glm::vec3 defaultBackgroundColor{Palette::paleSkyBlue};
        
        Sun sun{}; 
        
        SplitScreenSettings splitScreen = SplitScreenSettings::VerticalSplit;
    };

    
    // Serializable construction data for one placed model.
    // World placement and local visual placement are stored separately.
    // Asset paths are saved; runtime entity IDs and GPU handles are not.
    struct SceneObjectDescription
    {
        // Display label. An empty label falls back to the model path.
        std::string name;
        
        Assets::ModelSource source;
        
        // Main world-space placement of the entity.
        EulerTransform transform; 
        
        ModelRenderSettings appearance;
        std::string textureFilePath;
        
        // Model placement relative to the entity's world transform.
        EulerTransform visualTransform;
    };

    // Description of a level before it is instantiated.
    // Does not own runtime objects, cameras, or uploaded GPU resources.
    //
    // Runtime does not modify this description.
    struct SceneDescription
    {
        std::string name;
        int sceneID = -1;
        SceneSettings settings;

        std::array<PlayerStart, 2> playerStarts;
        glm::vec3 goalPosition{0.0f};

        std::vector<SceneObjectDescription> objects;
    };
    
}




// temp for the player showcase 
struct SceneUpdateResult
{
    // The caller decides what level to load.
    // UpdateScene itself never clears or replaces the scene.
    bool goalReached = false;
};


struct FramebufferSize
{
    int width = 0;
    int height = 0;
};


// Scene-owned camera and per-view presentation settings.
// The current player convention is cameras[0] for player 1,
// cameras[1] for player 2. ID is a label, not automatic vector lookup.
struct SceneCamera
{
    int ID = -1;   // -1 means unassigned.
    bool enabled = true; 
    Rendering::CameraData camera;

    glm::vec3 backgroundColor{0.0f};
    
    // Temporary orbit-demo state. Ordinary player cameras do not use
    // these fields unless some orbit-update code is explicitly called.
    glm::vec3 target{0.0f};
    glm::vec3 startingOffset{4.0f, 5.0f, 7.0f};
    float orbitAngleDegrees = 0.0f;
    
    
    // Skip this entity when drawing through this camera.
    // Used to hide the player's own body in first-person view.
    // Zero means no entity is hidden.
    // NOTE:  Find better way to do this later like masks, or make it list temporarily, to allow more ignored objects 
    flecs::entity_t hiddenEntity = 0;
};




// Loaded texture records indexed by the paths stored in scene descriptions.
using SceneTextureLookup =  
    std::unordered_map<std::string, AcornData::TextureEntityId>;


struct Scene
{
    // Borrowed application resources. Scene does not destroy these.
    // They must outlive every scene and preview using them.
    Assets::ModelCache& modelCache;
    flecs::world& world;
    Assets::FlatModelAssets& flatModels;
    
    
    // Identity of the shared engine default material.
    AcornData::MaterialEntityId fallbackMaterial{};
    
    // Material entities created exclusively for this scene's objects/players.
    // Note to Self:  Never add shared asset materials or fallbackMaterial to this list.
    std::vector<AcornData::MaterialEntityId> privateMaterials;

    // Store a material in Flecs and track responsibility for deleting it.
    // Its referenced texture remains shared.
    AcornData::MaterialEntityId CreatePrivateMaterial(
        const AcornData::Material& material);
    
    
    // Root entity whose children belong to this scene.
    // Created on the first placed-object insertion.
    // Clear destroys this root and its children.
    flecs::entity_t ownedSceneRoot = 0;

    // Scene root selected for drawing.
    // Normally equals ownedSceneRoot.
    // Carousel layout copies borrow this ID without owning its entities.
    flecs::entity_t renderSceneRoot = 0;
    
    
    
    // Actual camera values owned by this scene.
    // Clear or vector reallocation can invalidate camera references.
    std::vector<SceneCamera> cameras;
    
    AcornData::SceneSettings settings;
    
    std::string name;
    int sceneID = -1;       // Application-assigned label; -1 means unassigned.
    
    
    
    // Initial poses retained independently of moving player/camera state.
    std::array<AcornData::PlayerStart, 2> playerStarts{};
    
    // Runtime goal location used by the goal-completion check.
    glm::vec3 goalPosition{0.0f};
    
    // True after both player entities and their camera bindings are created.
    bool playersReady = false;
    
    // Allows one completion report after players enter the goal.
    // Starts false after loading. Becomes true when all active players
    // are outside the goal, then becomes false when entry is reported.
    // Spawning inside the goal therefore does not immediately finish it.
    bool goalArmed = false;
    
    
    
    
    // Create an empty scene using application-owned asset services.
    // Construction does not load geometry or create placed objects.
    Scene(
        Assets::ModelCache& cache,
        flecs::world& ecs,
        Assets::FlatModelAssets& models,
        AcornData::MaterialEntityId defaultMaterial)
        : modelCache(cache),
          world(ecs),
          flatModels(models),
          fallbackMaterial(defaultMaterial)
    {
    }

    // Clear scene contents and delete the private material entities that were created.
    // Shared assets remain alive. The borrowed Flecs world must outlive this scene.
    ~Scene()
    {
        Clear();
    }
    
    // Scene owns an ECS root and private material records.
    // Copying those ownership IDs would create competing owners.
    // Copying and moving remain disabled.
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    Scene(Scene&&) = delete;
    Scene& operator=(Scene&&) = delete;
    
    
    
    // Create a scene-owned ECS entity using shared model geometry.
    // Stores world placement, visual data, name, membership, and model source.
    // Returns an empty entity handle if geometry loading fails.
    flecs::entity AddObject(
        const AcornData::SceneObjectDescription& description,
        AcornData::TextureEntityId texture = {});
    
    
    // Enable or disable the second player's input, body, and camera.
    // The first player remains active.
    void SetMultiplayerEnabled(bool enabled);

    // Follow player world positions and authoritative quaternion orientations.
    // Eye offsets are rotated but are not scaled by entity or visual scale.
    // Does not move players or modify their local visual transforms.
    //
    // NOTE:    This is only a temp funciton. The scene should not need to know every camera-following behavior.
    //          Later the update/tick/schedule needs to be a thing, 
    //          Scheduling: ensure camera updates happen after movement and before rendering.
    //          And any Camera behavior: determine where a camera goes, what it follows, and how it responds, is separate.
    //          Also so that it is not hard coded one player = one camera. 
    void SyncPlayerCameras();
    
    
    
    // Delete runtime entities, including players, before their private materials.
    // Reset cameras, metadata, and player readiness.
    // Shared assets and application-owned GPU geometry remain alive.
    //
    //  Note:   If I get any event system up and running maybe make this an event 
    //          so other scripts can know when pointers are stale? 
    void Clear();
    
    
    // Assigns framebuffer-pixel rectangles to enabled cameras.
    // Clears disabled cameras' rectangles. Zero drawable area produces
    // no valid viewports. Does not call glViewport or draw anything.
    // Reconfigure after loading, resizing, or changing enabled cameras.
    void ConfigureSceneViewports(const FramebufferSize& framebuffer);
    
    
    // Note: temp for player showcase 
    // Applies player actions and checks goal completion.
    // Does not poll devices, draw, or load another scene.
    //
    // multiplayerEnabled is application state, so it survives scene changes.
    // skipGameplay preserves freshly loaded poses and skips goal detection
    // on a frame in which the caller has already replaced the scene.
    SceneUpdateResult UpdateScene(
        float deltaTime,
        const std::array<Input::PlayerInput, 2>& playerInputs,
        bool multiplayerEnabled,
        bool skipGameplay);
    
    
    // Clear the framebuffer and draw scene contents through each enabled camera.
    // Configures each view's viewport, scissor rectangle, and background.
    // Does not update gameplay. Disables scissor testing before returning.
    // Note:    Model matrices are currently recalculated for each camera.
    void DrawScene(const ShaderProgram& shader);
    
    
    // Draw scene contents through one camera without changing viewports or clearing.
    // Used by ordinary scene drawing and carousel drawing.
    void DrawModelsForCamera(
        const ShaderProgram& shader,
        const Rendering::CameraMatrices& matrices,
        const SceneCamera& sceneCamera) const;
    
};





// Replace destination with entities created from the description.
// Resolve texture paths before creating each entity's private material.
// A missing texture retains the renderer's missing-texture diagnostic.
// A reported model-load failure clears the partially loaded scene.
bool LoadSceneFromDescription(
    Scene& destination,
    const AcornData::SceneDescription& description,
    const SceneTextureLookup& textures);












// Note:    
//          Future encapsulation: protect scene ownership IDs and private-material lists.
//          Clearing the model cache while live assets borrow its geometry is invalid.




// Note:    
//          Need to distinguish a scene being played in editor VS being edited for saving. 
//          Saving scene = saving all current placements, and cannot save during editor-runtime playmode? 



// Note:    
//          Remove camera from scene automatically, there should be an editor viewport camera for editing. 
//          And something for PlayerCameraManager, but that will probably be created / managed by PlayerController 




// Note: Look into tick groups so that Scene.update can update all registered components / classes in 
// the tick group order. Moving the DrawScene() into a tickgroup as well, something like:
// - Pre physics
// - During Physics         (and look into normal update VS fixed update handling)
// - Post Physics 
// - Post Update Work
// 
// or: 
// - Update
// - Fixed Update 
// - Late Update 
