// Project headers
#include "graphics/AssetAccess.h"
#include "graphics/Camera.h"
#include "graphics/OpenGLErrors.h"
#include "graphics/Renderer.h"
#include "graphics/ShaderProgram.h" 
#include "graphics/Texture.h"
#include "ecs/SpringArm.h"
#include "ecs/PlayerCharacter.h"
#include "input/InputContext.h"
#include "input/InputSystem.h"
#include "scene/Scene.h"
#include "scene/SceneFile.h"
#include "scene/ScenePersistence.h"
#include "testing/CarouselDemo.h"
#include "testing/Demo.h"

// Standard library
#include <array>
#include <cassert>      // assert 
#include <chrono>       // For measuring application load time 
#include <cmath>        // Scalar math for geometry and animation
#include <filesystem>
#include <iostream>     // std::cout and std::cerr for diagnostics
#include <initializer_list>
#include <unordered_map>
#include <optional>
#include <vector>       // Mesh data and temporary OBJ attribute lists

// Third-party libraries - OpenGL
#include <glad/glad.h>                      // Keep glad include before GLFW include 
#include <glfw/glfw3.h>                     // Window, context, input, and timing

// Third-party libraries - GLM
#include <glm/glm.hpp>                      // Vectors, matrices, dot and cross products
#include <glm/gtc/matrix_transform.hpp>     // Model, view, and projection transforms

// Third-party libraries - stb 
#include "stb_image.h"                      // Texture image loading and vertical flip


namespace
{
    constexpr int WindowWidth = 1200;
    constexpr int WindowHeight = 1000;
    
    constexpr float nearPlane = 0.1f;
    constexpr float farPlane = 100.0f;
    constexpr float FOV = 70.0f;
    
    constexpr glm::vec3 lightColor(1.0f, 1.0f, 1.0f);
    
    
    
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
    
        
    
    bool InitializeProgram()
    {
        // link function GLFW calls when error happens, 
        // set before glfwInit lets it report initialization errors 
        glfwSetErrorCallback(glfwErrorCallback);
        
        if (glfwInit() != GLFW_TRUE)
        {
            std::cout << "Failed to initialize GLFW." << '\n';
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
        
        GLFWwindow *window = glfwCreateWindow(WindowWidth, WindowHeight, "Hello World", nullptr, nullptr);
        if (window == nullptr)
        {
            std::cout << "Failed to create GLFW window"  << '\n';
            return nullptr;
        }
        glfwMakeContextCurrent(window);
        
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
        {
            std::cout << "Failed to initialize GLAD\n";
        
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







namespace Demo
{   
    // move to scene? 
    glm::vec3 SpinTheSun(float deltaTime, float& sunAngleDegrees)
    {
        constexpr float sunSpeedDegreesPerSecond = 65.0f;

        sunAngleDegrees += sunSpeedDegreesPerSecond * deltaTime;
        sunAngleDegrees = std::fmod(sunAngleDegrees, 360.0f);

        const glm::mat4 sunRotation = glm::rotate(
            glm::mat4(1.0f),
            glm::radians(sunAngleDegrees),
            glm::vec3(0.0f, 1.0f, 0.0f)
        );

        return glm::vec3(
            sunRotation * glm::vec4(-1.0f, -0.6f, -0.3f, 0.0f)
        );
    }
    
    
    
}






struct FrameClock
{
    double previousTime = 0.0;
    float deltaTime = 0.0f;

    void Reset(double now)
    {
        previousTime = now;
        deltaTime = 0.0f;
    }

    void Tick(double now)
    {
        deltaTime = static_cast<float>(now - previousTime);
        previousTime = now;
    }
};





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
    
    
    // ---- Setup Shader Program ---- 
    
    ShaderProgram shaderProgram("shaders/basic.vert", "shaders/basic.frag");
    if (!shaderProgram.IsValid())
    {
        std::cerr << "[Startup] Required shader failed; exiting.\n";
        
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    CheckOpenGLErrors("shader setup");
    
    shaderProgram.CacheBasicUniformLocations();     // currently needs to be called every time after linking program 
    
    
    
    // Shader initialization has succeeded above this point.
    // Keeping GPU-owning demo objects inside this scope.
    // Their destructors must run while the OpenGL context still exists.
    { 
        
        
        // ---- Setup Input ---- 
    
        // Destroyed when this scope ends, before glfwDestroyWindow().
        Input::InputSystem input(window);
        
        
        
        // ---- Prepare for Flecs entity system, and model assets cache ---- 
        
        // Relative model paths are resolved against this directory.
        // The run configuration must start the program in the asset root        
        const std::filesystem::path projectRoot = std::filesystem::current_path(); 
        
        
        // Application-owned resources survive individual scene changes.
        // Declaration order gives reverse destruction:
        // scene -> lookup -> world -> geometry cache. 
        Assets::ModelCache modelCache(projectRoot);
        flecs::world world;
        ECS::RegisterPlayerSystem(world);
        ECS::RegisterSpringArmSystem(world);                
        Assets::FlatModelAssets flatModels;
    
        
        
        // ---- Loading Assets  ---- 
        
        // Temp program time measurement 
        const auto assetsStart = std::chrono::steady_clock::now();
        
        
        // loading the testing-texture
        stbi_set_flip_vertically_on_load(true);     // changes stb's loading setting for subsequent loads
        
        GLuint testTexture_crate = Assets::LoadTexture2D("textures/container.jpg"); 
        if (testTexture_crate == 0)
        {
            std::cerr << "[Warning] Failed to load texture: textures/container.jpg\n";
        }
        
        GLuint testTexture_face = Assets::LoadTexture2D("textures/awesomeface.png"); 
        if (testTexture_face == 0)
        {
            std::cerr << "[Warning] Failed to load texture: textures/awesomeface.png\n";
        }
        
        
        GLuint backpackTexture = Assets::LoadTexture2D("models/backpack/diffuse.jpg");
        if (backpackTexture == 0)
        {
            std::cerr << "[Warning] Failed to load texture: models/backpack/diffuse.jpg\n";
        }
        
        GLuint teapotTexture = Assets::LoadTexture2D("models/teapot/default.png");
        if (teapotTexture == 0)
        {
            std::cerr << "[Warning] Failed to load texture: models/teapot/default.png\n";
        }
        
        GLuint ipsheadTexture = Assets::LoadTexture2D("models/lpshead/rendered.jpg");
        if (ipsheadTexture == 0)
        {
            std::cerr << "[Warning] Failed to load texture: models/lpshead/rendered.jpg\n";
        }
        
        GLuint cubeTexture = Assets::LoadTexture2D("models/cube/default.png");
        if (cubeTexture == 0)
        {
            std::cerr << "[Warning] Failed to load texture: models/cube/default.png\n";
        }
        
        GLuint pineTexture = Assets::LoadTexture2D("models/pine/LushPine.png");
        if (pineTexture == 0)
        {
            std::cerr << "[Warning] Failed to load texture: models/pine/LushPine.png\n";
        }
        
        GLuint cobblestoneTexture = Assets::LoadTexture2D("textures/cobblestone_floor_07_diff_4k.jpg");
        if (cobblestoneTexture == 0)
        {
            std::cerr << "[Warning] Failed to load texture: textures/cobblestone_floor_07_diff_4k.jpg\n";
        }
        
        
        
        std::string playerFirstBody = "models/cube/cube.obj";
        std::string playerMonkeyBody = "models/suzanne/suzanne.obj";
        std::string playerOtherBody = "models/lpshead/head.obj";
        
        
        
        // Maps saved paths to shared ECS texture records.
        // These records borrow the GL objects still owned and deleted by main.
        const std::unordered_map<std::string, AcornData::TextureId>
        sceneTextures{
            {"models/cube/default.png",
                Assets::StoreTexture(world,
                    {cubeTexture, "models/cube/default.png"})},

            {"models/pine/LushPine.png",
                Assets::StoreTexture(world,
                    {pineTexture, "models/pine/LushPine.png"})},

            {"models/teapot/default.png",
                Assets::StoreTexture(world,
                    {teapotTexture, "models/teapot/default.png"})},

            {"models/backpack/diffuse.jpg",
                Assets::StoreTexture(world,
                    {backpackTexture, "models/backpack/diffuse.jpg"})},

            {"textures/cobblestone_floor_07_diff_4k.jpg",
                Assets::StoreTexture(world,
                    {cobblestoneTexture, "textures/cobblestone_floor_07_diff_4k.jpg"})}, 
            
            {"models/lpshead/rendered.jpg",
                Assets::StoreTexture(world, 
                    {ipsheadTexture, "models/lpshead/rendered.jpg"})}
        };
        
        
        stbi_set_flip_vertically_on_load(false);
        
        
        
        // A real shared default material stored in Flecs.
        // Model slots can reference it; it is distinct from DrawModel's
        // local emergency fallback value.
        const AcornData::MaterialId fallbackMaterial =
            Assets::StoreMaterial(world, AcornData::Material{glm::vec3(0.75f)});
        
        
        Scene activeScene(
            modelCache,
            world,
            flatModels,
            fallbackMaterial);
        
        
        
        
        
        
        
        
        // ---- Scene Settings ---- 
        
        Scene& scene = activeScene;
        
        // face culling    
        Rendering::RenderSettings renderSettings {};
        Rendering::ApplyRenderSettings(renderSettings); 
        
        
        // enable depth view 
        glEnable(GL_DEPTH_TEST);
        
        
        
        
        
        
        // current scene data file paths
        const std::array<std::filesystem::path, 6> scenePaths{
            "scenes/basic_01.acorn",
            "scenes/basic_02.acorn",
            "scenes/basic_03.acorn",
            "scenes/autumn_forest.acorn",
            "scenes/teapot_space.acorn",
            "scenes/basalt_gallery.acorn"
        };
        
        // Descriptions parsed when loading original or exported scene files.
        // Saving collects current ECS data separately through ScenePersistence.
        std::array<AcornData::SceneDescription, 6> sceneDescriptions{};
        
        
        
        // Lambda for scene switching showcase 
        std::size_t currentSceneIndex = 0;
        bool multiplayerEnabled = true;

        auto switchScene = [&](
            std::size_t index,
            const std::filesystem::path& overridePath =
                std::filesystem::path{}) -> bool
        {
            if (index >= scenePaths.size())
                return false;
            
            const auto& loadPath = 
                overridePath.empty() ? scenePaths[index] : overridePath;

            // Parse first. A malformed/missing file must not clear the
            // currently active runtime scene.
            std::string parseError;

            if (!SceneFile::Read(
                loadPath,
                sceneDescriptions[index],
                parseError))
            {
                std::cerr << "[Scene] " << parseError << '\n';
                return false;
            }
            
            // Parsing succeeded: now replace the runtime scene.
            bool loaded = LoadSceneFromDescription(
                activeScene,
                sceneDescriptions[index],
                sceneTextures);

            if (loaded)
            {
                if (index <= 2)
                {
                    loaded = Demo::CreatePlayers(activeScene, sceneTextures.at("models/cube/default.png"), playerFirstBody);
                }
                else if (index == 3)
                {
                    loaded = Demo::CreatePlayers(activeScene, sceneTextures.at("models/cube/default.png"), playerOtherBody);
                }
                else
                {
                    loaded = Demo::CreatePlayers(activeScene, sceneTextures.at("models/cube/default.png"), playerMonkeyBody);
                }
            }
            
            if (!loaded)
            {
                activeScene.Clear();
                std::cerr << "[Scene] Failed to load scene " << index << '\n';
                return false;
            }

            currentSceneIndex = index;

            // Apply the application's multiplayer setting to the new players,
            // when multiplayer is disabled, deactivate the second player parts.  
            activeScene.SetMultiplayerEnabled(multiplayerEnabled);
            
            
            
            glfwSetWindowTitle(window, activeScene.name.c_str());
            return true;
        };
        
        
        
        // using the lambda to load start scene
        // Paths such as "scenes/basic_01.acorn" are relative to this directory.
        std::cout << "[Startup] Working directory: "
                  << std::filesystem::current_path().string()
                  << '\n';

        
        // select startup scene with the index in switchScene here. For testing the RunModelChecks on different scenes
        if (!switchScene(4))
        {
            std::cerr
                << "[Startup] Initial scene failed to load. "
                << "Use keys 1-6 to retry or select another scene.\n";
        }
        
        // Development verification: run once after asset services are ready.
        if (!Demo::RunModelChecks(activeScene))
        {
            std::cerr << "[Model check] One or more checks failed.\n";
        }
        
        
        
        // Temp program time measurement 
        const auto assetsEnd = std::chrono::steady_clock::now();

        std::cerr
            << "[Startup] Asset setup: "
            << std::chrono::duration<double>(assetsEnd - assetsStart).count()
            << " seconds\n";
        
        
        
        
        // ---- Runtime values ---- 
        
        FrameClock clock;
        clock.Reset(glfwGetTime());
        
        
        FramebufferSize framebuffer{};
        
        
        // change this to toggle between scenes 
        //int selectedTest = static_cast<int>(Demo::TestSceneObjects::Backpacks);     // what models to show
        
        
        
        const GLint lightDirectionLocation = glGetUniformLocation(shaderProgram.ID, "ulightDirection");
        float sunAngleDegrees = 0.0f;
        
        
        bool useBlackBackground = false;
        
        
        
        
        
        // ----- Testing Zone ----- 
        
        //  Testing weird camera layouts 
        bool useCarouselExperiment = false;

        Demo::CarouselSettings carousel;

        carousel.layout =
            Demo::ESplitScreenSettings_Extra_Carousel::CarouselHorizontalSplit;

        carousel.secondsPerLoop = 8.0f;
        
        
        
        
        // Temp program time measurement 
        std::cerr
            << "[Startup] Ready for loop after "
            << std::chrono::duration<double>(
                   std::chrono::steady_clock::now() - startupStart).count()
            << " seconds\n";
        
        
        
        
        // render loop
        while(!glfwWindowShouldClose(window))
        {
            
            
            // --------- Collect Inputs --------- 
            
            input.Update();
            const Demo::FrameInput actions = Demo::ReadFrameInput(input);

            
            // --------- Apply Inputs --------- 
            
            if (actions.quit)
            {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }

            if (actions.toggleWireframe)
            {
                renderSettings.wireframe = !renderSettings.wireframe;
            }

            if (actions.toggleCulling)
            {
                renderSettings.cullFaces = !renderSettings.cullFaces;
            }

            if (actions.toggleBackground)
            {
                useBlackBackground = !useBlackBackground;                
            }
            
            if (actions.toggleMultiplayer)
            {
                multiplayerEnabled = !multiplayerEnabled;
            }
            
            if (actions.toggleCarousel)
            {
                useCarouselExperiment = !useCarouselExperiment;

                // Start each activation from the normal, unshifted arrangement.
                if (useCarouselExperiment)
                    carousel.phase = 0.0f;
            }
            
            
            // get time and deltaTime 
            clock.Tick(glfwGetTime());
            float deltaTime = clock.deltaTime;
            
            
            
            
            // --------- Handle manual scene change request --------- 
            
            // to avoid some behavior right after a scene switch             
            bool switchedThisFrame = false;
            
            if (actions.requestedScene.has_value())
            {
                if (switchScene(*actions.requestedScene))
                {
                    clock.Reset(glfwGetTime());
                    deltaTime = 0.0f;
                    switchedThisFrame = true;
                }
            }
            else if (actions.reloadSavedScene)
            {
                const auto savePath =
                    std::filesystem::path("saved_scenes")
                    / scenePaths[currentSceneIndex].filename();

                if (switchScene(currentSceneIndex, savePath))
                {
                    clock.Reset(glfwGetTime());
                    deltaTime = 0.0f;
                    switchedThisFrame = true;

                    std::cout << "[Load] " << savePath.string() << '\n';
                }
            }
            
            
            // Supply this frame's key axes to ECS players before the pipeline.
            // Scene/player composition chooses a slot with SetInputSlot().
            world.each([&](flecs::entity entity, const ECS::PlayerInputSlot& slot)
            {
                if (slot.value < actions.players.size())
                    (void)ECS::PlayerCharacter(entity).SubmitInput(actions.players[slot.value]);
            });
            
            // --------- Update scene logic --------- 
            
            // update scene logic 
            const SceneUpdateResult updateResult = scene.UpdateScene( 
                deltaTime,
                actions.players,
                multiplayerEnabled, 
                switchedThisFrame);

            
            
            // --------- Check for and handle Goal reached  --------- 
            
            if (updateResult.goalReached)
            {
                // Round-robin load scenes when goal is reached
                const std::size_t next =
                    (currentSceneIndex + 1) % sceneDescriptions.size();

                switchScene(next);

                clock.Reset(glfwGetTime());
                deltaTime = 0.0f;
                switchedThisFrame = true;
            }
            
            
            
            // --------- Temporary: Write current scene to file  --------- 
            
            if (actions.saveScene && scene.playersReady)
            {
                const auto savePath =
                    std::filesystem::path("saved_scenes")
                    / scenePaths[currentSceneIndex].filename();                

                std::string error;

                if (ScenePersistence::SaveLevel(scene, savePath, error))
                {
                    std::cout << "[Save] " << savePath.string() << '\n';
                }
                else
                {
                    std::cerr << "[Save] " << error << '\n';
                }
            }
            
            
            
            
            
            
            // --------- Apply presentation settings --------- 
            
            // Acquire camera access only after any scene replacement.
            // Failed loading deliberately leaves an empty scene.
            if (actions.toggleProjection && !scene.cameras.empty())
            {
                auto& projection =
                    scene.cameras[0].camera.projectionSettings.projectionType;

                projection =
                    projection == Rendering::EProjectionType::PERSPECTIVE
                    ? Rendering::EProjectionType::ORTHOGRAPHIC
                    : Rendering::EProjectionType::PERSPECTIVE;
            }
            

            // background color for  camera 1
            if (!scene.cameras.empty())
            {
                scene.cameras[0].backgroundColor = useBlackBackground
                    ? glm::vec3(0.0f)
                    : scene.settings.defaultBackgroundColor;
                
                    //: glm::vec3(0.2f, 0.3f, 0.3f);
            }
            
            
            glfwGetFramebufferSize(
                window,
                &framebuffer.width,
                &framebuffer.height);
            
            
            // zero check skips drawing if there is no drawable area
            if (framebuffer.width == 0 || framebuffer.height == 0)
            {
                continue;
            }
            
            scene.ConfigureSceneViewports(framebuffer);
            
            
            if (useCarouselExperiment)
            {
                Demo::UpdateCarousel(carousel, deltaTime);
            }
            
            
            Rendering::ApplyRenderSettings(renderSettings);

            
            
            // --------- TEMP testing model node transforms --------- 
            
            // TEMP: animate the named car once, before any camera draws it.
            Demo::AnimateNodeSeparation(
                scene,
                static_cast<float>(glfwGetTime()));
            
            
            
            
            
            // --------- Draw using normal or carousel rendering --------- 
            
            // change so one scene uses this later 
            if (useCarouselExperiment)
            {
                Demo::DrawCarouselScene(
                    scene,
                    shaderProgram,
                    framebuffer,
                    carousel);
            }
            else
            {
                scene.DrawScene(shaderProgram);
            }
            
            
            glfwSwapBuffers(window);
        }
        
        
        // Texture cleanup 
        glDeleteTextures(1, &testTexture_crate);
        glDeleteTextures(1, &testTexture_face);
        glDeleteTextures(1, &backpackTexture);
        glDeleteTextures(1, &teapotTexture);
        glDeleteTextures(1, &ipsheadTexture);
        glDeleteTextures(1, &cubeTexture);
        glDeleteTextures(1, &pineTexture);
        glDeleteTextures(1, &cobblestoneTexture);
        
       
        
        
        glDeleteProgram(shaderProgram.ID);
        
    }  // GPU model/mesh destructors should run here as they go out of scope, before context shutdown.
    
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}


