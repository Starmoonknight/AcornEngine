#include "EditorUI.h"

// Project headers
#include "assets/NativeModelInstance.h"
#include "ecs/ComponentOps.h"
#include "ecs/Components.h"
#include "ecs/PlayerCharacter.h"
#include "ecs/PlayerData.h"
#include "ecs/Transform.h"

// Standard libraries 
#include <algorithm>
#include <iostream>

// Third-party libraries 
#include <imgui.h>                          // got recommendation to keep before glfw3?
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <ImGuizmo.h>                       
#include <glm/gtc/type_ptr.hpp>

#include "scene/SceneRuntime.h"


namespace 
{
    
    void StartImGuiFrame()
    {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        
        ImGui::NewFrame();
        ImGuizmo::BeginFrame();
    }
    
    void EndImGuiFrame()
    {
        ImGui::Render();

        ImGui_ImplOpenGL3_RenderDrawData(
            ImGui::GetDrawData()
        );
    }
    
    void ShutdownImGui()
    {
        ImGui_ImplOpenGL3_Shutdown();
        // restores our callbacks before detach()
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
    
    
    struct Row { flecs::entity_t id; std::string name; bool isPlayer; };
    
    std::vector<Row> CollectRows(const flecs::world& world)
    {
        std::vector<Row> rows;
        
        world.query_builder<const ECS::Player, const ECS::Transform>().build()
            .each([&](const flecs::entity entity, const ECS::Player&, const ECS::Transform&)
            {
                const ECS::Name* name = entity.try_get<ECS::Name>(); 
                rows.push_back(
                    {
                        entity.id(), 
                        name ? name->value : "Player", true
                    });
            }); 
        
        
        // Placed models only: player bodies are ChildOf their player, so skip anything with a parent.
        // .without(flecs::ChildOf, flecs::Wildcard)  skip anything that has a parent
        world.query_builder<const ECS::Transform, const AcornData::NativeModelInstance>()
            .without(flecs::ChildOf, flecs::Wildcard)       
            .build()
            .each([&](const flecs::entity entity, const ECS::Transform&, const AcornData::NativeModelInstance&)
            {
               const auto* name = entity.try_get<ECS::Name>();
                rows.push_back( 
                    {  
                        entity.id(), 
                        name ? name->value : "Model", false  
                    });
            });
        
        // Query order can change as archetypes change; sort so the list doesn't reshuffle.
        std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.id < b.id; });
        return rows;
    }
    
    bool ScaleUsable(const glm::vec3& s)
    {
        return glm::all(glm::greaterThan(glm::abs(s), glm::vec3(1.0e-4f)));
    }
    
    void SnapPlayerCamera(flecs::entity player)
    {
        flecs::entity arm = player.target<ECS::PlayerArm>();
        if (arm.is_alive()) (void)ECS::SpringArmEntity(arm).SnapNext();
    }
    
    
}




/*

    ImGui::Begin();
    BeginImGui();
    
    if (ImGui::Button("Hello"))
    {
        scene->World().entity()
    }
    
    ImGui::End(); 
    EndImGui(); 
*/



namespace Demo
{
    
    
    bool ImGuiManager::InitializeImGui(GLFWwindow* window)
    {
        IMGUI_CHECKVERSION();
        if (!ImGui::CreateContext())
        {
            std::cout << "[Startup] Failed to create ImGui context\n";
            return false;
        }
    
        //ImGuiIO& io = ImGui::GetIO();
        //io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        ImGui::StyleColorsDark();

        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 460");
    
        return true; 
    }

    void ImGuiManager::Shutdown()
    {
        ShutdownImGui();
    }


    EditorIntent ImGuiManager::UpdateImGui(std::span<const char* const> sceneNames, flecs::world* world)    
    {
        StartImGuiFrame();
        EditorIntent intent;
        
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        constexpr float barHeight = 48.0f, panelWidth = 300.0f;
        constexpr ImGuiWindowFlags fixed = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
        
        // ---- Top bar: spans the screen from the upper-left corner ----
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, barHeight));
        ImGui::Begin("Scenes", nullptr, fixed | ImGuiWindowFlags_NoTitleBar);
        if (ImGui::Button("Save Scene"))    intent.save = true; 
        ImGui::SameLine();
        if (ImGui::Button("Reload Scene"))  intent.reload = true;
        ImGui::SameLine(0.0f, 30.0f);
        for (std::size_t i = 0; i < sceneNames.size(); ++i)
        {
            if (i > 0) ImGui::SameLine();
            if (ImGui::Button(sceneNames[i])) intent.requestedScene = i;
        }
        
        // ---- FPS counter, right-aligned in the top bar ----
        const float fps = ImGui::GetIO().Framerate;
        char stats[64];
        std::snprintf(stats, sizeof stats, "%.1f FPS  |  %.2f ms",
                      fps, fps > 0.0f ? 1000.0f / fps : 0.0f);
        
        const ImGuiStyle& style = ImGui::GetStyle();
        const float textWidth = ImGui::CalcTextSize(stats).x;
        const float rightEdge = ImGui::GetWindowWidth() - textWidth - style.WindowPadding.x;
        ImGui::SameLine(std::max(rightEdge, ImGui::GetCursorPosX() + style.ItemSpacing.x));
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "%s", stats);
        
        ImGui::End(); 
        
        
        // ---- Left panel: starts directly under the bar ----
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + barHeight));
        ImGui::SetNextWindowSize(ImVec2(panelWidth, vp->WorkSize.y - barHeight));
        
        ImGui::Begin("Movable", nullptr, fixed);    // scrolls on its own when content overflows
        if (world)
        {   
            if (ImGui::RadioButton("Move",   mode_ == GizmoMode::Translate)) mode_ = GizmoMode::Translate;
            ImGui::SameLine();
            if (ImGui::RadioButton("Rotate", mode_ == GizmoMode::Rotate))    mode_ = GizmoMode::Rotate;
            ImGui::SameLine();
            if (ImGui::RadioButton("Scale",  mode_ == GizmoMode::Scale))     mode_ = GizmoMode::Scale;
            ImGui::Separator();
            
            DrawMovable(*world);
        }
        ImGui::End();
        
        
        return intent;
    }

        
    void ImGuiManager::DrawImGui()
    {
        EndImGuiFrame(); 
    }

    void ImGuiManager::EndFrame_NoDraw()
    {
        ImGui::EndFrame(); 
    }

    void ImGuiManager::ResetEditState()
    {
        rotationCache_.clear();
        selected_.reset();
    } 


    void ImGuiManager::DrawMovable(flecs::world& world)
    {
        for (const Row& row : CollectRows(world))        // query is finished; now safe to write
        {
            ImGui::PushID(std::to_string(row.id).c_str());
            const std::string label = (row.isPlayer ? "[Player] " : "[Model] ") + row.name;
            
            ImGuiTreeNodeFlags flags = (selected_ && *selected_ == row.id) ? ImGuiTreeNodeFlags_Selected : 0;
            const bool open = ImGui::CollapsingHeader(label.c_str(), flags);   // highlights the selected row
            if (ImGui::IsItemClicked()) selected_ = row.id;
            
            if (open)
            {
                flecs::entity entity = world.entity(row.id);
                if (const auto* current = entity.try_get<ECS::Transform>())
                {
                    // Euler angles derived from a quaternion jump between equivalent forms,
                    // so keeping a stable copy and refreshing it only if something else turned the object.
                    RotationCache& cache = rotationCache_[row.id]; 
                    if (current->GetOrientation() != cache.source)              // something else turned it
                    {
                        cache.degrees = current->GetRotationDegrees(); 
                        cache.source = current->GetOrientation();
                    }
                   
                    glm::vec3 position = current->GetPosition();
                    glm::vec3 scale = current->GetScale();
                    //bool changed = false;                                     // for if anything needs syncing with moved object
                    
                    if (ImGui::DragFloat3("Position", &position.x, 0.05f))
                    {
                        (void)ECS::EditExisting<ECS::Transform>(entity,
                            [&](ECS::Transform& t) { t.SetPosition(position); });
                        
                        //changed = true;
                    }
                    
                    if (ImGui::DragFloat3("Rotation", &cache.degrees.x, 0.5f))
                    {
                        (void)ECS::EditExisting<ECS::Transform>(entity, 
                            [&](ECS::Transform& t)
                            {
                                t.SetRotationDegrees(cache.degrees);  
                                cache.source = t.GetOrientation();
                            });
                                       
                        //changed = true;
                    }
                    
                    if (ImGui::DragFloat3("Scale", &scale.x, 0.01f) && ScaleUsable(scale))      // scene validation rejects 0)
                    {
                        (void)ECS::EditExisting<ECS::Transform>(entity, 
                            [&](ECS::Transform& t) { t.SetScale(scale); });
                        
                        //changed = true;
                    }
                    
                    //if (changed && row.isPlayer) { SnapPlayerCamera(entity); }         // in case the camera arm didn't work with this edit         
                }
            }
            
            ImGui::PopID();
        }
    }
    
    
    void ImGuiManager::DrawGizmo(flecs::world& world, const Rendering::ViewInfo& view, int fbHeight)
    {
        if (!selected_) return; 
        flecs::entity entity = world.entity(*selected_);
        const ECS::Transform* transform = entity.try_get<ECS::Transform>();
        if (!transform) return;
        
        ImGuizmo::SetOrthographic(view.orthographic);
        ImGuizmo::SetDrawlist(ImGui::GetBackgroundDrawList());
        
        // GL's viewport origin is bottom-left, ImGui's is top-left
        ImGuizmo::SetRect(
            float(view.x), 
            float(fbHeight - view.y - view.height), 
            float(view.width), 
            float(view.height));
        
        ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE;
        if (mode_ == GizmoMode::Rotate) operation = ImGuizmo::ROTATE;
        else if (mode_ == GizmoMode::Scale) operation = ImGuizmo::SCALE;
        
        glm::mat4 model = transform->ToLocalMatrix();
        if (ImGuizmo::Manipulate(glm::value_ptr(view.view), glm::value_ptr(view.projection),
                             operation, ImGuizmo::LOCAL, glm::value_ptr(model)))
        {
            // Pull position, scale and rotation back out of the edited matrix.
            const glm::vec3 pos = glm::vec3(model[3]);
            
            const glm::vec3 scale{glm::length(glm::vec3(model[0])),
                                  glm::length(glm::vec3(model[1])),
                                  glm::length(glm::vec3(model[2]))};
            
            const glm::mat3 rot{glm::vec3(model[0]) / scale.x,
                                glm::vec3(model[1]) / scale.y,
                                glm::vec3(model[2]) / scale.z};
            
            const glm::quat q = glm::quat_cast(rot);

            (void)ECS::EditExisting<ECS::Transform>(entity, [&](ECS::Transform& tr)
            {
                switch (mode_)
                {
                    case GizmoMode::Translate: tr.SetPosition(pos); break;
                    case GizmoMode::Rotate:    tr.SetOrientation(q); break;
                    case GizmoMode::Scale:     if (ScaleUsable(scale)) tr.SetScale(scale); break;
                }
            });
        }        
    }
    
    
    
}
