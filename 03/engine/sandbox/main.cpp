#include <engine/Application.h>
#include <engine/CommandLine.h>
#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/audio/AudioEngine.h>
#include <engine/editor/AnimationPanel.h>
#include <engine/editor/AssetBrowserPanel.h>
#include <engine/editor/AssetPathField.h>
#include <engine/editor/ConsolePanel.h>
#include <engine/editor/EditorHistory.h>
#include <engine/editor/GameExporter.h>
#include <engine/editor/Gizmo.h>
#include <engine/editor/Prefab.h>
#include <engine/editor/SceneHierarchyPanel.h>
#include <engine/editor/TilemapPanel.h>
#include <engine/editor/UiScale.h>
#include <engine/events/EventDispatcher.h>
#include <engine/events/KeyEvent.h>
#include <engine/events/MouseEvent.h>
#include <engine/events/WindowEvent.h>
#include <engine/renderer/CameraController.h>
#include <engine/renderer/Font.h>
#include <engine/renderer/Framebuffer.h>
#include <engine/renderer/RenderCommand.h>
#include <engine/renderer/Renderer2D.h>
#include <engine/renderer/TextRenderer.h>
#include <engine/resource/Handle.h>
#include <engine/resource/ResourceManager.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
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

#include <imgui.h>

#include <algorithm>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <cstdlib>
#include <vector>

namespace {

constexpr int kGridSize = 100;
constexpr float kSpacing = 0.019f;
constexpr float kSpriteSize = 0.016f;
constexpr int kMoverCount = 12;
constexpr const char* kScenePath = "scene.json";
constexpr const char* kPlaybackSnapshotPath = "editor-playback.json";
constexpr const char* kSceneDir = "scenes";

enum class PlayState { Edit, Playing, Paused };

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
        const int cliFrames = engine::CommandLine::GetIntOption("--frames", 0);
        if (cliFrames > 0) {
            m_MaxFrames = static_cast<engine::u32>(cliFrames);
            ENGINE_APP_INFO("Auto close after {} frames (--frames)", m_MaxFrames);
        }

        m_BaseImGuiStyle = ImGui::GetStyle();
        UpdateUiScale(engine::Application::Get().GetWindow().Width(),
                      engine::Application::Get().GetWindow().Height(), true);

        engine::ResourceManager::Init();
        engine::Renderer2D::Init();
        m_Font = engine::Font::Load("fonts/DejaVuSans.ttf", 48.0f);
        const bool audioAvailable = engine::AudioEngine::Init();
        (void)audioAvailable;
        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Init();
        CreateFramebuffer();
        CreateTextures();
        CreateScene();
        m_CurrentScenePath = kScenePath;
        m_Dirty = false;
        m_History.Clear();
        m_HierarchyPanel.SetHistory(&m_History);
        m_HierarchyPanel.SetOnSceneModified([this] { m_Dirty = true; });
        m_HierarchyPanel.SetOnPrefabSaved([this] { m_AssetBrowser.Refresh(); });
        m_AssetBrowser.SetOnAssetMoved(
            [this](const std::string& oldPath, const std::string& newPath, bool) {
                UpdateSceneAssetReferences(oldPath, newPath);
            });
        m_HierarchyPanel.SetOnOpenAnimationEditor([this] {
            m_ShowDebug = true;
            m_RequestedToolsTab = 1;
        });
        m_AnimationPanel.SetScene(m_Scene.get());
        m_AnimationPanel.SetHistory(&m_History);
        m_AnimationPanel.SetOnSceneModified([this] { m_Dirty = true; });
        m_TilemapPanel.SetScene(m_Scene.get());
        m_TilemapPanel.SetHistory(&m_History);
        m_TilemapPanel.SetOnSceneModified([this] { m_Dirty = true; });
        std::error_code directoryError;
        std::filesystem::create_directories(kSceneDir, directoryError);

        const std::string startupScene = engine::CommandLine::GetOption("--scene");
        if (!startupScene.empty()) {
            LoadSceneFrom(startupScene);
        }
        const std::string exportDir = engine::CommandLine::GetOption("--export");
        if (!exportDir.empty()) {
            ExportGame(exportDir, engine::CommandLine::GetOption("--title", "My Game"));
            engine::Application::Get().Close();
        }

        const auto& textureStats = engine::ResourceManager::GetTextures().GetStats();
        const auto& shaderStats = engine::ResourceManager::GetShaders().GetStats();

        ENGINE_APP_INFO("Entities: {} (middle-drag pan, wheel zoom, R reset view, F5 save, F9 load, P sound)",
                        m_Scene->GetEntityCount());
        ENGINE_APP_INFO("Resources: textures {} load(s) / {} hit(s), shaders {} load(s) / {} hit(s)",
                        textureStats.Loads, textureStats.Hits, shaderStats.Loads,
                        shaderStats.Hits);
    }

    void OnDetach() override {
        if (m_Scene) {
            engine::AudioSystem::StopScene(*m_Scene);
        }
        ENGINE_APP_INFO("Texture valid before release: {}", m_Texture.IsValid());
        engine::ResourceManager::ReleaseTexture(m_Texture);
        ENGINE_APP_INFO("Texture valid after release: {}", m_Texture.IsValid());

        m_Movers.clear();
        m_Font.reset();
        m_CameraController.reset();
        m_Scene.reset();
        m_Framebuffer.reset();
        engine::ScriptSystem::Shutdown();
        engine::PhysicsSystem::Shutdown();
        engine::AudioEngine::Shutdown();
        engine::Renderer2D::Shutdown();
        engine::ResourceManager::Shutdown();
        ENGINE_APP_INFO("SandboxLayer detached");
    }

    void OnFixedUpdate(float fixedDt) override {
        if (m_Scene && m_PlayState == PlayState::Playing) {
            engine::PhysicsSystem::Update(*m_Scene, fixedDt);
        }
    }

    void OnUpdate(float dt) override {
        PruneInvalidMovers();
        EnsureCameraController();

        if (m_CameraController) {
            m_CameraController->OnUpdate(dt);
        }

        if (m_PlayState == PlayState::Playing) {
            m_Elapsed += dt;

            for (Mover& mover : m_Movers) {
                if (!mover.Entity.IsValid() ||
                    !mover.Entity.HasComponent<engine::Transform>()) {
                    continue;
                }
                const float radius =
                    mover.BaseRadius + 0.06f * std::sin(m_Elapsed * 2.0f + mover.Phase);

                auto& transform = mover.Entity.GetComponent<engine::Transform>();
                transform.Position = {mover.Direction.x * radius,
                                      mover.Direction.y * radius, 1.0f};
                transform.Rotation += mover.RotationSpeed * dt;
            }

            engine::ScriptSystem::Update(*m_Scene, dt);
            engine::AnimationSystem::Update(*m_Scene, dt);

            if (m_ViewportValid && m_Framebuffer) {
                const ImGuiIO& io = ImGui::GetIO();
                const float viewportWidth = std::max(m_ViewportMax.x - m_ViewportMin.x, 1.0f);
                const float viewportHeight = std::max(m_ViewportMax.y - m_ViewportMin.y, 1.0f);
                const glm::vec2 pointer{
                    (io.MousePos.x - m_ViewportMin.x) / viewportWidth,
                    (io.MousePos.y - m_ViewportMin.y) / viewportHeight};
                const bool inside = pointer.x >= 0.0f && pointer.x <= 1.0f &&
                                    pointer.y >= 0.0f && pointer.y <= 1.0f;
                engine::UIInputState input;
                input.Pointer = pointer;
                input.PointerDown = inside && ImGui::IsMouseDown(ImGuiMouseButton_Left);
                input.PointerPressed = inside && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
                input.PointerReleased = inside && ImGui::IsMouseReleased(ImGuiMouseButton_Left);
                engine::UISystem::Update(*m_Scene, input);
            }
        }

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
            engine::UISystem::RenderWorldText(*m_Scene, *camera);
            engine::UISystem::RenderCanvases(*m_Scene);
            m_SceneStats = engine::Renderer2D::GetStats();

            engine::Renderer2D::BeginScene(*camera);
            glm::vec2 viewMin;
            glm::vec2 viewMax;
            ComputeViewBounds(*camera, viewMin, viewMax);
            const float viewHeight = viewMax.y - viewMin.y;
            if (m_ShowGrid) {
                DrawGridOverlay(*camera, viewMin, viewMax, viewHeight);
            }
            DrawPhysicsDebugOverlay(viewHeight);
            DrawSelectionOverlay(viewHeight);
            DrawGizmoOverlay(viewHeight);
            engine::Renderer2D::EndScene();
        }

        m_Framebuffer->Unbind();
        engine::RenderCommand::SetViewport(0, 0, engine::Application::Get().GetWindow().Width(),
                                           engine::Application::Get().GetWindow().Height());
        engine::RenderCommand::SetClearColor({0.1f, 0.1f, 0.12f, 1.0f});
        engine::RenderCommand::Clear();
    }

    void OnImGuiRender() override {
        HandleShortcuts();
        DrawMenuBar();
        DrawToolbar();
        DrawViewport();
        if (m_ShowHierarchy) {
            m_HierarchyPanel.OnImGuiRender();
        }
        if (m_ShowDebug) {
            DrawDebugPanel();
        }
        if (m_ShowAssets) {
            m_AssetBrowser.OnImGuiRender();
        }
        if (m_ShowConsole) {
            m_Console.OnImGuiRender();
        }
        if (m_ShowAbout) {
            ImGui::SetNextWindowSize(ImVec2(360.0f, 150.0f), ImGuiCond_FirstUseEver);
            ImGui::Begin("About Sandbox", &m_ShowAbout);
            ImGui::Text("Engine Sandbox M31 - 2D editor");
            ImGui::Text("OpenGL 4.5 | EnTT | Box2D | Lua | ImGui");
            ImGui::Text("Play mode runs physics, scripts and movers.");
            ImGui::End();
        }
        DrawSceneDialogs();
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
            UpdateUiScale(static_cast<float>(e.GetWidth()),
                          static_cast<float>(e.GetHeight()));
            UpdateCameraAspect(static_cast<float>(e.GetWidth()),
                               static_cast<float>(e.GetHeight()));
            return false;
        });

        dispatcher.Dispatch<engine::KeyPressedEvent>([this](engine::KeyPressedEvent& e) {
            ENGINE_APP_INFO("{}", e.ToString());
            if (e.GetKeyCode() == engine::KeyCode::Escape) {
                ENGINE_APP_INFO("Escape pressed");
                RequestExit();
                return true; // handled: 下層 Layer 不會收到
            }
            if (e.GetKeyCode() == engine::KeyCode::F11) {
                engine::Window& window = engine::Application::Get().GetWindow();
                window.SetFullscreen(!window.IsFullscreen());
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::F5) {
                SaveScene();
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::F9) {
                RequestReloadScene();
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::P) {
                PlayClickSound();
                return true;
            }
            if (e.GetKeyCode() == engine::KeyCode::Delete) {
                m_HierarchyPanel.DeleteSelected();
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
    float Ui(float value) const { return value * m_UiScale; }

    void UpdateUiScale(float width, float height, bool force = false) {
        if (width <= 0.0f || height <= 0.0f) {
            return;
        }
        const float scale = engine::ComputeUiScale(width, height);
        if (!force && std::fabs(scale - m_UiScale) < 0.01f) {
            return;
        }
        m_UiScale = scale;
        ImGuiStyle style = m_BaseImGuiStyle;
        style.ScaleAllSizes(scale);
        ImGui::GetStyle() = style;
        ImGui::GetIO().FontGlobalScale = scale;
        m_HierarchyPanel.SetUiScale(scale);
        m_AssetBrowser.SetUiScale(scale);
        m_Console.SetUiScale(scale);
        m_DebugRelayout = true;
        ENGINE_APP_INFO("Editor UI scale: {:.2f} (window {}x{})", scale,
                        static_cast<int>(width), static_cast<int>(height));
    }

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
    }

    void CreateFramebuffer() {
        const engine::Window& window = engine::Application::Get().GetWindow();
        m_Framebuffer = engine::Framebuffer::Create({window.Width(), window.Height()});
        ENGINE_APP_INFO("Framebuffer created ({}x{})", window.Width(), window.Height());
    }

    static void ComputeViewBounds(const engine::OrthographicCamera& camera,
                                  glm::vec2& outMin, glm::vec2& outMax) {
        const glm::mat4 inverseViewProjection = glm::inverse(camera.GetViewProjectionMatrix());
        outMin = glm::vec2(1e9f);
        outMax = glm::vec2(-1e9f);
        const glm::vec2 corners[] = {{-1.0f, -1.0f}, {1.0f, -1.0f},
                                     {1.0f, 1.0f}, {-1.0f, 1.0f}};
        for (const glm::vec2& corner : corners) {
            const glm::vec4 world = inverseViewProjection * glm::vec4(corner, 0.0f, 1.0f);
            const glm::vec2 point{world.x / world.w, world.y / world.w};
            outMin = glm::min(outMin, point);
            outMax = glm::max(outMax, point);
        }
    }

    glm::vec2 ViewportToWorld(const engine::OrthographicCamera& camera,
                              const glm::vec2& screenPosition) const {
        if (!m_ViewportValid) {
            return glm::vec2(0.0f);
        }
        const float width = std::max(m_ViewportMax.x - m_ViewportMin.x, 1.0f);
        const float height = std::max(m_ViewportMax.y - m_ViewportMin.y, 1.0f);
        const float u = (screenPosition.x - m_ViewportMin.x) / width;
        const float v = (screenPosition.y - m_ViewportMin.y) / height;
        const glm::vec2 ndc{u * 2.0f - 1.0f, 1.0f - v * 2.0f};
        const glm::vec4 world =
            glm::inverse(camera.GetViewProjectionMatrix()) * glm::vec4(ndc, 0.0f, 1.0f);
        return {world.x / world.w, world.y / world.w};
    }

    static void DrawLine2D(const glm::vec2& a, const glm::vec2& b, float thickness,
                           const glm::vec4& color) {
        const glm::vec2 delta = b - a;
        const float length = glm::length(delta);
        if (length <= 1e-6f) {
            return;
        }
        engine::Renderer2D::DrawRotatedQuad((a + b) * 0.5f, {length, thickness},
                                           std::atan2(delta.y, delta.x), color);
    }

    static void DrawGridOverlay(const engine::OrthographicCamera& camera,
                                const glm::vec2& viewMin, const glm::vec2& viewMax,
                                float viewHeight) {
        const float spacing = 0.1f;
        const float thickness = viewHeight / 720.0f * 1.2f;
        const glm::vec4 color{0.75f, 0.80f, 0.90f, 0.13f};
        const float startX = std::floor(viewMin.x / spacing) * spacing;
        const float startY = std::floor(viewMin.y / spacing) * spacing;
        int count = 0;
        for (float x = startX; x <= viewMax.x && count < 400; x += spacing, ++count) {
            DrawLine2D({x, viewMin.y}, {x, viewMax.y}, thickness, color);
        }
        count = 0;
        for (float y = startY; y <= viewMax.y && count < 400; y += spacing, ++count) {
            DrawLine2D({viewMin.x, y}, {viewMax.x, y}, thickness, color);
        }
        (void)camera;
    }

    void DrawSelectionOverlay(float viewHeight) {
        const engine::Entity selected = m_HierarchyPanel.GetSelectedEntity();
        if (!selected.IsValid() || selected.GetScene() != m_Scene.get() ||
            !selected.HasComponent<engine::Transform>()) {
            return;
        }
        const auto& transform = selected.GetComponent<engine::Transform>();
        const float thickness = viewHeight / 720.0f * 2.0f;
        const glm::vec4 color{1.0f, 0.68f, 0.22f, 0.95f};
        const float half = selected.HasComponent<engine::SpriteRenderer>() ? 0.5f : 0.04f;
        const glm::vec2 localCorners[] = {{-half, -half}, {half, -half},
                                          {half, half},  {-half, half}};
        glm::vec2 corners[4];
        for (int i = 0; i < 4; ++i) {
            const glm::vec4 world = transform.Matrix * glm::vec4(localCorners[i], 0.0f, 1.0f);
            corners[i] = {world.x, world.y};
        }
        for (int i = 0; i < 4; ++i) {
            DrawLine2D(corners[i], corners[(i + 1) % 4], thickness, color);
        }
    }

    void DrawGizmoOverlay(float viewHeight) {
        if (m_PlayState != PlayState::Edit) {
            return;
        }
        const engine::Entity selected = m_HierarchyPanel.GetSelectedEntity();
        if (!selected.IsValid() || selected.GetScene() != m_Scene.get() ||
            !selected.HasComponent<engine::Transform>()) {
            return;
        }
        const auto& transform = selected.GetComponent<engine::Transform>();
        const glm::vec2 origin{transform.Matrix[3].x, transform.Matrix[3].y};
        const float size = std::max(viewHeight * 0.18f, 0.05f);
        const float thickness = viewHeight / 720.0f * 2.5f;
        const float handleSize = size * 0.12f;
        const glm::vec4 xColor{1.0f, 0.30f, 0.30f, 1.0f};
        const glm::vec4 yColor{0.30f, 0.95f, 0.40f, 1.0f};
        const glm::vec4 uniformColor{0.40f, 0.65f, 1.0f, 1.0f};

        switch (m_GizmoSettings.Mode) {
        case engine::GizmoMode::Translate: {
            DrawLine2D(origin, origin + glm::vec2(size, 0.0f), thickness, xColor);
            DrawLine2D(origin, origin + glm::vec2(0.0f, size), thickness, yColor);
            engine::Renderer2D::DrawQuad(origin + glm::vec2(size, 0.0f),
                                         glm::vec2(handleSize), xColor);
            engine::Renderer2D::DrawQuad(origin + glm::vec2(0.0f, size),
                                         glm::vec2(handleSize), yColor);
            break;
        }
        case engine::GizmoMode::Rotate: {
            constexpr int kSegments = 48;
            for (int i = 0; i < kSegments; ++i) {
                const float a0 = (static_cast<float>(i) / kSegments) * glm::two_pi<float>();
                const float a1 =
                    (static_cast<float>(i + 1) / kSegments) * glm::two_pi<float>();
                DrawLine2D(origin + glm::vec2(std::cos(a0), std::sin(a0)) * size,
                           origin + glm::vec2(std::cos(a1), std::sin(a1)) * size,
                           thickness, uniformColor);
            }
            engine::Renderer2D::DrawQuad(origin, glm::vec2(handleSize * 0.7f), uniformColor);
            break;
        }
        case engine::GizmoMode::Scale: {
            DrawLine2D(origin, origin + glm::vec2(size, 0.0f), thickness, xColor);
            DrawLine2D(origin, origin + glm::vec2(0.0f, size), thickness, yColor);
            const float box = handleSize * 1.1f;
            engine::Renderer2D::DrawQuad(origin + glm::vec2(size, 0.0f), {box, box}, xColor);
            engine::Renderer2D::DrawQuad(origin + glm::vec2(0.0f, size), {box, box}, yColor);
            engine::Renderer2D::DrawQuad(origin, {box, box}, uniformColor);
            break;
        }
        }
    }

    void ResetCameraView() {
        if (!m_CameraController) {
            return;
        }
        m_CameraController->Reset();
        ENGINE_APP_INFO("Camera view reset (position 0, rotation 0, zoom 1)");
    }

    void CommitGizmoDrag() {
        if (!m_GizmoDrag.Active && m_GizmoDragBefore.empty()) {
            return;
        }
        const char* name = "Gizmo Move";
        if (m_GizmoSettings.Mode == engine::GizmoMode::Rotate) {
            name = "Gizmo Rotate";
        } else if (m_GizmoSettings.Mode == engine::GizmoMode::Scale) {
            name = "Gizmo Scale";
        }
        CommitHistory(name, m_GizmoDragBefore);
        m_GizmoDragBefore.clear();
        m_GizmoDrag.Reset();
    }

    void HandleViewportInput(bool hovered) {
        if (m_GizmoDrag.Active && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            CommitGizmoDrag();
        }
        if (m_PlayState != PlayState::Edit || !m_CameraController || !hovered ||
            !m_ViewportValid) {
            return;
        }
        engine::OrthographicCamera* camera =
            engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (!camera) {
            return;
        }

        const ImGuiIO& io = ImGui::GetIO();
        // 滑鼠滾輪縮放視口(直接讀 ImGui IO,避免被 ImGui mouse capture 攔截)。
        if (hovered && io.MouseWheel != 0.0f) {
            const float zoom = m_CameraController->GetZoomLevel() - io.MouseWheel * 0.15f;
            m_CameraController->SetZoomLevel(std::clamp(zoom, 0.1f, 20.0f));
        }

        // 中鍵拖曳平移視口。
        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
            const glm::vec2 current = ViewportToWorld(*camera, {io.MousePos.x, io.MousePos.y});
            const glm::vec2 previous = ViewportToWorld(
                *camera, {io.MousePos.x - io.MouseDelta.x, io.MousePos.y - io.MouseDelta.y});
            if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f) {
                m_CameraController->Pan(current - previous);
            }
        }

        engine::Entity selected = m_HierarchyPanel.GetSelectedEntity();
        const bool canGizmo = selected.IsValid() && selected.GetScene() == m_Scene.get() &&
                              selected.HasComponent<engine::Transform>();
        if (!canGizmo) {
            CommitGizmoDrag();
            return;
        }

        auto* transform = &selected.GetComponent<engine::Transform>();
        glm::vec2 viewMin;
        glm::vec2 viewMax;
        ComputeViewBounds(*camera, viewMin, viewMax);
        const float size = std::max((viewMax.y - viewMin.y) * 0.18f, 0.05f);
        const glm::vec2 origin{transform->Matrix[3].x, transform->Matrix[3].y};
        const glm::vec2 mouseWorld = ViewportToWorld(*camera, {io.MousePos.x, io.MousePos.y});

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (engine::Gizmo::BeginDrag(m_GizmoDrag, *transform, m_GizmoSettings, origin,
                                         size, mouseWorld)) {
                m_GizmoDragBefore = CaptureSceneString();
            }
        }

        if (m_GizmoDrag.Active) {
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                CommitGizmoDrag();
                return;
            }
            const engine::Entity parent = m_Scene->GetParent(selected);
            glm::mat4 parentWorld{1.0f};
            if (parent.IsValid() && parent.HasComponent<engine::Transform>()) {
                parentWorld = parent.GetComponent<engine::Transform>().Matrix;
            }
            engine::Gizmo::UpdateDrag(m_GizmoDrag, *transform, m_GizmoSettings, parentWorld,
                                      transform->Matrix, mouseWorld);
        }
    }

    void DrawGizmoModeButton(const char* label, engine::GizmoMode mode) {
        const bool selected = m_GizmoSettings.Mode == mode;
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.55f, 0.90f, 1.0f));
        }
        if (ImGui::Button(label)) {
            m_GizmoSettings.Mode = mode;
        }
        if (selected) {
            ImGui::PopStyleColor();
        }
    }

    void DrawPhysicsDebugOverlay(float viewHeight) {
        if (!m_ShowPhysicsDebug || m_PlayState == PlayState::Edit) {
            return;
        }
        std::vector<engine::PhysicsDebugShape> shapes;
        engine::PhysicsSystem::GetDebugShapes(shapes);
        const float thickness = viewHeight / 720.0f * 1.6f;
        for (const auto& shape : shapes) {
            const glm::vec4 color = shape.Dynamic ? glm::vec4(0.35f, 1.0f, 0.55f, 0.95f)
                                                  : glm::vec4(0.35f, 0.8f, 1.0f, 0.85f);
            const std::size_t count = shape.Vertices.size();
            for (std::size_t i = 0; i < count; ++i) {
                DrawLine2D(shape.Vertices[i], shape.Vertices[(i + 1) % count],
                           thickness, color);
            }
        }
    }

    void DrawViewport() {
        if (!m_Framebuffer) {
            return;
        }

        const auto& spec = m_Framebuffer->GetSpecification();
        const float aspect = static_cast<float>(spec.Width) / static_cast<float>(spec.Height);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowPos(ImVec2(Ui(10.0f), Ui(70.0f)), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(Ui(900.0f), Ui(440.0f)), ImGuiCond_Always);
        ImGui::Begin("Scene Viewport", nullptr,
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoSavedSettings);
        m_ViewportFocused = ImGui::IsWindowFocused();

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

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload =
                    ImGui::AcceptDragDropPayload(engine::AssetBrowserPanel::kAssetPathPayload)) {
                const char* dropped = static_cast<const char*>(payload->Data);
                const std::string assetPath = dropped ? dropped : "";
                if (m_PlayState == PlayState::Edit && assetPath.ends_with(".prefab.json")) {
                    if (engine::OrthographicCamera* camera =
                            engine::CameraSystem::GetPrimaryCamera(*m_Scene)) {
                        const ImVec2 mouse = ImGui::GetIO().MousePos;
                        const glm::vec2 world = ViewportToWorld(*camera, {mouse.x, mouse.y});
                        const std::string before = CaptureSceneString();
                        const glm::vec3 position{world.x, world.y, 1.0f};
                        const engine::Entity root =
                            engine::Prefab::Instantiate(*m_Scene, assetPath, &position);
                        if (root.IsValid()) {
                            m_HierarchyPanel.SetSelectedEntity(root);
                            CommitHistory("Instantiate Prefab", before);
                        }
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }

        m_ViewportMin = ImGui::GetItemRectMin();
        m_ViewportMax = ImGui::GetItemRectMax();
        m_ViewportValid = true;
        const bool hovered = ImGui::IsItemHovered();
        HandleViewportInput(hovered);

        ImGui::End();
        ImGui::PopStyleVar();
    }

    void HandleShortcuts() {
        if (m_PlayState != PlayState::Edit) {
            if (m_ViewportFocused && !ImGui::IsAnyItemActive() &&
                ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
                TogglePause();
            }
            return;
        }
        if (ImGui::IsAnyItemActive()) {
            return;
        }
        const ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsKeyPressed(ImGuiKey_R, false)) {
            ResetCameraView();
            return;
        }
        if (!io.KeyCtrl) {
            return;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            if (io.KeyShift) {
                Redo();
            } else {
                Undo();
            }
        } else if (ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
            Redo();
        } else if (ImGui::IsKeyPressed(ImGuiKey_S, false)) {
            if (io.KeyShift) {
                OpenSaveAsPopup();
            } else {
                SaveScene();
            }
        } else if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
            RequestOpenSceneDialog();
        } else if (ImGui::IsKeyPressed(ImGuiKey_N, false)) {
            RequestNewScene();
        } else if (ImGui::IsKeyPressed(ImGuiKey_D, false)) {
            m_HierarchyPanel.DuplicateSelected();
        } else if (ImGui::IsKeyPressed(ImGuiKey_C, false)) {
            m_HierarchyPanel.CopySelected();
        } else if (ImGui::IsKeyPressed(ImGuiKey_V, false)) {
            m_HierarchyPanel.PasteClipboard();
        }
    }

    void DrawSceneDialogs() {
        if (m_OpenUnsavedPopup) {
            m_OpenUnsavedPopup = false;
            ImGui::OpenPopup("Unsaved Changes");
        }
        if (ImGui::BeginPopupModal("Unsaved Changes", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            const std::string label =
                m_CurrentScenePath.empty()
                    ? std::string("Untitled")
                    : std::filesystem::path(m_CurrentScenePath).filename().string();
            ImGui::Text("Scene \"%s\" has unsaved changes.", label.c_str());
            ImGui::TextDisabled("Do you want to save before continuing?");
            int decision = 0; // 1 save, 2 discard, 3 cancel
            if (ImGui::Button("Save")) {
                decision = 1;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Don't Save")) {
                decision = 2;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                decision = 3;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
            if (decision == 1) {
                if (m_CurrentScenePath.empty()) {
                    OpenSaveAsPopup();
                } else if (SaveSceneAs(m_CurrentScenePath)) {
                    ExecutePendingAction();
                } else {
                    ClearPendingAction();
                }
            } else if (decision == 2) {
                ExecutePendingAction();
            } else if (decision == 3) {
                ClearPendingAction();
            }
        }
        if (m_OpenSaveAsPopup) {
            m_OpenSaveAsPopup = false;
            ImGui::OpenPopup("Save Scene As");
        }
        if (ImGui::BeginPopupModal("Save Scene As", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Scene file path (relative to engine/): type, drop or Browse...");
            engine::AssetPathField::Draw("Scene file", m_SaveAsPath,
                                         engine::AssetPathKind::Scene,
                                         "scenes/MyScene.json");
            if (ImGui::Button("Save")) {
                const std::string path = m_SaveAsPath;
                ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
                if (SaveSceneAs(path)) {
                    ExecutePendingAction();
                }
                return;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (m_OpenOpenPopup) {
            m_OpenOpenPopup = false;
            if (m_OpenScenePath.empty()) {
                m_OpenScenePath = kScenePath;
            }
            ImGui::OpenPopup("Open Scene");
        }
        if (ImGui::BeginPopupModal("Open Scene", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Scene file path (relative to engine/): type, drop or Browse...");
            engine::AssetPathField::Draw("Scene file", m_OpenScenePath,
                                         engine::AssetPathKind::Scene,
                                         "scenes/MyScene.json");
            std::vector<std::string> sceneFiles;
            for (const char* dir : {".", kSceneDir}) {
                std::error_code error;
                for (const auto& entry :
                     std::filesystem::directory_iterator(dir, error)) {
                    if (!entry.is_regular_file() ||
                        entry.path().extension() != ".json") {
                        continue;
                    }
                    const std::string name = entry.path().filename().string();
                    if (name == kPlaybackSnapshotPath) {
                        continue;
                    }
                    sceneFiles.push_back(std::string(dir) + "/" + name);
                }
            }
            std::sort(sceneFiles.begin(), sceneFiles.end());
            ImGui::Separator();
            ImGui::TextDisabled("Available scenes");
            ImGui::BeginChild("##SceneList", ImVec2(360.0f, 140.0f), true);
            for (const std::string& path : sceneFiles) {
                if (ImGui::Selectable(path.c_str(), path == m_OpenScenePath)) {
                    m_OpenScenePath = path;
                }
                if (ImGui::IsItemHovered() &&
                    ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    const std::string loadPath = path;
                    ImGui::CloseCurrentPopup();
                    ImGui::EndChild();
                    ImGui::EndPopup();
                    RequestLoadSceneFrom(loadPath);
                    return;
                }
            }
            ImGui::EndChild();
            if (ImGui::Button("Load")) {
                const std::string loadPath = m_OpenScenePath;
                ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
                RequestLoadSceneFrom(loadPath);
                return;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        if (m_OpenExportPopup) {
            m_OpenExportPopup = false;
            m_ExportStatus.clear();
            ImGui::OpenPopup("Export Game");
        }
        if (ImGui::BeginPopupModal("Export Game", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Export current scene as a standalone game folder.");
            ImGui::TextDisabled("The folder will contain Runtime, scene.json and assets/.");
            engine::AssetPathField::Draw("Output folder", m_ExportDir,
                                         engine::AssetPathKind::Folder,
                                         "export/MyGame");
            ImGui::SetNextItemWidth(360.0f);
            ImGui::InputText("Game title", m_ExportTitleBuffer,
                             sizeof(m_ExportTitleBuffer));
            ImGui::TextDisabled("Run: <Output folder>/Runtime --scene scene.json");
            if (!m_ExportStatus.empty()) {
                ImGui::Separator();
                ImGui::TextWrapped("%s", m_ExportStatus.c_str());
            }
            if (ImGui::Button("Export")) {
                const std::string outputDir = m_ExportDir;
                const std::string title = m_ExportTitleBuffer;
                ExportGame(outputDir, title);
            }
            ImGui::SameLine();
            if (ImGui::Button("Close")) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

    }

    void DrawDebugPanel() {
        const ImGuiCond layout = m_DebugRelayout ? ImGuiCond_Always : ImGuiCond_FirstUseEver;
        ImGui::SetNextWindowPos(ImVec2(Ui(910.0f), Ui(70.0f)), layout);
        ImGui::SetNextWindowSize(ImVec2(Ui(360.0f), Ui(280.0f)), layout);
        if (m_RequestedToolsTab >= 0) {
            ImGui::SetNextWindowFocus();
        }
        m_DebugRelayout = false;
        ImGui::Begin("Tools");

        m_AnimationPanel.SetSelectedEntity(m_HierarchyPanel.GetSelectedEntity());
        m_AnimationPanel.SetEditingEnabled(m_PlayState == PlayState::Edit);
        m_TilemapPanel.SetSelectedEntity(m_HierarchyPanel.GetSelectedEntity());
        m_TilemapPanel.SetEditingEnabled(m_PlayState == PlayState::Edit);

        if (ImGui::BeginTabBar("##ToolsTabs")) {
            if (ImGui::BeginTabItem("Debug", nullptr,
                                    m_RequestedToolsTab == 0
                                        ? ImGuiTabItemFlags_SetSelected
                                        : ImGuiTabItemFlags_None)) {
                if (m_RequestedToolsTab == 0) {
                    m_RequestedToolsTab = -1;
                }
                const auto& stats = m_SceneStats;
                const auto& textureStats = engine::ResourceManager::GetTextures().GetStats();
                const auto& shaderStats = engine::ResourceManager::GetShaders().GetStats();

                ImGui::Text("Entities: %u", m_Scene->GetEntityCount());
                ImGui::Text("Quads: %u", stats.QuadCount);
                ImGui::Text("Draw calls: %u", stats.DrawCalls);
                ImGui::Text("Vertices: %u", stats.GetTotalVertexCount());
                ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
                ImGui::Text("Mode: %s | Undo: %zu | Redo: %zu", PlayStateName(),
                            m_History.GetUndoCount(), m_History.GetRedoCount());

                ImGui::Separator();
                bool vsync = engine::Application::Get().GetWindow().IsVSync();
                if (ImGui::Checkbox("VSync", &vsync)) {
                    engine::Application::Get().GetWindow().SetVSync(vsync);
                }
                ImGui::Checkbox("Physics debug draw", &m_ShowPhysicsDebug);

                ImGui::Separator();
                ImGui::Text("Textures: %u load(s) / %u hit(s)", textureStats.Loads,
                            textureStats.Hits);
                ImGui::Text("Shaders: %u load(s) / %u hit(s)", shaderStats.Loads,
                            shaderStats.Hits);

                ImGui::Separator();
                ImGui::Text("Audio: %s | engine: %u | scene sources: %u",
                            engine::AudioEngine::IsInitialized() ? "ready" : "silent",
                            engine::AudioEngine::GetActiveSoundCount(),
                            engine::AudioSystem::GetActiveSourceCount(*m_Scene));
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

                if (m_Framebuffer) {
                    const auto& spec = m_Framebuffer->GetSpecification();
                    ImGui::Text("Framebuffer: %ux%u", spec.Width, spec.Height);
                }

                const engine::OrthographicCamera* camera =
                    engine::CameraSystem::GetPrimaryCamera(*m_Scene);
                if (camera) {
                    const glm::vec3& position = camera->GetPosition();
                    ImGui::Text("Camera: %.2f, %.2f, %.2f", position.x, position.y,
                                position.z);
                }
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Animation", nullptr,
                                    m_RequestedToolsTab == 1
                                        ? ImGuiTabItemFlags_SetSelected
                                        : ImGuiTabItemFlags_None)) {
                if (m_RequestedToolsTab == 1) {
                    m_RequestedToolsTab = -1;
                }
                m_AnimationPanel.DrawContents();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Tilemap", nullptr,
                                    m_RequestedToolsTab == 2
                                        ? ImGuiTabItemFlags_SetSelected
                                        : ImGuiTabItemFlags_None)) {
                if (m_RequestedToolsTab == 2) {
                    m_RequestedToolsTab = -1;
                }
                m_TilemapPanel.DrawContents();
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::End();
    }

    void PlayClickSound() {
        const engine::SoundHandle handle =
            engine::AudioEngine::PlaySound("sounds/click.wav", 0.65f);
        ENGINE_APP_INFO("Play click sound: valid={} active={}", handle.IsValid(),
                        engine::AudioEngine::GetActiveSoundCount());
    }

    const char* PlayStateName() const {
        switch (m_PlayState) {
        case PlayState::Playing:
            return "PLAY";
        case PlayState::Paused:
            return "PAUSED";
        default:
            return "EDIT";
        }
    }

    void DrawMenuBar() {
        if (!ImGui::BeginMainMenuBar()) {
            return;
        }

        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Scene", "Ctrl+N")) {
                RequestNewScene();
            }
            if (ImGui::MenuItem("Open Scene...", "Ctrl+O")) {
                RequestOpenSceneDialog();
            }
            if (ImGui::BeginMenu("Recent Scenes", !m_RecentScenes.empty())) {
                for (const std::string& path : m_RecentScenes) {
                    if (ImGui::MenuItem(path.c_str())) {
                        RequestLoadSceneFrom(path);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Save Scene", "Ctrl+S")) {
                SaveScene();
            }
            if (ImGui::MenuItem("Save Scene As...", "Ctrl+Shift+S")) {
                OpenSaveAsPopup();
            }
            if (ImGui::MenuItem("Reload Scene", "F9", false,
                                !m_CurrentScenePath.empty())) {
                RequestReloadScene();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Import Asset...", nullptr, false,
                                m_PlayState == PlayState::Edit)) {
                m_ShowAssets = true;
                m_AssetBrowser.OpenImportDialog();
            }
            if (ImGui::MenuItem("New Asset Folder...", nullptr, false,
                                m_PlayState == PlayState::Edit)) {
                m_ShowAssets = true;
                m_AssetBrowser.OpenNewFolderDialog();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Export Game...", nullptr,
                                false, m_PlayState == PlayState::Edit)) {
                m_OpenExportPopup = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit", "ESC")) {
                RequestExit();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit")) {
            const bool canEdit = m_PlayState == PlayState::Edit;
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false,
                                canEdit && m_History.CanUndo())) {
                Undo();
            }
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false,
                                canEdit && m_History.CanRedo())) {
                Redo();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Copy Entity", "Ctrl+C", false,
                                canEdit && m_HierarchyPanel.GetSelectedEntity().IsValid())) {
                m_HierarchyPanel.CopySelected();
            }
            if (ImGui::MenuItem("Paste Entity", "Ctrl+V", false,
                                canEdit && m_HierarchyPanel.HasClipboard())) {
                m_HierarchyPanel.PasteClipboard();
            }
            if (ImGui::MenuItem("Duplicate Selected Entity", "Ctrl+D", false,
                                canEdit && m_HierarchyPanel.GetSelectedEntity().IsValid())) {
                m_HierarchyPanel.DuplicateSelected();
            }
            if (ImGui::MenuItem("Delete Selected Entity", "Delete")) {
                m_HierarchyPanel.DeleteSelected();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Demos")) {
            if (ImGui::MenuItem("Collision + Entity API Demo", nullptr, false,
                                m_PlayState == PlayState::Edit)) {
                CreateCollisionDemo();
            }
            if (ImGui::MenuItem("Physics & Scripting API Demo (M28)", nullptr, false,
                                m_PlayState == PlayState::Edit)) {
                CreatePhysicsApiDemo();
            }
            if (ImGui::MenuItem("HUD / Canvas Demo (M29)", nullptr, false,
                                m_PlayState == PlayState::Edit)) {
                CreateHudDemo();
            }
            if (ImGui::MenuItem("Animation, State Machine & Audio Demo (M30)", nullptr, false,
                                m_PlayState == PlayState::Edit)) {
                CreateAnimationAudioDemo();
            }
            if (ImGui::MenuItem("Dino Runner Demo (M31)", nullptr, false,
                                m_PlayState == PlayState::Edit)) {
                CreateDinoDemo();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Play")) {
            if (ImGui::MenuItem("Play", nullptr, m_PlayState == PlayState::Playing,
                                m_PlayState == PlayState::Edit)) {
                StartPlay();
            }
            if (ImGui::MenuItem("Pause/Resume", nullptr, m_PlayState == PlayState::Paused,
                                m_PlayState != PlayState::Edit)) {
                TogglePause();
            }
            if (ImGui::MenuItem("Stop", nullptr, false, m_PlayState != PlayState::Edit)) {
                StopPlay();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Hierarchy + Inspector", nullptr, &m_ShowHierarchy);
            ImGui::MenuItem("Tools (Debug / Animation / Tilemap)", nullptr,
                            &m_ShowDebug);
            if (ImGui::MenuItem("Animation Editor")) {
                m_ShowDebug = true;
                m_RequestedToolsTab = 1;
            }
            ImGui::MenuItem("Assets", nullptr, &m_ShowAssets);
            ImGui::MenuItem("Console", nullptr, &m_ShowConsole);
            ImGui::MenuItem("Physics Debug", nullptr, &m_ShowPhysicsDebug);
            ImGui::Separator();
            if (ImGui::MenuItem("Reset View", "R")) {
                ResetCameraView();
            }
            ImGui::Separator();
            engine::Window& window = engine::Application::Get().GetWindow();
            if (ImGui::MenuItem("Toggle Fullscreen", "F11", window.IsFullscreen())) {
                window.SetFullscreen(!window.IsFullscreen());
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Layout")) {
                ResetLayout();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("About Sandbox")) {
                m_ShowAbout = true;
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }

    void DrawToolbar() {
        ImGui::SetNextWindowPos(ImVec2(0.0f, ImGui::GetFrameHeight()));
        ImGui::SetNextWindowSize(
            ImVec2(ImGui::GetIO().DisplaySize.x, Ui(42.0f)));
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
                                       ImGuiWindowFlags_NoResize |
                                       ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoScrollbar |
                                       ImGuiWindowFlags_NoSavedSettings;
        ImGui::Begin("##Toolbar", nullptr, flags);

        if (m_PlayState == PlayState::Edit) {
            if (ImGui::Button("Play")) {
                StartPlay();
            }
        } else {
            if (ImGui::Button(m_PlayState == PlayState::Playing ? "Pause" : "Resume")) {
                TogglePause();
            }
            ImGui::SameLine();
            if (ImGui::Button("Stop")) {
                StopPlay();
            }
        }

        ImGui::SameLine();
        ImGui::Text("|");
        ImGui::SameLine();
        if (ImGui::Button("Save")) {
            SaveScene();
        }
        ImGui::SameLine();
        if (ImGui::Button("Load")) {
            RequestOpenSceneDialog();
        }

        ImGui::SameLine();
        ImGui::Text("|");
        ImGui::SameLine();
        ImGui::TextDisabled("Add:");
        ImGui::SameLine();
        if (ImGui::Button("Empty")) {
            AddEmptyEntity();
        }
        ImGui::SameLine();
        if (ImGui::Button("Sprite")) {
            AddSpriteEntity();
        }
        ImGui::SameLine();
        if (ImGui::Button("Camera")) {
            AddCameraEntity();
        }

        ImGui::SameLine();
        ImGui::Text("|");
        ImGui::SameLine();
        ImGui::TextDisabled("Gizmo:");
        ImGui::SameLine();
        DrawGizmoModeButton("Move", engine::GizmoMode::Translate);
        ImGui::SameLine();
        DrawGizmoModeButton("Rotate", engine::GizmoMode::Rotate);
        ImGui::SameLine();
        DrawGizmoModeButton("Scale", engine::GizmoMode::Scale);
        ImGui::SameLine();
        ImGui::Checkbox("Grid", &m_ShowGrid);
        ImGui::SameLine();
        ImGui::Checkbox("Snap", &m_GizmoSettings.Snap);

        const ImVec4 color = m_PlayState == PlayState::Playing
                                 ? ImVec4(0.35f, 0.95f, 0.45f, 1.0f)
                                 : (m_PlayState == PlayState::Paused
                                        ? ImVec4(1.0f, 0.82f, 0.35f, 1.0f)
                                        : ImVec4(0.65f, 0.70f, 0.78f, 1.0f));
        const std::string sceneLabel =
            m_CurrentScenePath.empty()
                ? std::string("Untitled")
                : std::filesystem::path(m_CurrentScenePath).filename().string();
        ImGui::SameLine(ImGui::GetWindowWidth() - 280.0f);
        ImGui::TextColored(color, "%s%s | %s", sceneLabel.c_str(),
                           m_Dirty ? "*" : "", PlayStateName());

        ImGui::End();
    }

    void StartPlay() {
        if (m_PlayState != PlayState::Edit) {
            return;
        }

        engine::SceneSerializer serializer(*m_Scene);
        if (!serializer.Serialize(kPlaybackSnapshotPath)) {
            ENGINE_APP_WARN("Failed to create playback snapshot");
            return;
        }

        PruneInvalidMovers();
        EnsureCameraController();
        m_DirtyBeforePlay = m_Dirty;
        m_HasSnapshot = true;
        m_PlayState = PlayState::Playing;
        engine::UISystem::ResetRuntimeState(*m_Scene);
        engine::AudioSystem::PlayScene(*m_Scene);
        ENGINE_APP_INFO("Play started (snapshot saved, {} movers, {} audio sources)",
                        m_Movers.size(), engine::AudioSystem::GetActiveSourceCount(*m_Scene));
    }

    void TogglePause() {
        if (m_PlayState == PlayState::Playing) {
            m_PlayState = PlayState::Paused;
            ENGINE_APP_INFO("Play paused");
        } else if (m_PlayState == PlayState::Paused) {
            m_PlayState = PlayState::Playing;
            ENGINE_APP_INFO("Play resumed");
        }
    }

    void StopPlay(bool restoreSnapshot = true) {
        if (m_PlayState == PlayState::Edit) {
            return;
        }

        engine::AudioSystem::StopScene(*m_Scene);
        m_PlayState = PlayState::Edit;
        if (restoreSnapshot && m_HasSnapshot) {
            LoadSceneFrom(kPlaybackSnapshotPath, false);
            m_Dirty = m_DirtyBeforePlay;
        }
        m_HasSnapshot = false;

        std::error_code error;
        std::filesystem::remove(kPlaybackSnapshotPath, error);
        ENGINE_APP_INFO("Play stopped");
    }

    std::string CaptureSceneString() const {
        engine::SceneSerializer serializer(*m_Scene);
        std::string text;
        serializer.SerializeToString(text);
        return text;
    }

    void CommitHistory(const std::string& name, const std::string& before) {
        if (before.empty()) {
            return;
        }
        const std::string after = CaptureSceneString();
        if (after.empty() || after == before) {
            return;
        }
        m_History.Push(name, before, after);
        m_Dirty = true;
    }

    void Undo() {
        if (m_PlayState != PlayState::Edit || !m_History.CanUndo()) {
            return;
        }
        const std::string name = m_History.GetUndoName();
        std::string state;
        if (!m_History.Undo(state)) {
            return;
        }
        if (ApplySceneSnapshot(state)) {
            m_Dirty = true;
            ENGINE_APP_INFO("Undo: {}", name);
        }
    }

    void Redo() {
        if (m_PlayState != PlayState::Edit || !m_History.CanRedo()) {
            return;
        }
        const std::string name = m_History.GetRedoName();
        std::string state;
        if (!m_History.Redo(state)) {
            return;
        }
        if (ApplySceneSnapshot(state)) {
            m_Dirty = true;
            ENGINE_APP_INFO("Redo: {}", name);
        }
    }

    bool ApplySceneSnapshot(const std::string& state) {
        engine::AudioSystem::StopScene(*m_Scene);
        m_CameraController.reset();
        m_Movers.clear();

        engine::SceneSerializer serializer(*m_Scene);
        if (!serializer.DeserializeFromString(state)) {
            ENGINE_APP_WARN("Failed to restore scene snapshot");
            RebindSceneState();
            return false;
        }

        engine::PhysicsSystem::Shutdown();
        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Shutdown();
        engine::ScriptSystem::Init();

        m_GizmoDrag.Reset();
        m_GizmoDragBefore.clear();
        m_HierarchyPanel.ResetInteractionState();
        m_HierarchyPanel.ClearSelection();
        m_AnimationPanel.ResetInteractionState();
        m_TilemapPanel.ResetInteractionState();
        RebindSceneState();
        return true;
    }

    void AddRecentScene(const std::string& path) {
        if (path.empty() || path == kPlaybackSnapshotPath) {
            return;
        }
        std::erase(m_RecentScenes, path);
        m_RecentScenes.insert(m_RecentScenes.begin(), path);
        if (m_RecentScenes.size() > 8) {
            m_RecentScenes.resize(8);
        }
    }

    void OpenSaveAsPopup() {
        if (m_CurrentScenePath.empty()) {
            m_SaveAsPath = std::string(kSceneDir) + "/scene.json";
        } else {
            m_SaveAsPath = m_CurrentScenePath;
        }
        m_OpenSaveAsPopup = true;
    }

    void ExportGame(const std::string& outputDir, const std::string& title) {
        engine::ExportOptions options;
        options.OutputDir = outputDir.empty() ? "export/Game" : outputDir;
        options.Title = title.empty() ? "My Game" : title;
        const engine::ExportResult result =
            engine::GameExporter::Export(*m_Scene, options);
        if (result.Success) {
            m_ExportStatus = "Exported to " + options.OutputDir + " (" +
                             std::to_string(result.Files.size()) + " files, " +
                             std::to_string(result.AssetCount) + " assets)";
            ENGINE_APP_INFO("{}", m_ExportStatus);
        } else {
            m_ExportStatus = "Export failed: " + result.Message;
            ENGINE_APP_ERROR("{}", m_ExportStatus);
        }
    }

    void SaveScene() {
        if (m_CurrentScenePath.empty()) {
            OpenSaveAsPopup();
            return;
        }
        SaveSceneAs(m_CurrentScenePath);
    }

    bool SaveSceneAs(const std::string& path) {
        if (path.empty()) {
            return false;
        }
        const std::filesystem::path filePath(path);
        if (filePath.has_parent_path()) {
            std::error_code error;
            std::filesystem::create_directories(filePath.parent_path(), error);
        }
        engine::SceneSerializer serializer(*m_Scene);
        if (!serializer.Serialize(path)) {
            ENGINE_APP_WARN("Failed to save scene to {}", path);
            return false;
        }
        m_CurrentScenePath = path;
        m_Dirty = false;
        AddRecentScene(path);
        ENGINE_APP_INFO("Scene saved to {} ({} entities)", path,
                        m_Scene->GetEntityCount());
        return true;
    }

    enum class PendingDocAction { None, NewScene, OpenDialog, OpenPath, Reload, Exit };

    void ClearPendingAction() {
        m_PendingAction = PendingDocAction::None;
        m_PendingDocumentPath.clear();
    }

    void RequestDocumentAction(PendingDocAction action, const std::string& path = {}) {
        m_PendingAction = action;
        m_PendingDocumentPath = path;
        if (m_Dirty && m_PlayState == PlayState::Edit) {
            m_OpenUnsavedPopup = true;
        } else {
            ExecutePendingAction();
        }
    }

    void ExecutePendingAction() {
        const PendingDocAction action = m_PendingAction;
        const std::string path = m_PendingDocumentPath;
        ClearPendingAction();
        switch (action) {
        case PendingDocAction::NewScene:
            NewScene();
            break;
        case PendingDocAction::OpenDialog:
            m_OpenOpenPopup = true;
            break;
        case PendingDocAction::OpenPath:
            LoadSceneFrom(path);
            break;
        case PendingDocAction::Reload:
            if (!m_CurrentScenePath.empty()) {
                LoadSceneFrom(m_CurrentScenePath);
            }
            break;
        case PendingDocAction::Exit:
            engine::Application::Get().Close();
            break;
        case PendingDocAction::None:
        default:
            break;
        }
    }

    void RequestNewScene() { RequestDocumentAction(PendingDocAction::NewScene); }
    void RequestOpenSceneDialog() { RequestDocumentAction(PendingDocAction::OpenDialog); }
    void RequestLoadSceneFrom(const std::string& path) {
        RequestDocumentAction(PendingDocAction::OpenPath, path);
    }
    void RequestReloadScene() { RequestDocumentAction(PendingDocAction::Reload); }
    void RequestExit() { RequestDocumentAction(PendingDocAction::Exit); }

    void ResetLayout() {
        m_DebugRelayout = true;
        m_HierarchyPanel.RequestRelayout();
        m_AssetBrowser.RequestRelayout();
        m_Console.RequestRelayout();
        ENGINE_APP_INFO("Editor layout reset");
    }

    void UpdateSceneAssetReferences(const std::string& oldPath,
                                    const std::string& newPath) {
        if (!m_Scene || oldPath.empty() || newPath.empty() || oldPath == newPath) {
            return;
        }
        auto remap = [&](const std::string& value) -> std::string {
            if (value == oldPath) {
                return newPath;
            }
            if (value.rfind(oldPath + "/", 0) == 0) {
                return newPath + value.substr(oldPath.size());
            }
            return value;
        };
        bool changed = false;
        auto& registry = m_Scene->GetRegistry();
        for (auto [handle, sprite] : registry.view<engine::SpriteRenderer>().each()) {
            (void)handle;
            if (!sprite.Texture.IsValid()) {
                continue;
            }
            const std::string current =
                engine::ResourceManager::GetTexturePath(sprite.Texture);
            const std::string updated = remap(current);
            if (updated != current && !updated.empty()) {
                sprite.Texture = engine::ResourceManager::LoadTexture(updated);
                changed = true;
            }
        }
        for (auto [handle, tilemap] : registry.view<engine::Tilemap>().each()) {
            (void)handle;
            const std::string updated = remap(tilemap.TexturePath);
            if (updated != tilemap.TexturePath) {
                tilemap.TexturePath = updated;
                tilemap.Texture = engine::ResourceManager::LoadTexture(updated);
                changed = true;
            }
        }
        for (auto [handle, script] : registry.view<engine::ScriptComponent>().each()) {
            (void)handle;
            const std::string updated = remap(script.ScriptPath);
            if (updated != script.ScriptPath) {
                script.ScriptPath = updated;
                script.Started = false;
                changed = true;
            }
        }
        for (auto [handle, audio] : registry.view<engine::AudioSource>().each()) {
            (void)handle;
            const std::string updated = remap(audio.ClipPath);
            if (updated != audio.ClipPath) {
                audio.ClipPath = updated;
                changed = true;
            }
        }
        for (auto [handle, prefab] : registry.view<engine::PrefabInstance>().each()) {
            (void)handle;
            const std::string updated = remap(prefab.PrefabPath);
            if (updated != prefab.PrefabPath) {
                prefab.PrefabPath = updated;
                changed = true;
            }
        }
        if (changed) {
            m_Dirty = true;
            ENGINE_APP_INFO("Updated scene asset references: {} -> {}", oldPath, newPath);
        }
    }

    void LoadScene() {
        if (m_CurrentScenePath.empty()) {
            m_OpenOpenPopup = true;
            return;
        }
        LoadSceneFrom(m_CurrentScenePath);
    }

    void LoadSceneFrom(const std::string& path, bool asDocument = true) {
        if (m_PlayState != PlayState::Edit) {
            StopPlay(false);
        }
        engine::AudioSystem::StopScene(*m_Scene);
        m_CameraController.reset();
        m_Movers.clear();

        engine::SceneSerializer serializer(*m_Scene);
        if (!serializer.Deserialize(path)) {
            ENGINE_APP_WARN("Failed to load {}", path);
            RebindSceneState();
            return;
        }

        // 舊 registry 已清空,重建 Box2D world 避免留下舊 body。
        engine::PhysicsSystem::Shutdown();
        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Shutdown();
        engine::ScriptSystem::Init();

        m_GizmoDrag.Reset();
        m_GizmoDragBefore.clear();
        m_HierarchyPanel.ResetInteractionState();
        m_HierarchyPanel.SetScene(m_Scene.get());
        m_AnimationPanel.ResetInteractionState();
        m_TilemapPanel.ResetInteractionState();
        RebindSceneState();
        if (asDocument) {
            m_CurrentScenePath = path;
            m_Dirty = false;
            m_History.Clear();
            AddRecentScene(path);
        }
        ENGINE_APP_INFO("Scene loaded from {} ({} entities)", path,
                        m_Scene->GetEntityCount());
    }

    void NewScene() {
        StopPlay(false);
        engine::AudioSystem::StopScene(*m_Scene);
        m_History.Clear();
        m_Dirty = true;
        m_CurrentScenePath.clear();
        m_HierarchyPanel.ClearSelection();
        m_HierarchyPanel.ResetInteractionState();
        m_AnimationPanel.ResetInteractionState();
        m_TilemapPanel.ResetInteractionState();
        m_CameraController.reset();
        m_Movers.clear();

        engine::PhysicsSystem::Shutdown();
        engine::ScriptSystem::Shutdown();

        m_Scene = engine::MakeScope<engine::Scene>();
        const float aspect = 1280.0f / 720.0f;
        engine::Entity cameraEntity = m_Scene->CreateEntity("Camera");
        auto& cameraComponent = cameraEntity.AddComponent<engine::CameraComponent>();
        cameraComponent.Camera =
            engine::MakeRef<engine::OrthographicCamera>(-aspect, aspect, -1.0f, 1.0f);
        cameraComponent.Primary = true;
        cameraEntity.AddComponent<engine::AudioListener>();

        engine::PhysicsSystem::Init();
        engine::ScriptSystem::Init();
        m_HierarchyPanel.SetScene(m_Scene.get());
        m_AnimationPanel.SetScene(m_Scene.get());
        m_TilemapPanel.SetScene(m_Scene.get());
        RebindSceneState();
        ENGINE_APP_INFO("New empty scene created");
    }

    void AddEmptyEntity() {
        const std::string before = CaptureSceneString();
        engine::Entity entity = m_Scene->CreateEntity("Entity");
        entity.AddComponent<engine::Transform>();
        m_HierarchyPanel.SetSelectedEntity(entity);
        CommitHistory("Add Entity", before);
        ENGINE_APP_INFO("Added empty entity");
    }

    void AddSpriteEntity() {
        const std::string before = CaptureSceneString();
        engine::Entity entity = m_Scene->CreateEntity("SpriteEntity");
        auto& transform = entity.AddComponent<engine::Transform>();
        transform.Position = {0.0f, 0.0f, 1.0f};
        transform.Scale = {0.2f, 0.2f};
        auto& sprite = entity.AddComponent<engine::SpriteRenderer>();
        sprite.Texture = m_Texture;
        m_HierarchyPanel.SetSelectedEntity(entity);
        CommitHistory("Add Sprite", before);
        ENGINE_APP_INFO("Added sprite entity");
    }

    void AddCameraEntity() {
        const std::string before = CaptureSceneString();
        engine::Entity entity = m_Scene->CreateEntity("Camera");
        entity.AddComponent<engine::Transform>();
        auto& cameraComponent = entity.AddComponent<engine::CameraComponent>();
        const float aspect = 1280.0f / 720.0f;
        cameraComponent.Camera =
            engine::MakeRef<engine::OrthographicCamera>(-aspect, aspect, -1.0f, 1.0f);
        cameraComponent.Primary =
            engine::CameraSystem::GetPrimaryCamera(*m_Scene) == nullptr;
        if (!engine::CameraSystem::GetPrimaryCamera(*m_Scene)) {
            entity.AddComponent<engine::AudioListener>();
        }
        m_HierarchyPanel.SetSelectedEntity(entity);
        CommitHistory("Add Camera", before);
        ENGINE_APP_INFO("Added camera entity");
    }

    void PruneInvalidMovers() {
        std::erase_if(m_Movers, [](const Mover& mover) {
            return !mover.Entity.IsValid() ||
                   !mover.Entity.HasComponent<engine::Transform>();
        });
    }

    // 編輯器可能在執行期刪除或更換主相機,確保 controller 不持有失效參考。
    void EnsureCameraController() {
        engine::OrthographicCamera* camera =
            engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (!camera) {
            m_CameraController.reset();
            return;
        }
        if (!m_CameraController || &m_CameraController->GetCamera() != camera) {
            m_CameraController = engine::MakeScope<engine::CameraController>(
                *camera, 1280.0f / 720.0f, false);
        }
    }

    // 重建相機 controller 與動態 Sprite 的執行期狀態(載入場景後呼叫)。
    void RebindSceneState() {
        m_CameraController.reset();
        m_Movers.clear();
        if (m_Scene) {
            engine::UISystem::ResetRuntimeState(*m_Scene);
        }

        engine::OrthographicCamera* camera = engine::CameraSystem::GetPrimaryCamera(*m_Scene);
        if (!camera) {
            ENGINE_APP_WARN("Scene has no primary camera");
            return;
        }

        m_CameraController = engine::MakeScope<engine::CameraController>(
            *camera, 1280.0f / 720.0f, false);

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

    void CreateAnimationDemo() {
        const engine::Handle<engine::Texture2D> sheet =
            engine::ResourceManager::LoadTexture("textures/hero_sheet.png");

        engine::Entity hero = m_Scene->CreateEntity("AnimatedHero");
        auto& transform = hero.AddComponent<engine::Transform>();
        transform.Position = {0.85f, 0.42f, 1.0f};
        transform.Scale = {0.3f, 0.3f};

        auto& sprite = hero.AddComponent<engine::SpriteRenderer>();
        sprite.Texture = sheet;
        sprite.Columns = 4;
        sprite.Rows = 2;

        auto& animator = hero.AddComponent<engine::Animator>();
        animator.Clips.clear();
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Idle", .FirstFrame = 0, .FrameCount = 2, .FramesPerSecond = 4.0f,
            .Loop = true, .Events = {}});
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Walk", .FirstFrame = 0, .FrameCount = 4, .FramesPerSecond = 9.0f,
            .Loop = true, .Events = {}});
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Attack", .FirstFrame = 4, .FrameCount = 4, .FramesPerSecond = 12.0f,
            .Loop = false, .Events = {}});
        animator.CurrentClip = 1;
        animator.CurrentFrame = 0;
        engine::AnimationSystem::ApplyFrame(sprite, animator);

        ENGINE_APP_INFO("Animation demo: hero_sheet.png (4x2), 3 clips");
    }

    void CreateAudioDemo() {
        engine::Entity entity = m_Scene->CreateEntity("AudioSource");
        auto& transform = entity.AddComponent<engine::Transform>();
        transform.Position = {-0.78f, -0.52f, 1.0f};
        transform.Scale = {0.12f, 0.12f};

        auto& sprite = entity.AddComponent<engine::SpriteRenderer>();
        sprite.Texture = m_Texture;
        sprite.Color = {1.0f, 0.82f, 0.35f, 1.0f};

        auto& audio = entity.AddComponent<engine::AudioSource>();
        audio.ClipPath = "sounds/click.wav";
        audio.Volume = 0.55f;
        audio.Loop = false;
        audio.PlayOnAwake = true;
        ENGINE_APP_INFO("Audio demo: sounds/click.wav on Play");
    }

    void CreatePlayerDemo() {
        const engine::Handle<engine::Texture2D> sheet =
            engine::ResourceManager::LoadTexture("textures/hero_sheet.png");

        engine::Entity player = m_Scene->CreateEntity("Player");
        auto& transform = player.AddComponent<engine::Transform>();
        transform.Position = {0.55f, -0.45f, 1.0f};
        transform.Scale = {0.3f, 0.3f};

        auto& sprite = player.AddComponent<engine::SpriteRenderer>();
        sprite.Texture = sheet;
        sprite.Columns = 4;
        sprite.Rows = 2;

        auto& animator = player.AddComponent<engine::Animator>();
        animator.Clips.clear();
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Idle", .FirstFrame = 0, .FrameCount = 2, .FramesPerSecond = 4.0f,
            .Loop = true, .Events = {}});
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Walk", .FirstFrame = 0, .FrameCount = 4, .FramesPerSecond = 9.0f,
            .Loop = true, .Events = {}});
        animator.CurrentClip = 0;
        animator.CurrentFrame = 0;
        engine::AnimationSystem::ApplyFrame(sprite, animator);

        auto& script = player.AddComponent<engine::ScriptComponent>();
        script.ScriptPath = "scripts/player_controller.lua";
        ENGINE_APP_INFO("Player demo: move with A/D or Left/Right in Play mode");
    }

    void CreateTilemapDemo() {
        engine::Entity entity = m_Scene->CreateEntity("Tilemap");
        auto& transform = entity.AddComponent<engine::Transform>();
        transform.Position = {0.0f, -0.92f, 0.5f};

        auto& tilemap = entity.AddComponent<engine::Tilemap>();
        tilemap.Width = 16;
        tilemap.Height = 2;
        tilemap.TileSize = 0.12f;
        tilemap.TexturePath = "textures/tileset.png";
        tilemap.Texture = engine::ResourceManager::LoadTexture(tilemap.TexturePath);
        tilemap.Columns = 4;
        tilemap.Rows = 1;
        tilemap.Tiles.assign(static_cast<std::size_t>(tilemap.Width * tilemap.Height), -1);
        for (int column = 0; column < tilemap.Width; ++column) {
            const int bottom = tilemap.Width + column;
            tilemap.Tiles[static_cast<std::size_t>(bottom)] = 0; // grass
            if (column >= 3 && column <= 6) {
                tilemap.Tiles[static_cast<std::size_t>(column)] = 2; // stone ledges
            }
        }
        ENGINE_APP_INFO("Tilemap demo: {} x {} tiles", tilemap.Width, tilemap.Height);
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

    void CreateCollisionDemo() {
        NewScene();

        // 地面:靜態碰撞體,供 CrateA 落下並觸發 OnCollisionEnter。
        engine::Entity ground = m_Scene->CreateEntity("Ground");
        auto& groundTransform = ground.AddComponent<engine::Transform>();
        groundTransform.Position = {0.0f, -0.92f, 0.5f};
        groundTransform.Scale = {3.6f, 0.12f};
        auto& groundSprite = ground.AddComponent<engine::SpriteRenderer>();
        groundSprite.Texture = m_Texture;
        groundSprite.Color = {0.45f, 0.48f, 0.55f, 1.0f};
        auto& groundBody = ground.AddComponent<engine::Rigidbody2D>();
        groundBody.Type = engine::RigidbodyType::Static;
        auto& groundCollider = ground.AddComponent<engine::BoxCollider2D>();
        groundCollider.Size = {3.6f, 0.12f};
        groundCollider.Friction = 0.6f;

        // 綠色 Trigger 區域:只發送 OnTrigger*,不阻擋 CrateB。
        engine::Entity trigger = m_Scene->CreateEntity("GemTrigger");
        auto& triggerTransform = trigger.AddComponent<engine::Transform>();
        triggerTransform.Position = {0.7f, -0.25f, 0.6f};
        triggerTransform.Scale = {0.9f, 1.1f};
        auto& triggerSprite = trigger.AddComponent<engine::SpriteRenderer>();
        triggerSprite.Texture = m_Texture;
        triggerSprite.Color = {0.25f, 0.90f, 0.45f, 0.35f};
        auto& triggerBody = trigger.AddComponent<engine::Rigidbody2D>();
        triggerBody.Type = engine::RigidbodyType::Static;
        auto& triggerCollider = trigger.AddComponent<engine::BoxCollider2D>();
        triggerCollider.Size = {0.9f, 1.1f};
        triggerCollider.IsTrigger = true;

        // Bonus:Trigger 進入時由 Lua FindEntity + Destroy 移除。
        engine::Entity bonus = m_Scene->CreateEntity("Bonus");
        auto& bonusTransform = bonus.AddComponent<engine::Transform>();
        bonusTransform.Position = {0.7f, -0.25f, 0.8f};
        bonusTransform.Scale = {0.2f, 0.2f};
        auto& bonusSprite = bonus.AddComponent<engine::SpriteRenderer>();
        bonusSprite.Texture = m_Texture;
        bonusSprite.Color = {1.0f, 0.85f, 0.25f, 1.0f};

        auto addCrate = [this](const char* name, float x, const glm::vec4& color) {
            engine::Entity crate = m_Scene->CreateEntity(name);
            auto& transform = crate.AddComponent<engine::Transform>();
            transform.Position = {x, 0.95f, 1.0f};
            transform.Scale = {0.22f, 0.22f};
            auto& sprite = crate.AddComponent<engine::SpriteRenderer>();
            sprite.Texture = m_Texture;
            sprite.Color = color;
            auto& body = crate.AddComponent<engine::Rigidbody2D>();
            body.Type = engine::RigidbodyType::Dynamic;
            body.FixedRotation = true;
            auto& collider = crate.AddComponent<engine::BoxCollider2D>();
            collider.Size = {0.22f, 0.22f};
            collider.Friction = 0.6f;
            collider.Restitution = 0.0f;
            auto& script = crate.AddComponent<engine::ScriptComponent>();
            script.ScriptPath = "scripts/collision_demo.lua";
        };
        addCrate("CrateA", -0.8f, {1.0f, 0.55f, 0.35f, 1.0f});
        addCrate("CrateB", 0.7f, {0.45f, 0.65f, 1.0f, 1.0f});

        m_HierarchyPanel.SetScene(m_Scene.get());
        m_Dirty = true;
        ENGINE_APP_INFO("Collision demo loaded: press Play (CrateA lands, CrateB enters GemTrigger)");
    }

    void CreatePhysicsApiDemo() {
        NewScene();

        auto addCircle = [this](const char* name, float x, float y, float radius,
                                const glm::vec4& color, int layer, engine::u32 mask) {
            engine::Entity entity = m_Scene->CreateEntity(name);
            auto& transform = entity.AddComponent<engine::Transform>();
            transform.Position = {x, y, 1.0f};
            transform.Scale = {radius * 2.0f, radius * 2.0f};
            auto& sprite = entity.AddComponent<engine::SpriteRenderer>();
            sprite.Texture = m_Texture;
            sprite.Color = color;
            auto& body = entity.AddComponent<engine::Rigidbody2D>();
            body.Type = engine::RigidbodyType::Dynamic;
            auto& collider = entity.AddComponent<engine::CircleCollider2D>();
            collider.Radius = radius;
            collider.Layer = layer;
            collider.Mask = mask;
            return entity;
        };

        // 地面(layer 1),所有 layer 1/2 的圓形都會落下碰撞。
        engine::Entity ground = m_Scene->CreateEntity("M28Ground");
        auto& groundTransform = ground.AddComponent<engine::Transform>();
        groundTransform.Position = {0.0f, -1.0f, 0.5f};
        groundTransform.Scale = {4.0f, 0.2f};
        auto& groundSprite = ground.AddComponent<engine::SpriteRenderer>();
        groundSprite.Texture = m_Texture;
        groundSprite.Color = {0.45f, 0.48f, 0.55f, 1.0f};
        ground.AddComponent<engine::Rigidbody2D>().Type = engine::RigidbodyType::Static;
        auto& groundCollider = ground.AddComponent<engine::BoxCollider2D>();
        groundCollider.Size = {4.0f, 0.2f};
        groundCollider.Layer = 1;
        groundCollider.Mask = 0xFFu;

        addCircle("BallA", -0.7f, 1.6f, 0.25f, {1.0f, 0.45f, 0.40f, 1.0f}, 1, 0x3u);
        addCircle("BallB", 0.8f, 2.0f, 0.35f, {0.40f, 0.70f, 1.0f, 1.0f}, 2, 0x3u);
        // 只和 layer 3 碰撞,因此會穿過地面,示範 Mask 過濾。
        addCircle("Ghost", 0.0f, 2.6f, 0.18f, {0.75f, 0.55f, 1.0f, 0.55f}, 1, 0x4u);

        for (int i = 0; i < 2; ++i) {
            engine::Entity enemy = m_Scene->CreateEntity("Enemy");
            auto& transform = enemy.AddComponent<engine::Transform>();
            transform.Position = {1.4f + 0.35f * static_cast<float>(i), 1.0f, 0.2f};
            auto& sprite = enemy.AddComponent<engine::SpriteRenderer>();
            sprite.Texture = m_Texture;
            sprite.Color = {1.0f, 0.85f, 0.30f, 1.0f};
        }

        engine::Entity controller = m_Scene->CreateEntity("M28Demo");
        controller.AddComponent<engine::Transform>().Position = {0.0f, 0.0f, 3.0f};
        auto& script = controller.AddComponent<engine::ScriptComponent>();
        script.ScriptPath = "scripts/physics_api_demo.lua";

        m_HierarchyPanel.SetScene(m_Scene.get());
        m_Dirty = true;
        ENGINE_APP_INFO("M28 demo loaded: press Play (Raycast/Overlap/events/timers/physics API)");
    }

    void CreateHudDemo() {
        NewScene();

        engine::Entity canvas = m_Scene->CreateEntity("HUDCanvas");
        canvas.AddComponent<engine::Transform>();
        auto& canvasComponent = canvas.AddComponent<engine::Canvas>();
        canvasComponent.ReferenceWidth = 1280.0f;
        canvasComponent.ReferenceHeight = 720.0f;

        auto addChild = [this, canvas](const char* name, float x, float y) {
            engine::Entity child = m_Scene->CreateEntity(name);
            auto& transform = child.AddComponent<engine::Transform>();
            transform.Position = {x, y, 0.0f};
            m_Scene->SetParent(child, canvas);
            return child;
        };

        engine::Entity topBar = addChild("HudTopBar", 0.0f, 0.0f);
        auto& topRect = topBar.AddComponent<engine::UIRect>();
        topRect.Size = {1280.0f, 270.0f};
        topRect.Color = {0.06f, 0.08f, 0.12f, 0.78f};

        engine::Entity scoreText = addChild("ScoreText", 40.0f, 24.0f);
        auto& score = scoreText.AddComponent<engine::TextComponent>();
        score.Text = "Score: 0";
        score.FontSize = 38.0f;
        score.Color = {1.0f, 0.88f, 0.42f, 1.0f};

        engine::Entity healthText = addChild("HealthText", 40.0f, 84.0f);
        auto& health = healthText.AddComponent<engine::TextComponent>();
        health.Text = "Health: 100/100";
        health.FontSize = 28.0f;
        health.Color = {0.92f, 0.96f, 1.0f, 1.0f};

        engine::Entity barBack = addChild("HealthBarBg", 40.0f, 140.0f);
        auto& backRect = barBack.AddComponent<engine::UIRect>();
        backRect.Size = {320.0f, 28.0f};
        backRect.Color = {0.16f, 0.19f, 0.24f, 1.0f};

        engine::Entity barFill = addChild("HealthFill", 40.0f, 140.0f);
        auto& fillRect = barFill.AddComponent<engine::UIRect>();
        fillRect.Size = {320.0f, 28.0f};
        fillRect.Color = {0.30f, 0.86f, 0.45f, 1.0f};

        engine::Entity healButton = addChild("HealButton", 420.0f, 112.0f);
        auto& heal = healButton.AddComponent<engine::UIButton>();
        heal.Label = "Heal +10";
        heal.Size = {210.0f, 64.0f};
        heal.FontSize = 26.0f;
        heal.NormalColor = {0.20f, 0.48f, 0.32f, 1.0f};
        heal.HoverColor = {0.28f, 0.64f, 0.42f, 1.0f};
        heal.PressedColor = {0.14f, 0.34f, 0.22f, 1.0f};

        engine::Entity damageButton = addChild("DamageButton", 650.0f, 112.0f);
        auto& damage = damageButton.AddComponent<engine::UIButton>();
        damage.Label = "Damage -10";
        damage.Size = {210.0f, 64.0f};
        damage.FontSize = 26.0f;
        damage.NormalColor = {0.55f, 0.24f, 0.24f, 1.0f};
        damage.HoverColor = {0.74f, 0.33f, 0.33f, 1.0f};
        damage.PressedColor = {0.38f, 0.16f, 0.16f, 1.0f};

        engine::Entity helpText = addChild("HelpText", 40.0f, 212.0f);
        auto& help = helpText.AddComponent<engine::TextComponent>();
        help.Text = "Play mode: click Heal / Damage. Score rises every 1.5s.";
        help.FontSize = 22.0f;
        help.Color = {0.72f, 0.78f, 0.88f, 1.0f};

        auto& script = canvas.AddComponent<engine::ScriptComponent>();
        script.ScriptPath = "scripts/hud_demo.lua";

        m_HierarchyPanel.SetScene(m_Scene.get());
        m_Dirty = true;
        ENGINE_APP_INFO("M29 HUD demo loaded: press Play and click Heal / Damage");
    }

    void CreateAnimationAudioDemo() {
        NewScene();

        const engine::Handle<engine::Texture2D> sheet =
            engine::ResourceManager::LoadTexture("textures/hero_sheet.png");
        engine::Entity hero = m_Scene->CreateEntity("AnimatedHero");
        auto& transform = hero.AddComponent<engine::Transform>();
        transform.Position = {0.0f, 0.0f, 1.0f};
        transform.Scale = {0.5f, 0.5f};
        auto& sprite = hero.AddComponent<engine::SpriteRenderer>();
        sprite.Texture = sheet;
        sprite.Columns = 4;
        sprite.Rows = 2;
        auto& animator = hero.AddComponent<engine::Animator>();
        animator.Clips.clear();
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Idle", .FirstFrame = 0, .FrameCount = 2, .FramesPerSecond = 4.0f,
            .Loop = true, .Events = {}});
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Walk", .FirstFrame = 0, .FrameCount = 4, .FramesPerSecond = 8.0f,
            .Loop = true, .Events = {{1, "step"}}});
        animator.Clips.push_back(engine::AnimationClip{
            .Name = "Attack", .FirstFrame = 4, .FrameCount = 4, .FramesPerSecond = 10.0f,
            .Loop = false, .Events = {{1, "hit"}}});
        animator.Transitions = {
            {"Idle", "Walk", "walk"},
            {"Walk", "Idle", "stop"},
            {"*", "Attack", "attack"},
            {"Attack", "Idle", ""},
        };
        animator.CurrentClip = 0;
        animator.CurrentFrame = 0;
        engine::AnimationSystem::ApplyFrame(sprite, animator);

        auto& audio = hero.AddComponent<engine::AudioSource>();
        audio.ClipPath = "sounds/click.wav";
        audio.Volume = 0.6f;
        audio.Loop = false;
        audio.PlayOnAwake = false;

        auto& script = hero.AddComponent<engine::ScriptComponent>();
        script.ScriptPath = "scripts/animation_audio_demo.lua";

        engine::Entity label = m_Scene->CreateEntity("WorldLabel");
        label.AddComponent<engine::Transform>().Position = {-1.35f, 0.78f, 2.0f};
        auto& text = label.AddComponent<engine::TextComponent>();
        text.Text = "M30: Animation Events + State Machine + Audio";
        text.FontSize = 0.16f;
        text.Color = {0.90f, 0.95f, 1.0f, 1.0f};

        m_HierarchyPanel.SetScene(m_Scene.get());
        m_Dirty = true;
        ENGINE_APP_INFO("M30 demo loaded: press Play (triggers, events, audio APIs)");
    }

    void CreateDinoDemo() {
        // 範例專案:載入 scenes/dino_runner.json 與 assets/ 內的 Dino 素材。
        LoadSceneFrom("scenes/dino_runner.json");
        if (m_Scene && m_Scene->GetEntityCount() > 1) {
            ENGINE_APP_INFO("M31 Dino Runner demo loaded: press Play (Up/W jump, Down/S duck, R restart)");
        } else {
            ENGINE_APP_WARN("Dino Runner scene not found: scenes/dino_runner.json");
        }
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
        cameraEntity.AddComponent<engine::AudioListener>();

        m_CameraController = engine::MakeScope<engine::CameraController>(
            *cameraComponent.Camera, aspect, false);

        // 預設啟動為空白場景:只保留必要的 Camera(與 AudioListener)。
        // 示範用建立函式(CreateGrid/CreateMovers/Create*Demo)保留在類別中,
        // 需要時可再呼叫。
        m_HierarchyPanel.SetScene(m_Scene.get());
        ENGINE_APP_INFO("Empty startup scene created (Camera only)");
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
    engine::SceneHierarchyPanel m_HierarchyPanel;
    engine::AnimationPanel m_AnimationPanel;
    engine::TilemapPanel m_TilemapPanel;
    engine::AssetBrowserPanel m_AssetBrowser;
    engine::ConsolePanel m_Console;
    engine::Scope<engine::CameraController> m_CameraController;
    engine::Ref<engine::Framebuffer> m_Framebuffer;
    engine::Handle<engine::Texture2D> m_Texture;
    std::vector<Mover> m_Movers;

    engine::GizmoSettings m_GizmoSettings;
    engine::GizmoDragState m_GizmoDrag;
    std::string m_GizmoDragBefore;
    engine::EditorHistory m_History;
    std::string m_CurrentScenePath;
    bool m_Dirty = false;
    bool m_DirtyBeforePlay = false;
    std::vector<std::string> m_RecentScenes;
    bool m_OpenOpenPopup = false;
    bool m_OpenSaveAsPopup = false;
    bool m_OpenExportPopup = false;
    ImGuiStyle m_BaseImGuiStyle;
    float m_UiScale = 1.0f;
    bool m_DebugRelayout = false;
    int m_RequestedToolsTab = -1;
    bool m_OpenUnsavedPopup = false;
    PendingDocAction m_PendingAction = PendingDocAction::None;
    std::string m_PendingDocumentPath;
    std::string m_ExportDir = "export/Game";
    char m_ExportTitleBuffer[128] = "My Game";
    std::string m_ExportStatus;
    std::string m_OpenScenePath = "scene.json";
    std::string m_SaveAsPath = "scenes/scene.json";
    bool m_ShowGrid = true;
    bool m_ShowPhysicsDebug = true;
    bool m_ViewportFocused = false;
    ImVec2 m_ViewportMin{0.0f, 0.0f};
    ImVec2 m_ViewportMax{0.0f, 0.0f};
    bool m_ViewportValid = false;

    PlayState m_PlayState = PlayState::Edit;
    bool m_HasSnapshot = false;
    bool m_ShowHierarchy = true;
    bool m_ShowDebug = true;
    bool m_ShowAssets = true;
    bool m_ShowConsole = true;
    bool m_ShowAbout = false;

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
        engine::WindowDesc{.Title = "Sandbox - M31", .Width = 1280, .Height = 720});

    app->EnableImGui();
    app->PushLayer(engine::MakeScope<EscapeWatchLayer>());
    app->PushLayer(engine::MakeScope<SandboxLayer>());
    return app;
}
