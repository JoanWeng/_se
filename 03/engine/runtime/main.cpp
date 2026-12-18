// 獨立 Runtime:不開編輯器/ImGui,直接載入指定 Scene 並執行遊戲。
#include <engine/Application.h>
#include <engine/CommandLine.h>
#include <engine/FileSystem.h>
#include <engine/Input.h>
#include <engine/Log.h>
#include <engine/Window.h>
#include <engine/audio/AudioEngine.h>
#include <engine/events/EventDispatcher.h>
#include <engine/events/KeyEvent.h>
#include <engine/events/WindowEvent.h>
#include <engine/renderer/OrthographicCamera.h>
#include <engine/renderer/Renderer2D.h>
#include <engine/renderer/RenderCommand.h>
#include <engine/resource/ResourceManager.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/AudioSystem.h>
#include <engine/scene/systems/CameraSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>
#include <engine/scene/systems/ScriptSystem.h>
#include <engine/scene/systems/SpriteRenderSystem.h>
#include <engine/scene/systems/TransformSystem.h>
#include <engine/scene/systems/UISystem.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

std::string ResolveScenePath(const std::string& requested) {
    namespace fs = std::filesystem;
    std::error_code error;
    if (fs::is_regular_file(requested, error)) {
        return requested;
    }
    const std::string exeDir = engine::FileSystem::GetExecutableDirectory();
    if (!exeDir.empty()) {
        const fs::path besideExe = fs::path(exeDir) / requested;
        error.clear();
        if (fs::is_regular_file(besideExe, error)) {
            return besideExe.string();
        }
    }
    const std::string resolved = engine::FileSystem::ResolveAssetPath(requested);
    error.clear();
    if (fs::is_regular_file(resolved, error)) {
        return resolved;
    }
    return requested;
}

class RuntimeLayer : public engine::Layer {
public:
    explicit RuntimeLayer(std::string scenePath)
        : Layer("Runtime"), m_ScenePath(std::move(scenePath)) {}

    void OnAttach() override {
        if (const char* frames = std::getenv("ENGINE_TEST_FRAMES")) {
            const int value = std::atoi(frames);
            if (value > 0) {
                m_MaxFrames = static_cast<engine::u32>(value);
            }
        }
        const int cliFrames = engine::CommandLine::GetIntOption("--frames", 0);
        if (cliFrames > 0) {
            m_MaxFrames = static_cast<engine::u32>(cliFrames);
        }

        engine::ResourceManager::Init();
        engine::Renderer2D::Init();
        engine::AudioEngine::Init();
        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Init();

        m_Scene = engine::MakeScope<engine::Scene>();
        const std::string resolved = ResolveScenePath(m_ScenePath);
        engine::SceneSerializer serializer(*m_Scene);
        if (!serializer.Deserialize(resolved)) {
            ENGINE_APP_ERROR("Runtime failed to load scene '{}'", m_ScenePath);
            engine::Application::Get().Close();
            return;
        }
        engine::PhysicsSystem::Shutdown();
        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Shutdown();
        engine::ScriptSystem::Init();
        engine::AudioSystem::PlayScene(*m_Scene);

        const engine::Window& window = engine::Application::Get().GetWindow();
        UpdateCameraAspect(static_cast<float>(window.Width()),
                           static_cast<float>(window.Height()));

        ENGINE_APP_INFO("Runtime started: scene '{}' ({} entities, {} audio source(s))",
                        resolved, m_Scene->GetEntityCount(),
                        engine::AudioSystem::GetActiveSourceCount(*m_Scene));
    }

    void OnDetach() override {
        if (m_Scene) {
            engine::AudioSystem::StopScene(*m_Scene);
        }
        m_Scene.reset();
        engine::ScriptSystem::Shutdown();
        engine::PhysicsSystem::Shutdown();
        engine::AudioEngine::Shutdown();
        engine::Renderer2D::Shutdown();
        engine::ResourceManager::Shutdown();
        ENGINE_APP_INFO("Runtime stopped");
    }

    void OnFixedUpdate(float fixedDt) override {
        if (m_Scene && !m_Paused) {
            engine::PhysicsSystem::Update(*m_Scene, fixedDt);
        }
    }

    void OnUpdate(float dt) override {
        if (!m_Scene) {
            return;
        }
        if (!m_Paused) {
            engine::ScriptSystem::Update(*m_Scene, dt);
            engine::AnimationSystem::Update(*m_Scene, dt);
        }

        const engine::Window& window = engine::Application::Get().GetWindow();
        const float width = static_cast<float>(std::max<engine::u32>(1, window.Width()));
        const float height = static_cast<float>(std::max<engine::u32>(1, window.Height()));
        const glm::vec2 mouse = engine::Input::MousePosition();
        const bool down = engine::Input::IsMouseButtonDown(engine::MouseButton::Left);
        engine::UIInputState input;
        input.Pointer = {mouse.x / width, mouse.y / height};
        input.PointerDown = down;
        input.PointerPressed = down && !m_PreviousMouseDown;
        input.PointerReleased = !down && m_PreviousMouseDown;
        m_PreviousMouseDown = down;
        engine::UISystem::Update(*m_Scene, input);

        engine::TransformSystem::Update(*m_Scene);

        if (m_MaxFrames > 0 && ++m_Frames >= m_MaxFrames) {
            ENGINE_APP_INFO("Runtime frame limit reached ({}), closing", m_MaxFrames);
            engine::Application::Get().Close();
        }
    }

    void OnRender(float alpha) override {
        (void)alpha;
        engine::RenderCommand::SetClearColor({0.06f, 0.07f, 0.09f, 1.0f});
        engine::RenderCommand::Clear();
        if (!m_Scene) {
            return;
        }
        engine::OrthographicCamera* camera =
            engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (camera) {
            engine::SpriteRenderSystem::Render(*m_Scene, *camera);
            engine::UISystem::RenderWorldText(*m_Scene, *camera);
        }
        engine::UISystem::RenderCanvases(*m_Scene);
    }

    void OnEvent(engine::Event& event) override {
        engine::EventDispatcher dispatcher(event);
        dispatcher.Dispatch<engine::WindowResizeEvent>([this](engine::WindowResizeEvent& e) {
            UpdateCameraAspect(static_cast<float>(e.GetWidth()),
                               static_cast<float>(e.GetHeight()));
            return false;
        });
        dispatcher.Dispatch<engine::KeyPressedEvent>([this](engine::KeyPressedEvent& e) {
            if (e.GetKeyCode() == engine::KeyCode::Escape) {
                engine::Application::Get().Close();
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::F11) {
                engine::Window& window = engine::Application::Get().GetWindow();
                window.SetFullscreen(!window.IsFullscreen());
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::Space ||
                e.GetKeyCode() == engine::KeyCode::P) {
                m_Paused = !m_Paused;
                ENGINE_APP_INFO("Runtime {}", m_Paused ? "paused" : "resumed");
                return true;
            }
            return false;
        });
    }

private:
    void UpdateCameraAspect(float width, float height) {
        if (!m_Scene || width <= 0.0f || height <= 0.0f) {
            return;
        }
        engine::OrthographicCamera* camera =
            engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (!camera) {
            return;
        }
        const float aspect = width / height;
        camera->SetProjection(-aspect, aspect, -1.0f, 1.0f);
        camera->SetZoom(camera->GetZoom());
        ENGINE_APP_INFO("Runtime viewport aspect updated: {:.3f}", aspect);
    }

    std::string m_ScenePath;
    engine::Scope<engine::Scene> m_Scene;
    engine::u32 m_Frames = 0;
    engine::u32 m_MaxFrames = 0;
    bool m_Paused = false;
    bool m_PreviousMouseDown = false;
};

} // namespace

engine::Scope<engine::Application> engine::CreateApplication() {
    const int width = CommandLine::GetIntOption("--width", 1280);
    const int height = CommandLine::GetIntOption("--height", 720);
    const std::string title = CommandLine::GetOption("--title", "Engine Runtime");
    auto app = MakeScope<Application>(WindowDesc{.Title = title,
                                                 .Width = static_cast<u32>(width),
                                                 .Height = static_cast<u32>(height)});
    app->PushLayer(MakeScope<RuntimeLayer>(CommandLine::GetOption("--scene", "scene.json")));
    return app;
}

int main(int argc, char** argv) {
    engine::Log::Init();
    engine::CommandLine::Init(argc, argv);
    ENGINE_CORE_INFO("Engine Runtime start");

    {
        auto app = engine::CreateApplication();
        app->Run();
    }

    ENGINE_CORE_INFO("Engine Runtime shutdown");
    return 0;
}
