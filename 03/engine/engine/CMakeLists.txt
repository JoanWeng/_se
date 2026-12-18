include(FetchContent)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG        v1.14.1)
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        1.0.1
    GIT_SHALLOW    TRUE)
FetchContent_Declare(
    entt
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG        v3.15.0
    GIT_SHALLOW    TRUE)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.90.9
    GIT_SHALLOW    TRUE)
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        0.11.21
    GIT_SHALLOW    TRUE)
FetchContent_Declare(
    box2d
    GIT_REPOSITORY https://github.com/erincatto/box2d.git
    GIT_TAG        v2.4.2
    GIT_SHALLOW    TRUE)
FetchContent_Declare(
    lua
    GIT_REPOSITORY https://github.com/lua/lua.git
    GIT_TAG        v5.4.8
    GIT_SHALLOW    TRUE)

set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
set(ENTT_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ENTT_INSTALL OFF CACHE BOOL "" FORCE)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
set(BOX2D_BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(BOX2D_BUILD_TESTBED OFF CACHE BOOL "" FORCE)
set(BOX2D_BUILD_DOCS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(spdlog glfw glm entt nlohmann_json imgui miniaudio box2d lua)

# Lua 官方 repo 沒有 CMakeLists,直接建立靜態函式庫。
add_library(Lua STATIC
    ${lua_SOURCE_DIR}/lapi.c
    ${lua_SOURCE_DIR}/lauxlib.c
    ${lua_SOURCE_DIR}/lbaselib.c
    ${lua_SOURCE_DIR}/lcode.c
    ${lua_SOURCE_DIR}/lcorolib.c
    ${lua_SOURCE_DIR}/lctype.c
    ${lua_SOURCE_DIR}/ldblib.c
    ${lua_SOURCE_DIR}/ldebug.c
    ${lua_SOURCE_DIR}/ldo.c
    ${lua_SOURCE_DIR}/ldump.c
    ${lua_SOURCE_DIR}/lfunc.c
    ${lua_SOURCE_DIR}/lgc.c
    ${lua_SOURCE_DIR}/linit.c
    ${lua_SOURCE_DIR}/liolib.c
    ${lua_SOURCE_DIR}/llex.c
    ${lua_SOURCE_DIR}/lmathlib.c
    ${lua_SOURCE_DIR}/lmem.c
    ${lua_SOURCE_DIR}/loadlib.c
    ${lua_SOURCE_DIR}/lobject.c
    ${lua_SOURCE_DIR}/lopcodes.c
    ${lua_SOURCE_DIR}/loslib.c
    ${lua_SOURCE_DIR}/lparser.c
    ${lua_SOURCE_DIR}/lstate.c
    ${lua_SOURCE_DIR}/lstring.c
    ${lua_SOURCE_DIR}/lstrlib.c
    ${lua_SOURCE_DIR}/ltable.c
    ${lua_SOURCE_DIR}/ltablib.c
    ${lua_SOURCE_DIR}/ltm.c
    ${lua_SOURCE_DIR}/lundump.c
    ${lua_SOURCE_DIR}/lutf8lib.c
    ${lua_SOURCE_DIR}/lvm.c
    ${lua_SOURCE_DIR}/lzio.c)

target_include_directories(Lua PUBLIC ${lua_SOURCE_DIR})

# Lua 為第三方程式碼,不套用警告。
set_source_files_properties(
    ${lua_SOURCE_DIR}/lapi.c ${lua_SOURCE_DIR}/lauxlib.c ${lua_SOURCE_DIR}/lbaselib.c
    ${lua_SOURCE_DIR}/lcode.c ${lua_SOURCE_DIR}/lcorolib.c ${lua_SOURCE_DIR}/lctype.c
    ${lua_SOURCE_DIR}/ldblib.c ${lua_SOURCE_DIR}/ldebug.c ${lua_SOURCE_DIR}/ldo.c
    ${lua_SOURCE_DIR}/ldump.c ${lua_SOURCE_DIR}/lfunc.c ${lua_SOURCE_DIR}/lgc.c
    ${lua_SOURCE_DIR}/linit.c ${lua_SOURCE_DIR}/liolib.c ${lua_SOURCE_DIR}/llex.c
    ${lua_SOURCE_DIR}/lmathlib.c ${lua_SOURCE_DIR}/lmem.c ${lua_SOURCE_DIR}/loadlib.c
    ${lua_SOURCE_DIR}/lobject.c ${lua_SOURCE_DIR}/lopcodes.c ${lua_SOURCE_DIR}/loslib.c
    ${lua_SOURCE_DIR}/lparser.c ${lua_SOURCE_DIR}/lstate.c ${lua_SOURCE_DIR}/lstring.c
    ${lua_SOURCE_DIR}/lstrlib.c ${lua_SOURCE_DIR}/ltable.c ${lua_SOURCE_DIR}/ltablib.c
    ${lua_SOURCE_DIR}/ltm.c ${lua_SOURCE_DIR}/lundump.c ${lua_SOURCE_DIR}/lutf8lib.c
    ${lua_SOURCE_DIR}/lvm.c ${lua_SOURCE_DIR}/lzio.c
    PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang>:-w>")

add_library(ImGui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)

target_include_directories(ImGui
    PUBLIC  ${imgui_SOURCE_DIR}
            ${imgui_SOURCE_DIR}/backends)

target_link_libraries(ImGui PUBLIC glfw)

# ImGui 為第三方程式碼,不套用本專案的 -Werror。
set_source_files_properties(
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang>:-w>")

set(ENGINE_SOURCES
    src/application/Application.cpp
    src/application/EntryPoint.cpp
    src/application/LayerStack.cpp
    src/audio/AudioEngine.cpp
    src/audio/miniaudio_impl.cpp
    src/core/CommandLine.cpp
    src/core/Log.cpp
    src/core/UUID.cpp
    src/editor/AnimationPanel.cpp
    src/editor/AssetBrowserPanel.cpp
    src/editor/AssetPathField.cpp
    src/editor/ConsolePanel.cpp
    src/editor/EditorHistory.cpp
    src/editor/Prefab.cpp
    src/editor/GameExporter.cpp
    src/editor/Gizmo.cpp
    src/editor/SceneHierarchyPanel.cpp
    src/editor/TilemapPanel.cpp
    src/imgui/ImGuiLayer.cpp
    src/platform/FileSystem.cpp
    src/platform/GlfwWindow.cpp
    src/platform/Input.cpp
    src/renderer/CameraController.cpp
    src/renderer/Font.cpp
    src/renderer/RenderCommand.cpp
    src/renderer/Renderer2D.cpp
    src/renderer/TextRenderer.cpp
    src/renderer/opengl/GlLoader.cpp
    src/renderer/opengl/OpenGLBuffer.cpp
    src/renderer/opengl/OpenGLContext.cpp
    src/renderer/opengl/OpenGLFramebuffer.cpp
    src/renderer/opengl/OpenGLShader.cpp
    src/renderer/opengl/OpenGLTexture2D.cpp
    src/renderer/opengl/OpenGLVertexArray.cpp
    src/renderer/stb_image_impl.cpp
    src/renderer/stb_truetype_impl.cpp
    src/resource/ResourceManager.cpp
    src/scene/Scene.cpp
    src/scene/SceneSerializer.cpp
    src/scene/systems/AnimationSystem.cpp
    src/scene/systems/AudioSystem.cpp
    src/scene/systems/CameraSystem.cpp
    src/scene/systems/PhysicsSystem.cpp
    src/scene/systems/ScriptSystem.cpp
    src/scene/systems/SpriteRenderSystem.cpp
    src/scene/systems/TransformSystem.cpp
    src/scene/systems/UISystem.cpp)

# stb_image 為第三方單檔實作,關閉警告避免被 -Werror 擋下。
set_source_files_properties(src/renderer/stb_image_impl.cpp src/renderer/stb_truetype_impl.cpp src/audio/miniaudio_impl.cpp PROPERTIES
    COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang>:-w>")

add_library(Engine STATIC ${ENGINE_SOURCES})

target_include_directories(Engine
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/third_party
            ${miniaudio_SOURCE_DIR})

# GL 標頭統一由 renderer 的 GlLoader 管理,不讓 GLFW 自行引入。
target_compile_definitions(Engine PRIVATE GLFW_INCLUDE_NONE)

target_link_libraries(Engine PUBLIC spdlog::spdlog glfw glm::glm EnTT::EnTT ImGui box2d Lua ${CMAKE_DL_LIBS})
target_link_libraries(Engine PRIVATE nlohmann_json::nlohmann_json)

engine_target_warnings(Engine)

if(ENGINE_WITH_ASAN)
    target_compile_options(Engine PUBLIC $<$<CONFIG:Debug>:-fsanitize=address -fno-omit-frame-pointer>)
    target_link_options(Engine PUBLIC $<$<CONFIG:Debug>:-fsanitize=address>)
endif()
