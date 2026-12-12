#include <engine/Application.h>
#include <engine/Log.h>
#include <engine/audio/AudioEngine.h>
#include <engine/editor/SceneHierarchyPanel.h>
#include <engine/events/EventDispatcher.h>
#include <engine/events/KeyEvent.h>
#include <engine/events/MouseEvent.h>
#include <engine/events/WindowEvent.h>
#include <engine/renderer/CameraController.h>
#include <engine/renderer/Font.h>
#include <engine/renderer/Mesh.h>
#include <engine/renderer/ModelLoader.h>
#include <engine/renderer/PerspectiveCamera.h>
#include <engine/renderer/Framebuffer.h>
#include <engine/renderer/RenderCommand.h>
#include <engine/renderer/Renderer2D.h>
#include <engine/renderer/Renderer3D.h>
#include <engine/renderer/TextRenderer.h>
#include <engine/resource/Handle.h>
#include <engine/resource/ResourceManager.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/CameraSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>
#include <engine/scene/systems/ScriptSystem.h>
#include <engine/scene/systems/SpriteRenderSystem.h>
#include <engine/scene/systems/TransformSystem.h>

#include <imgui.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace {

constexpr int kGridSize = 100;
constexpr float kSpacing = 0.019f;
constexpr float kSpriteSize = 0.016f;
constexpr int kMoverCount = 12;
constexpr const char* kScenePath = "scene.json";

struct Mover {
    engine::Entity Entity;
    glm::vec2 Direction{1.0f, 0.0f};
    float BaseRadius = 0.5f;
    float Phase = 0.0f;
    float RotationSpeed = 0.0f;
};

class SandboxLayer : public engine::Layer {
public:
    SandboxLayer() : Layer("Sandbox") {}

    void OnAttach() override {
        ENGINE_APP_INFO("SandboxLayer attached");

        if (const char* frames = std::getenv("ENGINE_TEST_FRAMES")) {
            const int value = std::atoi(frames);
            if (value > 0) {
                m_MaxFrames = static_cast<engine::u32>(value);
                ENGINE_APP_INFO("Auto close after {} frames", m_MaxFrames);
            }
        }

        engine::ResourceManager::Init();
        engine::Renderer2D::Init();
        engine::Renderer3D::Init();
        m_Font = engine::Font::Load("fonts/DejaVuSans.ttf", 48.0f);
        m_Cube = engine::Mesh::CreateCube();
        const engine::ModelData sphere = engine::ModelLoader::LoadObj("models/sphere.obj");
        m_Sphere = engine::Mesh::Create(sphere.Vertices, sphere.Indices);
        m_Camera3D.SetProjection(45.0f, 1280.0f / 720.0f, 0.1f, 100.0f);
        m_Camera3D.SetPosition({0.0f, 1.1f, 3.4f});
        const bool audioAvailable = engine::AudioEngine::Init();
        (void)audioAvailable;
        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Init();
        CreateFramebuffer();
        CreateTextures();
        CreateScene();

        const auto& textureStats = engine::ResourceManager::GetTextures().GetStats();
        const auto& shaderStats = engine::ResourceManager::GetShaders().GetStats();

        ENGINE_APP_INFO("Entities: {} (WASD move, Q/E rotate, scroll zoom, F5 save, F9 load, P sound)",
                        m_Scene->GetEntityCount());
        ENGINE_APP_INFO("Resources: textures {} load(s) / {} hit(s), shaders {} load(s) / {} hit(s)",
                        textureStats.Loads, textureStats.Hits, shaderStats.Loads,
                        shaderStats.Hits);
    }

    void OnDetach() override {
        ENGINE_APP_INFO("Texture valid before release: {}", m_Texture.IsValid());
        engine::ResourceManager::ReleaseTexture(m_Texture);
        ENGINE_APP_INFO("Texture valid after release: {}", m_Texture.IsValid());

        m_Movers.clear();
        m_Cube.reset();
        m_Sphere.reset();
        m_Font.reset();
        m_CameraController.reset();
        m_Scene.reset();
        m_Framebuffer.reset();
        engine::ScriptSystem::Shutdown();
        engine::PhysicsSystem::Shutdown();
        engine::AudioEngine::Shutdown();
        engine::Renderer3D::Shutdown();
        engine::Renderer2D::Shutdown();
        engine::ResourceManager::Shutdown();
        ENGINE_APP_INFO("SandboxLayer detached");
    }

    void OnFixedUpdate(float fixedDt) override {
        if (m_Scene) {
            engine::PhysicsSystem::Update(*m_Scene, fixedDt);
        }
    }

    void OnUpdate(float dt) override {
        if (m_CameraController) {
            m_CameraController->OnUpdate(dt);
        }
        m_Elapsed += dt;

        for (Mover& mover : m_Movers) {
            const float radius =
                mover.BaseRadius + 0.06f * std::sin(m_Elapsed * 2.0f + mover.Phase);

            auto& transform = mover.Entity.GetComponent<engine::Transform>();
            transform.Position = {mover.Direction.x * radius, mover.Direction.y * radius, 1.0f};
            transform.Rotation += mover.RotationSpeed * dt;
        }

        engine::ScriptSystem::Update(*m_Scene, dt);
        engine::TransformSystem::Update(*m_Scene);

        m_LogAccumulator += dt;
        if (m_LogAccumulator >= 1.0f) {
            const auto& stats = m_SceneStats;
            ENGINE_APP_INFO("quads: {} | draw calls: {} | vertices: {} | fps: {:.1f}",
                            stats.QuadCount, stats.DrawCalls, stats.GetTotalVertexCount(),
                            dt > 0.0f ? 1.0f / dt : 0.0f);
            m_LogAccumulator = 0.0f;
        }

        if (m_MaxFrames > 0 && ++m_Frames >= m_MaxFrames) {
            ENGINE_APP_INFO("Frame limit reached, closing");
            engine::Application::Get().Close();
        }
    }

    void OnRender(float alpha) override {
        (void)alpha;

        // 先把場景畫進離屏 framebuffer,ImGui 再把顏色貼圖顯示在 viewport。
        m_Framebuffer->Bind();
        engine::RenderCommand::SetClearColor({0.06f, 0.07f, 0.09f, 1.0f});
        engine::RenderCommand::Clear();

        engine::OrthographicCamera* camera = engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (camera) {
            engine::SpriteRenderSystem::Render(*m_Scene, *camera);
            m_SceneStats = engine::Renderer2D::GetStats();

            engine::Renderer2D::BeginScene(*camera);
            engine::TextRenderer::DrawString(m_Font, "Hello, Engine!",
                                             {-0.95f, -0.86f}, 0.0025f,
                                             {0.95f, 0.95f, 1.0f, 1.0f});
            engine::Renderer2D::EndScene();

            if (m_Cube) {
                const float orbit = m_Elapsed * 0.35f;
                m_Camera3D.SetPosition(
                    {std::sin(orbit) * 3.4f, 1.15f, std::cos(orbit) * 3.4f});
                m_Camera3D.LookAt({0.0f, 0.0f, 0.0f});

                engine::Renderer3D::BeginScene(m_Camera3D);

                const glm::mat4 cubeTransform =
                    glm::rotate(glm::mat4(1.0f), m_Elapsed * 0.6f,
                                glm::vec3(0.0f, 1.0f, 0.0f)) *
                    glm::rotate(glm::mat4(1.0f), m_Elapsed * 0.4f,
                                glm::vec3(1.0f, 0.0f, 0.0f));
                engine::Renderer3D::DrawMesh(m_Cube, cubeTransform,
                                             {0.92f, 0.55f, 0.32f, 1.0f});

                const glm::mat4 smallTransform =
                    glm::translate(glm::mat4(1.0f), glm::vec3(1.15f, 0.45f, 0.1f)) *
                    glm::rotate(glm::mat4(1.0f), m_Elapsed * -0.8f,
                                glm::vec3(0.0f, 1.0f, 0.0f)) *
                    glm::scale(glm::mat4(1.0f), glm::vec3(0.42f));
                engine::Renderer3D::DrawMesh(m_Cube, smallTransform,
                                             {0.35f, 0.62f, 1.0f, 1.0f});

                if (m_Sphere) {
                    const glm::mat4 sphereTransform =
                        glm::translate(glm::mat4(1.0f),
                                       glm::vec3(-1.25f, 0.5f, 0.25f)) *
                        glm::rotate(glm::mat4(1.0f), m_Elapsed * -0.5f,
                                    glm::vec3(0.0f, 1.0f, 0.0f)) *
                        glm::scale(glm::mat4(1.0f), glm::vec3(1.15f));
                    engine::Renderer3D::DrawMesh(
                        m_Sphere, sphereTransform, {1.0f, 1.0f, 1.0f, 1.0f},
                        m_Texture.GetRef());
                }

                engine::Renderer3D::EndScene();
            }
        }

        m_Framebuffer->Unbind();
        engine::RenderCommand::SetViewport(0, 0, engine::Application::Get().GetWindow().Width(),
                                           engine::Application::Get().GetWindow().Height());
        engine::RenderCommand::SetClearColor({0.1f, 0.1f, 0.12f, 1.0f});
        engine::RenderCommand::Clear();
    }

    void OnImGuiRender() override {
        DrawViewport();
        DrawDebugPanel();
        m_HierarchyPanel.OnImGuiRender();
    }

    void OnEvent(engine::Event& event) override {
        if (m_CameraController) {
            m_CameraController->OnEvent(event);
        }

        engine::EventDispatcher dispatcher(event);

        dispatcher.Dispatch<engine::WindowCloseEvent>([](engine::WindowCloseEvent& e) {
            ENGINE_APP_INFO("{}", e.ToString());
            return false;
        });

        dispatcher.Dispatch<engine::WindowResizeEvent>([this](engine::WindowResizeEvent& e) {
            ENGINE_APP_INFO("{}", e.ToString());
            if (m_Framebuffer) {
                m_Framebuffer->Resize(e.GetWidth(), e.GetHeight());
            }
            return false;
        });

        dispatcher.Dispatch<engine::KeyPressedEvent>([this](engine::KeyPressedEvent& e) {
            ENGINE_APP_INFO("{}", e.ToString());
            if (e.GetKeyCode() == engine::KeyCode::Escape) {
                ENGINE_APP_INFO("Escape pressed, closing");
                engine::Application::Get().Close();
                return true; // handled: 下層 Layer 不會收到
            }
            if (e.GetKeyCode() == engine::KeyCode::F5) {
                SaveScene();
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::F9) {
                LoadScene();
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::P) {
                PlayClickSound();
                return true;
            }
            return false;
        });

        dispatcher.Dispatch<engine::KeyReleasedEvent>([](engine::KeyReleasedEvent& e) {
            ENGINE_APP_TRACE("{}", e.ToString());
            return false;
        });

        dispatcher.Dispatch<engine::MouseButtonPressedEvent>(
            [](engine::MouseButtonPressedEvent& e) {
                ENGINE_APP_INFO("{}", e.ToString());
                return false;
            });

        dispatcher.Dispatch<engine::MouseButtonReleasedEvent>(
            [](engine::MouseButtonReleasedEvent& e) {
                ENGINE_APP_TRACE("{}", e.ToString());
                return false;
            });

        dispatcher.Dispatch<engine::MouseScrolledEvent>([](engine::MouseScrolledEvent& e) {
            ENGINE_APP_TRACE("{}", e.ToString());
            return false;
        });

        dispatcher.Dispatch<engine::MouseMovedEvent>([](engine::MouseMovedEvent& e) {
            ENGINE_APP_TRACE("{}", e.ToString());
            return false;
        });
    }

private:
    void CreateFramebuffer() {
        const engine::Window& window = engine::Application::Get().GetWindow();
        m_Framebuffer = engine::Framebuffer::Create({window.Width(), window.Height()});
        ENGINE_APP_INFO("Framebuffer created ({}x{})", window.Width(), window.Height());
    }

    void DrawViewport() {
        if (!m_Framebuffer) {
            return;
        }

        const auto& spec = m_Framebuffer->GetSpecification();
        const float aspect = static_cast<float>(spec.Width) / static_cast<float>(spec.Height);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(900.0f, 500.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Scene Viewport", nullptr, ImGuiWindowFlags_NoScrollbar);

        const ImVec2 available = ImGui::GetContentRegionAvail();
        ImVec2 imageSize(available.x, available.x / aspect);
        if (imageSize.y > available.y) {
            imageSize.y = available.y;
            imageSize.x = available.y * aspect;
        }

        const auto textureID =
            (ImTextureID)(intptr_t)m_Framebuffer->GetColorAttachmentID();
        // 貼圖原點在左下,ImGui 在左上,因此垂直翻轉 UV。
        ImGui::Image(textureID, imageSize, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

        ImGui::End();
        ImGui::PopStyleVar();
    }

    void DrawDebugPanel() {
        ImGui::SetNextWindowPos(ImVec2(910.0f, 10.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(360.0f, 360.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Debug");

        const auto& stats = m_SceneStats;
        const auto& textureStats = engine::ResourceManager::GetTextures().GetStats();
        const auto& shaderStats = engine::ResourceManager::GetShaders().GetStats();

        ImGui::Text("Entities: %u", m_Scene->GetEntityCount());
        ImGui::Text("Quads: %u", stats.QuadCount);
        ImGui::Text("Draw calls: %u", stats.DrawCalls);
        ImGui::Text("Vertices: %u", stats.GetTotalVertexCount());
        ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);

        ImGui::Separator();
        if (ImGui::Button("Save Scene (F5)")) {
            SaveScene();
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Scene (F9)")) {
            LoadScene();
        }

        bool vsync = engine::Application::Get().GetWindow().IsVSync();
        if (ImGui::Checkbox("VSync", &vsync)) {
            engine::Application::Get().GetWindow().SetVSync(vsync);
        }

        ImGui::Separator();
        ImGui::Text("Textures: %u load(s) / %u hit(s)", textureStats.Loads,
                    textureStats.Hits);
        ImGui::Text("Shaders: %u load(s) / %u hit(s)", shaderStats.Loads,
                    shaderStats.Hits);

        ImGui::Separator();
        ImGui::Text("Audio: %s | active: %u",
                    engine::AudioEngine::IsInitialized() ? "ready" : "silent",
                    engine::AudioEngine::GetActiveSoundCount());
        float volume = engine::AudioEngine::GetMasterVolume();
        if (ImGui::SliderFloat("Master volume", &volume, 0.0f, 1.0f)) {
            engine::AudioEngine::SetMasterVolume(volume);
        }
        if (ImGui::Button("Play Click (P)")) {
            PlayClickSound();
        }
        ImGui::Text("Physics2D: %s",
                    engine::PhysicsSystem::IsInitialized() ? "ready" : "off");
        ImGui::Text("Lua: %s | active scripts: %u",
                    engine::ScriptSystem::IsInitialized() ? "ready" : "off",
                    engine::ScriptSystem::GetActiveScriptCount());
        ImGui::Text("Font: %s", m_Font ? "loaded" : "missing");
        const auto& stats3D = engine::Renderer3D::GetStats();
        ImGui::Text("3D: %u mesh(es) | %u draw call(s)", stats3D.MeshCount,
                    stats3D.DrawCalls);

        if (m_Framebuffer) {
            const auto& spec = m_Framebuffer->GetSpecification();
            ImGui::Text("Framebuffer: %ux%u", spec.Width, spec.Height);
        }

        const engine::OrthographicCamera* camera =
            engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (camera) {
            const glm::vec3& position = camera->GetPosition();
            ImGui::Text("Camera: %.2f, %.2f, %.2f", position.x, position.y, position.z);
        }

        ImGui::End();
    }

    void PlayClickSound() {
        const engine::SoundHandle handle =
            engine::AudioEngine::PlaySound("sounds/click.wav", 0.65f);
        ENGINE_APP_INFO("Play click sound: valid={} active={}", handle.IsValid(),
                        engine::AudioEngine::GetActiveSoundCount());
    }

    void SaveScene() {
        engine::SceneSerializer serializer(*m_Scene);
        if (serializer.Serialize(kScenePath)) {
            ENGINE_APP_INFO("Scene saved to {} ({} entities)", kScenePath,
                            m_Scene->GetEntityCount());
        }
    }

    void LoadScene() {
        m_CameraController.reset();
        m_Movers.clear();

        engine::SceneSerializer serializer(*m_Scene);
        if (!serializer.Deserialize(kScenePath)) {
            ENGINE_APP_WARN("Failed to load {}", kScenePath);
            RebindSceneState();
            return;
        }

        // 舊 registry 已清空,重建 Box2D world 避免留下舊 body。
        engine::PhysicsSystem::Shutdown();
        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Shutdown();
        engine::ScriptSystem::Init();

        m_HierarchyPanel.SetScene(m_Scene.get());
        RebindSceneState();
        ENGINE_APP_INFO("Scene loaded from {} ({} entities)", kScenePath,
                        m_Scene->GetEntityCount());
    }

    // 重建相機 controller 與動態 Sprite 的執行期狀態(載入場景後呼叫)。
    void RebindSceneState() {
        m_CameraController.reset();
        m_Movers.clear();

        engine::OrthographicCamera* camera = engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (!camera) {
            ENGINE_APP_WARN("Scene has no primary camera");
            return;
        }

        m_CameraController = engine::MakeScope<engine::CameraController>(
            *camera, 1280.0f / 720.0f, true);

        int index = 0;
        for (auto [handle, tag, transform] :
             m_Scene->GetRegistry().view<engine::Tag, engine::Transform>().each()) {
            if (tag.Name != "Mover") {
                continue;
            }

            Mover mover;
            mover.Entity = engine::Entity{handle, m_Scene.get()};

            const glm::vec2 offset{transform.Position.x, transform.Position.y};
            const float length = glm::length(offset);
            mover.Direction = length > 0.0001f ? offset / length : glm::vec2(1.0f, 0.0f);
            mover.BaseRadius = length > 0.0001f ? length : 0.5f;
            mover.Phase = static_cast<float>(index) * 0.5f;
            mover.RotationSpeed = (index % 2 == 0 ? 1.0f : -1.0f) * 2.0f;

            m_Movers.push_back(mover);
            ++index;
        }
    }

    void CreatePhysicsDemo() {
        engine::Entity ground = m_Scene->CreateEntity("PhysicsGround");
        auto& groundTransform = ground.AddComponent<engine::Transform>();
        groundTransform.Position = {0.0f, -1.03f, 0.0f};
        auto& groundBody = ground.AddComponent<engine::Rigidbody2D>();
        groundBody.Type = engine::RigidbodyType::Static;
        groundBody.FixedRotation = true;
        auto& groundCollider = ground.AddComponent<engine::BoxCollider2D>();
        groundCollider.Size = {4.0f, 0.1f};
        groundCollider.Friction = 0.6f;

        static const glm::vec4 kBoxColors[] = {
            {1.0f, 0.45f, 0.40f, 1.0f},
            {0.40f, 0.90f, 0.55f, 1.0f},
            {0.40f, 0.60f, 1.0f, 1.0f},
            {1.0f, 0.85f, 0.35f, 1.0f},
        };
        constexpr engine::u32 kBoxColorCount =
            sizeof(kBoxColors) / sizeof(kBoxColors[0]);

        for (int i = 0; i < 18; ++i) {
            engine::Entity box = m_Scene->CreateEntity("PhysicsBox");

            const float x = -0.85f + 0.10f * static_cast<float>(i % 18);
            const float y = 1.10f + 0.10f * static_cast<float>(i / 18);

            auto& transform = box.AddComponent<engine::Transform>();
            transform.Position = {x, y, 1.0f};
            transform.Scale = {0.08f, 0.08f};

            auto& sprite = box.AddComponent<engine::SpriteRenderer>();
            sprite.Color = kBoxColors[static_cast<engine::u32>(i) % kBoxColorCount];
            sprite.Texture = m_Texture;

            auto& rigidbody = box.AddComponent<engine::Rigidbody2D>();
            rigidbody.Type = engine::RigidbodyType::Dynamic;

            auto& collider = box.AddComponent<engine::BoxCollider2D>();
            collider.Size = {0.08f, 0.08f};
            collider.Friction = 0.5f;
            collider.Restitution = 0.15f;
        }
    }

    void CreateScriptedDemo() {
        engine::Entity spinner = m_Scene->CreateEntity("LuaSpinner");

        auto& transform = spinner.AddComponent<engine::Transform>();
        transform.Position = {0.55f, 0.30f, 2.0f};
        transform.Scale = {0.14f, 0.14f};

        auto& sprite = spinner.AddComponent<engine::SpriteRenderer>();
        sprite.Color = {1.0f, 0.95f, 0.55f, 1.0f};
        sprite.Texture = m_Texture;

        auto& script = spinner.AddComponent<engine::ScriptComponent>();
        script.ScriptPath = "scripts/spinner.lua";
    }

    void CreateTextures() {
        // 同一個路徑載入兩次:第二次應命中快取,不會再建立 GPU 貼圖。
        m_Texture = engine::ResourceManager::LoadTexture("textures/checker.png");
        const auto duplicate = engine::ResourceManager::LoadTexture("textures/checker.png");

        ENGINE_APP_INFO("Loaded checker.png: id={} valid={} same handle={}",
                        m_Texture.GetID(), m_Texture.IsValid(), m_Texture == duplicate);
    }

    void CreateScene() {
        m_Scene = engine::MakeScope<engine::Scene>();

        const float aspect = 1280.0f / 720.0f;

        engine::Entity cameraEntity = m_Scene->CreateEntity("Camera");
        auto& cameraComponent = cameraEntity.AddComponent<engine::CameraComponent>();
        cameraComponent.Camera =
            engine::MakeRef<engine::OrthographicCamera>(-aspect, aspect, -1.0f, 1.0f);
        cameraComponent.Primary = true;

        m_CameraController = engine::MakeScope<engine::CameraController>(
            *cameraComponent.Camera, aspect, true);

        CreateGrid();
        CreateMovers();
        CreatePhysicsDemo();
        CreateScriptedDemo();

        m_HierarchyPanel.SetScene(m_Scene.get());
    }

    void CreateGrid() {
        static const glm::vec4 kPalette[] = {
            {0.95f, 0.35f, 0.35f, 1.0f},
            {0.35f, 0.85f, 0.45f, 1.0f},
            {0.35f, 0.55f, 0.95f, 1.0f},
            {0.95f, 0.85f, 0.35f, 1.0f},
            {0.85f, 0.45f, 0.95f, 1.0f},
        };
        constexpr engine::u32 kPaletteSize = sizeof(kPalette) / sizeof(kPalette[0]);

        const float half = kGridSize / 2.0f;
        for (int y = 0; y < kGridSize; ++y) {
            for (int x = 0; x < kGridSize; ++x) {
                engine::Entity entity = m_Scene->CreateEntity("Sprite");

                auto& transform = entity.AddComponent<engine::Transform>();
                transform.Position = {(static_cast<float>(x) - half + 0.5f) * kSpacing,
                                      (static_cast<float>(y) - half + 0.5f) * kSpacing, 0.0f};
                transform.Scale = {kSpriteSize, kSpriteSize};

                auto& sprite = entity.AddComponent<engine::SpriteRenderer>();
                sprite.Color = kPalette[static_cast<engine::u32>(x + y) % kPaletteSize];
                sprite.Texture = m_Texture;
            }
        }
    }

    void CreateMovers() {
        static const glm::vec4 kMoverColors[] = {
            {1.0f, 1.0f, 1.0f, 1.0f},
            {1.0f, 0.85f, 0.55f, 1.0f},
            {0.7f, 0.9f, 1.0f, 1.0f},
        };
        constexpr engine::u32 kMoverColorCount =
            sizeof(kMoverColors) / sizeof(kMoverColors[0]);

        m_Movers.reserve(kMoverCount);

        for (int i = 0; i < kMoverCount; ++i) {
            const float index = static_cast<float>(i);

            Mover mover;
            mover.Entity = m_Scene->CreateEntity("Mover");
            mover.Direction = {std::cos((index / kMoverCount) * glm::two_pi<float>()),
                               std::sin((index / kMoverCount) * glm::two_pi<float>())};
            mover.BaseRadius = 0.52f + 0.03f * static_cast<float>(i % 4);
            mover.Phase = index * 0.5f;
            mover.RotationSpeed = (i % 2 == 0 ? 1.0f : -1.0f) * 2.0f;

            const float size = 0.10f + 0.01f * static_cast<float>(i % 4);

            auto& transform = mover.Entity.AddComponent<engine::Transform>();
            transform.Position = {mover.Direction.x * mover.BaseRadius,
                                  mover.Direction.y * mover.BaseRadius, 1.0f};
            transform.Scale = {size, size};

            auto& sprite = mover.Entity.AddComponent<engine::SpriteRenderer>();
            sprite.Color = kMoverColors[static_cast<engine::u32>(i) % kMoverColorCount];
            sprite.Texture = m_Texture;

            m_Movers.push_back(mover);
        }
    }

    engine::Scope<engine::Scene> m_Scene;
    engine::Ref<engine::Font> m_Font;
    engine::Ref<engine::Mesh> m_Cube;
    engine::Ref<engine::Mesh> m_Sphere;
    engine::PerspectiveCamera m_Camera3D;
    engine::SceneHierarchyPanel m_HierarchyPanel;
    engine::Scope<engine::CameraController> m_CameraController;
    engine::Ref<engine::Framebuffer> m_Framebuffer;
    engine::Handle<engine::Texture2D> m_Texture;
    std::vector<Mover> m_Movers;

    float m_Elapsed = 0.0f;
    float m_LogAccumulator = 0.0f;
    engine::Renderer2D::Statistics m_SceneStats;
    engine::u32 m_Frames = 0;
    engine::u32 m_MaxFrames = 0;
};

// 驗證 handled 攔截:若 Escape 沒被上層攔截,這層會印出警告。
class EscapeWatchLayer : public engine::Layer {
public:
    EscapeWatchLayer() : Layer("EscapeWatch") {}

    void OnEvent(engine::Event& event) override {
        engine::EventDispatcher dispatcher(event);
        dispatcher.Dispatch<engine::KeyPressedEvent>([](engine::KeyPressedEvent& e) {
            if (e.GetKeyCode() == engine::KeyCode::Escape) {
                ENGINE_APP_WARN("Escape reached lower layer: handled 未生效");
            }
            return false;
        });
    }
};

} // namespace

engine::Scope<engine::Application> engine::CreateApplication() {
    auto app = engine::MakeScope<engine::Application>(
        engine::WindowDesc{.Title = "Sandbox - M15", .Width = 1280, .Height = 720});

    app->EnableImGui();
    app->PushLayer(engine::MakeScope<EscapeWatchLayer>());
    app->PushLayer(engine::MakeScope<SandboxLayer>());
    return app;
}
