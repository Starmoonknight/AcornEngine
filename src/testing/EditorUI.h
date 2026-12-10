#pragma once

// Standard libraries 
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector> 
#include <unordered_map>

// Third-party libraries 
#include <flecs.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>  
#include <glm/gtc/quaternion.hpp>   


namespace Rendering
{
    struct ViewInfo; 
}





namespace Demo
{
    
    struct EditorIntent 
    {
        std::optional<std::size_t> requestedScene;
        bool save = false;
        bool reload = false;
    };
    
    
    enum class GizmoMode { Translate, Rotate, Scale };

    

    struct ImGuiManager
    {
        [[nodiscard]] bool InitializeImGui(GLFWwindow* window); 
        void Shutdown(); 
        
        // Build the UI overlays for this frame, and returns the selected intent for scene changes 
        EditorIntent UpdateImGui(std::span<const char* const> sceneNames, flecs::world* world); 
        void DrawImGui(); 
        void DrawGizmo(flecs::world& world, const Rendering::ViewInfo& v, int fbHeight); 
        
        void EndFrame_NoDraw();
        
        void ResetEditState();      // call when the scene changes
        
    private:
        void DrawMovable(flecs::world& world); 
        
        struct RotationCache { glm::vec3 degrees{0.0f}; glm::quat source{1, 0, 0, 0}; };
        std::unordered_map<flecs::entity_t, RotationCache> rotationCache_;
        
        std::optional<flecs::entity_t> selected_;
        GizmoMode mode_ = GizmoMode::Translate;
    };

    
}



