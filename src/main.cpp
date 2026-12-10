// Project headers
#include "assets/AssetService.h"
#include "assets/NativeGpuResidency.h"
#include "assets/NativeTextureResidency.h"
#include "graphics/OpenGLErrors.h"
#include "graphics/Renderer.h"
#include "graphics/ShaderProgram.h"
#include "input/InputContext.h"
#include "input/InputSystem.h"
#include "scene/SceneDefinition.h"
#include "scene/SceneRuntime.h"

#include "testing/EditorUI.h"

// Standard library
#include <array>
#include <chrono>       // For measuring application load time 
#include <filesystem>
#include <iostream>     // std::cout and std::cerr for diagnostics
#include <memory>
#include <string>
#include <vector>       // Mesh data and temporary OBJ attribute lists


// Third-party libraries 
#include <imgui.h>                          // got recommendation to keep before glfw3?

// Third-party libraries - OpenGL
#include <glad/glad.h>                      // Keep glad include before GLFW include 
#include <glfw/glfw3.h>                     // Window, context, input, and timing

// Third-party libraries - GLM
#include <glm/glm.hpp>                      // Vectors, matrices, dot and cross products



namespace
{
    constexpr int WindowWidth = 1200;
    constexpr int WindowHeight = 1000;
    
    constexpr std::array SceneNames{"basic_01", "basic_02", "basic_03",
        "autumn_forest", "teapot_space", "basalt_gallery"};
        
    
    // gets GLFW errors, automatic
    void glfwErrorCallback(int error, const char* description)
    {
        std::cerr << "GLFW error (" << error << "): " << description << '\n';
    }
    
    /*
    // gets GLFW errors, automatic      (not in use, just looking at setup)
    void APIENTRY OpenGLDebugCallback(
        GLenum source,
        GLenum type,
        GLuint id,
        GLenum severity,
        GLsizei length,
        const GLchar* message,
        const void* userParam)
    {
        std::cerr << "[OpenGL]["
                  << (type == GL_DEBUG_TYPE_ERROR ? "Error" : "Debug")
                  << "][ID " << id << "] "
                  << message << '\n';
    }
    */
    
        

    
    struct FrameClock
    {
        double previous = 0.0;
        void Reset() { previous = glfwGetTime(); }
        float Tick()
        {
            const double now = glfwGetTime();
            const float deltaTime = static_cast<float>(now - previous);
            previous = now;
            return deltaTime;
        }
    };

    
    bool InitializeProgram()
    {
        // link function GLFW calls when error happens, 
        // set before glfwInit lets it report initialization errors 
        glfwSetErrorCallback(glfwErrorCallback);
        
        if (glfwInit() != GLFW_TRUE)
        {
            std::cout << "[Startup] Failed to initialize GLFW." << '\n';
            return false;
        }
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    
        // Apple not possible on 4.6    :( 
#ifdef __APPLE__
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    
        return true;
    }
    
    
    
    GLFWwindow* CreateWindow()
    {
        /*
        //       (not in use, just looking at setup)
        // setting up a callback on errors for OpenGL, before creating window/context: 
        //glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
        */
        
        GLFWwindow *window = glfwCreateWindow(WindowWidth, WindowHeight, "Acorn", 
            nullptr, nullptr);
        if (window == nullptr)
        {
            std::cout << "[Startup] Failed to create GLFW window"  << '\n';
            return nullptr;
        }
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1); // Present at the display refresh rate when supported.
        
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
        {
            std::cout << "[Startup] Failed to initialize GLAD\n";
        
            glfwDestroyWindow(window);
            return nullptr;
        }
        
        /*
        //       (not in use, just looking at setup)
        // setting up a callback on errors for OpenGL, after the context is current and GLAD successfully loaded:
        //glEnable(GL_DEBUG_OUTPUT);
        //glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        //glDebugMessageCallback(OpenGLDebugCallback, nullptr);
        */
        
    
        return window; 
    }
    
    
}





int main(int argc, char **argv) {
    
    // Temp program time measurement 
    const auto startupStart = std::chrono::steady_clock::now();
    std::cerr << "[Startup] Entered main\n";
    
    
    // ---- Setup Window ---- 
    std::cout << "hello world!" << '\n';   // std::endl;
    if (!InitializeProgram())
    {
        return -1;
    }
    GLFWwindow *window = CreateWindow();    
    if (window == nullptr)
    {
        glfwTerminate();
        return -1;
    }
    
    
    // All GL owners in this scope finish before the window/context is destroyed.
    {     
        
        // ---- Setup Input ---- 
        // Destroyed when this scope ends, before glfwDestroyWindow().
        Input::InputSystem input(window);
        
        // ---- Setup ImGui ---- 
        Demo::ImGuiManager imgui; 
        if (!imgui.InitializeImGui(window))
        {
            std::cerr << "[Startup] ImGui cooked\n";
        }
        
        
        // ---- Setup Shader Program ---- 
        ShaderProgram shader("shaders/basic.vert", "shaders/basic.frag");
        if (!shader.IsValid())
        {
            std::cerr << "[Startup] Required shader failed; exiting.\n";
            
            glfwDestroyWindow(window);
            glfwTerminate();
            return -1;
        }
        CheckOpenGLErrors("shader setup");
        glEnable(GL_DEPTH_TEST);
        
        
        // ---- Paths for IO ---- 
        // Relative model paths are resolved against this directory.
        // The run configuration must start the program in the asset root        
        const std::filesystem::path projectRoot = std::filesystem::current_path(); 
        Assets::AssetService assets(projectRoot / "assets" / "content");
        Assets::NativeGpuResidency gpu;
        Assets::NativeTextureResidency images(projectRoot);
        std::string error;
        if (!assets.Scan(error)) std::cerr << "[Assets] " << error << '\n';

        // ---- Preparing for Scene ---- 
        std::unique_ptr<Scenes::SceneRuntime> scene;
        std::size_t sceneIndex = 0;
        bool multiplayerEnabled = true;
        bool blackBackground = false;
        Rendering::RenderSettings renderSettings{};
        
        // ---- Scene IO ---- 
        // Lambda's for making and saving scene paths
        auto scenePath = [&](std::size_t index)
        { return projectRoot / "assets" / "scenes" / (std::string(SceneNames[index]) + ".acscene"); };
        auto savePath = [&](std::size_t index)
        { return projectRoot / "assets" / "saved_scenes" / (std::string(SceneNames[index]) + ".acscene"); };
        
        // Lambda for switching between the test scenes using a scene index 
        auto switchScene = [&](std::size_t index, const std::filesystem::path& path) -> bool
        {
            if (index >= SceneNames.size()) return false;
            
            AcornData::SceneDefinition authored;
            if (!SceneDefinitionIO::Read(path, authored, error))
            { std::cerr << "[Scene] " << error << '\n'; return false; }
            auto candidate = Scenes::SceneRuntime::Create(authored, assets, gpu, images, error);
            if (!candidate)
            { std::cerr << "[Scene] " << error << '\n'; return false; }
            if (candidate->PlayerCount() > 1)
                (void)candidate->SetPlayerEnabled(1, multiplayerEnabled);
            scene = std::move(candidate); // Previous world's entities die here.
            
            // --------- ImGui Scene-object cache reset --------- 
            imgui.ResetEditState(); 
            
            sceneIndex = index;
            glfwSetWindowTitle(window, authored.name.c_str());
            return true;
        };
        
        
        // ---- Finishing setup before main loop ---- 
        if (!switchScene(0, scenePath(0)))
            std::cerr << "[Startup] Use keys 1-6 to select a native scene.\n";
        FrameClock clock;
        clock.Reset();
        
        
        
        
        // ---- main loop ---- 
        while(!glfwWindowShouldClose(window))
        {
            
            // --------- Collect Inputs --------- 
            input.Update();                                 // glfwPollEvents(); inside the input.Update, ImGui needs this first
            
            
            // --------- ImGui Start Frame? --------- 
            const Demo::EditorIntent ui = imgui.UpdateImGui(SceneNames, scene ? &scene->World() : nullptr);
            
            Demo::FrameInput actions = Demo::ReadFrameInput(input);     // the normal keyboard inputs 
            if (ImGui::GetIO().WantTextInput) actions = {};          // typing in a field shouldn't move players
            
            
            // --------- Set Input Intent --------- 
            if (actions.quit) glfwSetWindowShouldClose(window, GLFW_TRUE);
            if (actions.toggleWireframe) renderSettings.wireframe = !renderSettings.wireframe;
            if (actions.toggleCulling) renderSettings.cullFaces = !renderSettings.cullFaces;
            if (actions.toggleBackground) blackBackground = !blackBackground;
            if (actions.toggleMultiplayer)
            {
                multiplayerEnabled = !multiplayerEnabled;
                if (scene && scene->PlayerCount() > 1)
                    (void)scene->SetPlayerEnabled(1, multiplayerEnabled);
            }
            
            // get deltaTime 
            float seconds = clock.Tick();
            
            
            // --------- Handle ImGui Input + normal Input --------- 
            const std::optional<size_t> requestedScene = ui.requestedScene ? ui.requestedScene : actions.requestedScene;
            const bool reloadScene    = ui.reload || actions.reloadSavedScene;
            const bool saveScene      = ui.save   || actions.saveScene;
            
            // --------- Handle manual scene change request --------- 
            bool switched = false;          // to avoid some behavior right after a scene switch     
            if (requestedScene && *requestedScene < SceneNames.size())
            {
                switched = switchScene(*requestedScene, scenePath(*requestedScene));
            }
            else if (reloadScene)
            {
                switched = switchScene(sceneIndex, savePath(sceneIndex));
            }
            
            if (switched)
            { clock.Reset(); seconds = 0.0f; }
            
            
            // --------- Update scene logic --------- 
            if (scene)
            {
                if (actions.toggleProjection && scene->PlayerCount() > 0)
                    (void)scene->ToggleViewProjection(0);
                
                if (scene->PlayerCount() > 0)
                {
                    (void)scene->SetViewBackground(0, blackBackground
                        ? glm::vec3(0.0f) : scene->Authored().players[0].backgroundColor);
                }
                
                std::vector<Input::PlayerInput> playerInputs(scene->PlayerCount());
                for (std::size_t i = 0; i < playerInputs.size() && i < actions.players.size(); ++i)
                    playerInputs[i] = actions.players[i];
                
                if (!switched && !scene->Advance(seconds, playerInputs, error))
                    std::cerr << "[Scene] " << error << '\n';
                
                if (!switched && scene->GoalReached())
                {
                    const auto next = (sceneIndex + 1) % SceneNames.size();
                    if (switchScene(next, scenePath(next)))
                    { clock.Reset(); }
                }
                
                if (saveScene)
                {
                    if (scene->SavePlacement(savePath(sceneIndex), error))
                        std::cout << "[Save] " << savePath(sceneIndex).string() << '\n';
                    else std::cerr << "[Save] " << error << '\n';
                }
            }
            
            // --------- Apply presentation settings --------- 
            int width = 0, height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            
            if (scene)
            {
                if (const auto info = scene->GetViewInfo(0, width, height))
                {
                    imgui.DrawGizmo(scene->World(), *info, height);
                }
            }
            
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            
            
            if (width > 0 && height > 0)
            {
                Rendering::ApplyRenderSettings(renderSettings);
                if (scene && !scene->Draw(shader, width, height, error))
                    std::cerr << "[Draw] " << error << '\n';
                CheckOpenGLErrors("scene draw");
                
                
                // --------- ImGui Render Frame? --------- 
                imgui.DrawImGui(); 
                
                glfwSwapBuffers(window);
            }
            else
            {
                imgui.EndFrame_NoDraw(); 
            }
        }
        
        
        // --------- Cleanup --------- 
        imgui.Shutdown(); 
        scene.reset();
        images.Clear();
        gpu.Clear();
        glDeleteProgram(shader.ID);
        
    }  // GPU model/mesh destructors should run here as they go out of scope, before context shutdown.
    
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}


