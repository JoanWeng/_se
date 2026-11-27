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

set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(spdlog glfw glm)

set(ENGINE_SOURCES
    src/application/Application.cpp
    src/application/EntryPoint.cpp
    src/application/LayerStack.cpp
    src/core/Log.cpp
    src/platform/FileSystem.cpp
    src/platform/GlfwWindow.cpp
    src/platform/Input.cpp
    src/renderer/CameraController.cpp
    src/renderer/RenderCommand.cpp
    src/renderer/Renderer2D.cpp
    src/renderer/opengl/GlLoader.cpp
    src/renderer/opengl/OpenGLBuffer.cpp
    src/renderer/opengl/OpenGLContext.cpp
    src/renderer/opengl/OpenGLShader.cpp
    src/renderer/opengl/OpenGLTexture2D.cpp
    src/renderer/opengl/OpenGLVertexArray.cpp
    src/renderer/stb_image_impl.cpp)

# stb_image 為第三方單檔實作,關閉警告避免被 -Werror 擋下。
set_source_files_properties(src/renderer/stb_image_impl.cpp PROPERTIES
    COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU,Clang>:-w>")

add_library(Engine STATIC ${ENGINE_SOURCES})

target_include_directories(Engine
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/third_party)

# GL 標頭統一由 renderer 的 GlLoader 管理,不讓 GLFW 自行引入。
target_compile_definitions(Engine PRIVATE GLFW_INCLUDE_NONE)

target_link_libraries(Engine PUBLIC spdlog::spdlog glfw glm::glm)

engine_target_warnings(Engine)

if(ENGINE_WITH_ASAN)
    target_compile_options(Engine PUBLIC $<$<CONFIG:Debug>:-fsanitize=address -fno-omit-frame-pointer>)
    target_link_options(Engine PUBLIC $<$<CONFIG:Debug>:-fsanitize=address>)
endif()
