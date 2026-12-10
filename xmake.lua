set_project("Acorn")
set_version("0.7.1")


add_rules("mode.debug", "mode.release")
add_rules("plugin.vsxmake.autoupdate")



-- OpenGL Version
local GL_MAJOR_VERSION = 4
local GL_MINOR_VERSION = 6

-- OpenGL Extensions
local glad_extensions = {
}

-- OpenGL Loader
local gl_api = "gl=" .. GL_MAJOR_VERSION .. "." .. GL_MINOR_VERSION



-- External dependencies
-- add_requires("libsdl3")   -- More advanced than glfw? look at later
add_requires("glfw")
add_requires("glm 1.0.3")
add_requires("assimp")
add_requires("glad v0.1.36", {configs = {
    spec = "gl",
    api = gl_api,
    profile = "core",
    extensions = table.concat(glad_extensions, ","),
    generator = "c",
    loader = true,
}})
add_requires("flecs")
add_requires("imgui", {
    configs = {
        glfw = true,
        opengl3 = true
    }
})
add_requires("imguizmo")


target("Acorn")
    -- C++ language version
    set_languages("c++20")
    -- Build an executable
    set_kind("binary")
    -- C++ source files to compile
    add_files("src/**.cpp")                 -- ** is for recursive matching and should include everything in sub-folders 
    
    -- Retained obsolete teaching/migration code is not part of the application.
    remove_files("src/scene/Scene.cpp", "src/scene/SceneFile.cpp", "src/scene/ScenePersistence.cpp")
    remove_files("src/testing/Demo.cpp", "src/testing/ModelChecks.cpp", "src/testing/CarouselDemo.cpp")
    remove_files("src/graphics/Material.cpp", "src/graphics/ModelAsset.cpp", "src/graphics/ModelCache.cpp")
    remove_files("src/graphics/ObjLoader.cpp", "src/assets/ObjLoader.cpp")
    
    -- Headers to show in Ride
    add_headerfiles("src/**.h", {install = false})
    add_headerfiles("third_party/**.h", {install = false})
    -- Additional header search directory
    add_includedirs("src")
    add_includedirs("third_party")      -- nlohmann/json.hpp
    add_includedirs("third_party/stb")  -- stb_image.h
    -- External libraries used by Acorn
    add_packages("glfw")
    add_packages("glm")
    add_packages("glad") 
    add_packages("assimp") 
    add_packages("flecs")
    add_packages("imgui", "imguizmo")
    
    -- Other files to display in Rider
    add_extrafiles("shaders/**.vert", "shaders/**.frag")
    add_extrafiles("assets_source/textures/**.jpg", "assets_source/textures/**.png")
    
 
after_build(function (target)
    local shaderdir = path.join(target:targetdir(), "shaders")
    os.mkdir(shaderdir)
    os.cp(path.join(os.projectdir(), "shaders", "*"), shaderdir)
    
    local texturedir = path.join(target:targetdir(), "assets_source", "textures")
    os.mkdir(texturedir)
    os.cp(path.join(os.projectdir(), "assets_source", "textures", "*"), texturedir)
    
    local modeldir = path.join(target:targetdir(), "assets_source", "models")
    os.mkdir(modeldir)
    os.cp(path.join(os.projectdir(), "assets_source", "models", "*"), modeldir)
    
    local scenedir = path.join(target:targetdir(), "assets", "scenes")
    os.mkdir(scenedir)
    os.cp(path.join(os.projectdir(), "assets", "scenes", "*.acscene"), scenedir)
    
    local contentdir = path.join(target:targetdir(), "assets", "content")
    os.mkdir(contentdir)
    os.cp(path.join(os.projectdir(), "assets", "content", "*"), contentdir)
end)

--
-- If you want to known more usage about xmake, please see https://xmake.io
--
-- ## FAQ
--
-- You can enter the project directory firstly before building project.
--
--   $ cd projectdir
--
-- 1. How to build project?
--
--   $ xmake
--
-- 2. How to configure project?
--
--   $ xmake f -p [macosx|linux|iphoneos ..] -a [x86_64|i386|arm64 ..] -m [debug|release]
--
-- 3. Where is the build output directory?
--
--   The default output directory is `./build` and you can configure the output directory.
--
--   $ xmake f -o outputdir
--   $ xmake
--
-- 4. How to run and debug target after building project?
--
--   $ xmake run [targetname]
--   $ xmake run -d [targetname]
--
-- 5. How to install target to the system directory or other output directory?
--
--   $ xmake install
--   $ xmake install -o installdir
--
-- 6. Add some frequently-used compilation flags in xmake.lua
--
-- @code
--    -- add debug and release modes
--    add_rules("mode.debug", "mode.release")
--
--    -- add macro definition
--    add_defines("NDEBUG", "_GNU_SOURCE=1")
--
--    -- set warning all as error
--    set_warnings("all", "error")
--
--    -- set language: c99, c++11
--    set_languages("c99", "c++11")
--
--    -- set optimization: none, faster, fastest, smallest
--    set_optimize("fastest")
--
--    -- add include search directories
--    add_includedirs("/usr/include", "/usr/local/include")
--
--    -- add link libraries and search directories
--    add_links("tbox")
--    add_linkdirs("/usr/local/lib", "/usr/lib")
--
--    -- add system link libraries
--    add_syslinks("z", "pthread")
--
--    -- add compilation and link flags
--    add_cxflags("-stdnolib", "-fno-strict-aliasing")
--    add_ldflags("-L/usr/local/lib", "-lpthread", {force = true})
--
-- @endcode
--

