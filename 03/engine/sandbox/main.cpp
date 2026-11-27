#include <engine/Application.h>
#include <engine/Input.h>
#include <engine/Log.h>
#include <engine/events/EventDispatcher.h>
#include <engine/events/KeyEvent.h>
#include <engine/events/MouseEvent.h>
#include <engine/events/WindowEvent.h>
#include <engine/renderer/CameraController.h>
#include <engine/renderer/RenderCommand.h>
#include <engine/renderer/Renderer2D.h>

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace {

constexpr int kGridSize = 100;
constexpr float kSpacing = 0.019f;
constexpr float kSpriteSize = 0.016f;
constexpr engine::u32 kTextureCount = 4;

struct Sprite {
    glm::vec2 Position{0.0f};
    glm::vec2 Size{0.0f};
    glm::vec4 Color{1.0f};
    engine::u32 TextureIndex = 0;
};

engine::Ref<engine::Texture2D> MakePatternTexture(engine::u32 pattern) {
    const engine::u32 size = 32;
    std::vector<engine::u32> pixels(size * size);

    for (engine::u32 y = 0; y < size; ++y) {
        for (engine::u32 x = 0; x < size; ++x) {
            engine::u8 value = 255;

            switch (pattern) {
                case 0: {
                    const bool border = x < 2 || y < 2 || x >= size - 2 || y >= size - 2;
                    value = border ? 40 : 255;
                    break;
                }
                case 1: {
                    const bool dark = ((x / 4) + (y / 4)) % 2 == 0;
                    value = dark ? 70 : 255;
                    break;
                }
                case 2: {
                    const bool dark = ((x + y) / 6) % 2 == 0;
                    value = dark ? 90 : 255;
                    break;
                }
                default: {
                    const float dx = static_cast<float>(x) - (size / 2.0f) + 0.5f;
                    const float dy = static_cast<float>(y) - (size / 2.0f) + 0.5f;
                    const float distance = std::sqrt(dx * dx + dy * dy);
                    value = distance < size * 0.28f ? 60 : 255;
                    break;
                }
            }

            const engine::u8 r = value;
            const engine::u8 g = value;
            const engine::u8 b = value;
            const engine::u8 a = 255;
            pixels[y * size + x] = (static_cast<engine::u32>(a) << 24) |
                                   (static_cast<engine::u32>(b) << 16) |
                                   (static_cast<engine::u32>(g) << 8) |
                                   static_cast<engine::u32>(r);
        }
    }

    return engine::Texture2D::Create(size, size, pixels.data());
}

class SandboxLayer : public engine::Layer {
public:
    SandboxLayer() : Layer("Sandbox"), m_CameraController(1280.0f / 720.0f, true) {}

    void OnAttach() override {
        ENGINE_APP_INFO("SandboxLayer attached");

        if (const char* frames = std::getenv("ENGINE_TEST_FRAMES")) {
            const int value = std::atoi(frames);
            if (value > 0) {
                m_MaxFrames = static_cast<engine::u32>(value);
                ENGINE_APP_INFO("Auto close after {} frames", m_MaxFrames);
            }
        }

        engine::Renderer2D::Init();
        CreateTextures();
        CreateSprites();

        ENGINE_APP_INFO("Sprites: {} (WASD move, Q/E rotate, scroll zoom)", m_Sprites.size());
    }

    void OnDetach() override {
        m_Sprites.clear();
        m_Textures.fill(nullptr);
        engine::Renderer2D::Shutdown();
        ENGINE_APP_INFO("SandboxLayer detached");
    }

    void OnUpdate(float dt) override {
        m_CameraController.OnUpdate(dt);

        m_LogAccumulator += dt;
        if (m_LogAccumulator >= 1.0f) {
            const auto& stats = engine::Renderer2D::GetStats();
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

        engine::RenderCommand::SetClearColor({0.06f, 0.07f, 0.09f, 1.0f});
        engine::RenderCommand::Clear();

        engine::Renderer2D::BeginScene(m_CameraController.GetCamera());

        for (const Sprite& sprite : m_Sprites) {
            engine::Renderer2D::DrawQuad(sprite.Position, sprite.Size,
                                         m_Textures[sprite.TextureIndex], 1.0f, sprite.Color);
        }

        engine::Renderer2D::EndScene();
    }

    void OnEvent(engine::Event& event) override {
        m_CameraController.OnEvent(event);

        engine::EventDispatcher dispatcher(event);

        dispatcher.Dispatch<engine::WindowCloseEvent>([](engine::WindowCloseEvent& e) {
            ENGINE_APP_INFO("{}", e.ToString());
            return false;
        });

        dispatcher.Dispatch<engine::WindowResizeEvent>([](engine::WindowResizeEvent& e) {
            ENGINE_APP_INFO("{}", e.ToString());
            return false;
        });

        dispatcher.Dispatch<engine::KeyPressedEvent>([](engine::KeyPressedEvent& e) {
            ENGINE_APP_INFO("{}", e.ToString());
            if (e.GetKeyCode() == engine::KeyCode::Escape) {
                ENGINE_APP_INFO("Escape pressed, closing");
                engine::Application::Get().Close();
                return true; // handled: 下層 Layer 不會收到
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
    void CreateTextures() {
        for (engine::u32 i = 0; i < kTextureCount; ++i) {
            m_Textures[i] = MakePatternTexture(i);
        }
    }

    void CreateSprites() {
        static const glm::vec4 kPalette[] = {
            {0.95f, 0.35f, 0.35f, 1.0f},
            {0.35f, 0.85f, 0.45f, 1.0f},
            {0.35f, 0.55f, 0.95f, 1.0f},
            {0.95f, 0.85f, 0.35f, 1.0f},
            {0.85f, 0.45f, 0.95f, 1.0f},
        };
        constexpr engine::u32 kPaletteSize = sizeof(kPalette) / sizeof(kPalette[0]);

        m_Sprites.reserve(static_cast<std::size_t>(kGridSize) * kGridSize);

        const float half = kGridSize / 2.0f;
        for (int y = 0; y < kGridSize; ++y) {
            for (int x = 0; x < kGridSize; ++x) {
                Sprite sprite;
                sprite.Position = {(static_cast<float>(x) - half + 0.5f) * kSpacing,
                                   (static_cast<float>(y) - half + 0.5f) * kSpacing};
                sprite.Size = {kSpriteSize, kSpriteSize};
                sprite.Color = kPalette[static_cast<engine::u32>(x + y) % kPaletteSize];
                sprite.TextureIndex = static_cast<engine::u32>(x * 3 + y) % kTextureCount;
                m_Sprites.push_back(sprite);
            }
        }
    }

    engine::CameraController m_CameraController;
    std::array<engine::Ref<engine::Texture2D>, kTextureCount> m_Textures;
    std::vector<Sprite> m_Sprites;

    float m_LogAccumulator = 0.0f;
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
        engine::WindowDesc{.Title = "Sandbox - M4", .Width = 1280, .Height = 720});

    app->PushLayer(engine::MakeScope<EscapeWatchLayer>());
    app->PushLayer(engine::MakeScope<SandboxLayer>());
    return app;
}
