#pragma once

// Project headers
#include "assets/AssetService.h"
#include "assets/NativeGpuResidency.h"
#include "assets/NativeTextureResidency.h"
#include "SceneDefinition.h"

// Standard library 
#include <memory>
#include <span>
#include <unordered_map>
#include <optional>

// Third-party libraries
#include <flecs.h>


namespace Rendering
{
    struct RenderSettings;
    
    // Where one view is drawn and the matrices it is drawn with. Rectangle is in
    // framebuffer pixels with OpenGL's origin (bottom-left), same as glViewport.
    struct ViewInfo
    {
        glm::mat4 view{1.0f};
        glm::mat4 projection{1.0f};
        int x = 0, y = 0, width = 0, height = 0;
        bool orthographic = false;
    };
}

namespace Input
{
    struct PlayerInput;
}


class ShaderProgram;





namespace Scenes
{
    
    
    // One loaded scene owns one Flecs world. Asset and GPU services outlive it.
    class SceneRuntime
    {
    public:
        static std::unique_ptr<SceneRuntime> Create(
            const AcornData::SceneDefinition& authored, Assets::AssetService& assets,
            Assets::NativeGpuResidency& gpu, Assets::NativeTextureResidency& images,
            std::string& error);
        
        flecs::world& World() { return world_; }
        const AcornData::SceneDefinition& Authored() const { return authored_; }
        std::size_t PlayerCount() const { return views_.size(); }
        bool GoalReached() const { return goalReached_; }
        
        [[nodiscard]] bool SetViewBackground(std::size_t index, glm::vec3 color);
        [[nodiscard]] bool ToggleViewProjection(std::size_t index);
        
        // Copy current placement and authored settings into a scene definition.
        // Runtime input, lag history, Flecs IDs, and GPU state are excluded.
        [[nodiscard]] bool CaptureDefinition(AcornData::SceneDefinition& output,
            std::string& error) const;
        // Explicitly save the current placed poses/settings as new authored starts.
        [[nodiscard]] bool SavePlacement(const std::filesystem::path& path,
            std::string& error) const;
        [[nodiscard]] bool SetPlayerEnabled(std::size_t index, bool enabled);
        // Pass a positive frame duration for simulation. Zero consumes no
        // simulation time and leaves world systems unrun.
        [[nodiscard]] bool Advance(float seconds, std::span<const Input::PlayerInput> inputs,
            std::string& error);
        [[nodiscard]] bool Draw(const ShaderProgram& shader, int width, int height,
            std::string& error);
        
        
        // 'index' is the player/view index. Returns nullopt if the view is disabled,
        // missing its camera, or has no drawable area. Pass the same framebuffer size
        // that Draw() receives.
        [[nodiscard]] std::optional<Rendering::ViewInfo> GetViewInfo(std::size_t index, int width, int height) const;
        
    private:
        struct PlayerBody {}; // (PlayerBody, model entity) on the player.
        struct BodyLocal { ECS::Transform pose{}; };
        
        SceneRuntime(const AcornData::SceneDefinition& authored,
            Assets::AssetService& assets, Assets::NativeGpuResidency& gpu,
            Assets::NativeTextureResidency& images);
        
        [[nodiscard]] bool Build(std::string& error);
        void FollowBodies();
        
        struct View { flecs::entity_t player = 0, camera = 0, body = 0; bool enabled = true; glm::vec3 background{}; std::uint64_t placementId = 0; };
        AcornData::SceneDefinition authored_;
        Assets::AssetService& assets_;
        Assets::NativeGpuResidency& gpu_;
        Assets::NativeTextureResidency& images_;
        flecs::world world_;
        std::unordered_map<std::uint64_t, flecs::entity_t> modelEntities_;
        
        struct ViewRect { int x = 0, y = 0, width = 0, height = 0; };
        // 'ordinal' counts enabled views only, 'count' is the number of enabled views.
        [[nodiscard]] ViewRect LayoutRect(int ordinal, int count, int width, int height) const;
        std::vector<View> views_;
        
        bool goalArmed_ = false;
        bool goalReached_ = false;
    };
    
}
