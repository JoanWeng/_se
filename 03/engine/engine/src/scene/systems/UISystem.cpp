#include <engine/scene/systems/UISystem.h>

#include <engine/resource/ResourceManager.h>
#include <engine/renderer/Font.h>
#include <engine/renderer/OrthographicCamera.h>
#include <engine/renderer/Renderer2D.h>
#include <engine/renderer/TextRenderer.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

#include <algorithm>
#include <vector>

namespace engine {

namespace {

bool FindCanvas(Scene& scene, Entity entity, Entity& outCanvas) {
    for (Entity current = entity; current.IsValid(); current = scene.GetParent(current)) {
        if (current.HasComponent<Canvas>()) {
            outCanvas = current;
            return true;
        }
    }
    return false;
}

Ref<Font> GetFont(const std::string& path) {
    if (!ResourceManager::IsInitialized()) {
        return nullptr;
    }
    return ResourceManager::LoadFont(path, 48.0f).GetRef();
}

void DrawTextTopLeft(const Ref<Font>& font, const std::string& text,
                     const glm::vec2& topLeft, float fontSize, const glm::vec4& color,
                     int alignment = 0, float anchorX = 0.0f) {
    if (!font || !font->IsValid() || fontSize <= 0.0f) {
        return;
    }
    const float scale = fontSize / std::max(1.0f, font->GetPixelHeight());
    const float width = TextRenderer::MeasureWidth(font, text, scale);
    float x = topLeft.x;
    if (alignment == 1) {
        x = anchorX - width * 0.5f;
    } else if (alignment == 2) {
        x = anchorX - width;
    }
    const float baseline = topLeft.y - font->GetLineHeight() * scale * 0.80f;
    TextRenderer::DrawString(font, text, {x, baseline}, scale, color);
}

// Canvas 排版使用左上角原點、Y 向下;Renderer2D/文字字型沿用 Y 向上的世界座標,
// 因此繪製時把 Canvas Y 轉成 worldTop = canvasHeight - uiY,避免貼圖/文字上下顛倒。
void DrawCenteredText(const Ref<Font>& font, const std::string& text,
                      const glm::vec2& uiTopLeft, const glm::vec2& size, float fontSize,
                      const glm::vec4& color, float canvasHeight) {
    if (!font || !font->IsValid() || fontSize <= 0.0f) {
        return;
    }
    const float scale = fontSize / std::max(1.0f, font->GetPixelHeight());
    const float width = TextRenderer::MeasureWidth(font, text, scale);
    const float lineHeight = font->GetLineHeight() * scale;
    const float uiTextTop = uiTopLeft.y + (size.y - lineHeight) * 0.5f;
    const float worldLeft = uiTopLeft.x + (size.x - width) * 0.5f;
    const float worldTop = canvasHeight - uiTextTop;
    const float baseline = worldTop - lineHeight * 0.80f;
    TextRenderer::DrawString(font, text, {worldLeft, baseline}, scale, color);
}

void DrawCanvasText(const Ref<Font>& font, const std::string& text,
                    const glm::vec2& uiTopLeft, float fontSize, const glm::vec4& color,
                    int alignment, float anchorX, float canvasHeight) {
    if (!font || !font->IsValid() || fontSize <= 0.0f) {
        return;
    }
    const float scale = fontSize / std::max(1.0f, font->GetPixelHeight());
    const float width = TextRenderer::MeasureWidth(font, text, scale);
    float x = uiTopLeft.x;
    if (alignment == 1) {
        x = anchorX - width * 0.5f;
    } else if (alignment == 2) {
        x = anchorX - width;
    }
    const float worldTop = canvasHeight - uiTopLeft.y;
    const float baseline = worldTop - font->GetLineHeight() * scale * 0.80f;
    TextRenderer::DrawString(font, text, {x, baseline}, scale, color);
}

} // namespace

bool UISystem::ResolveCanvasRect(Scene& scene, Entity entity, glm::vec2& outTopLeft,
                                 glm::vec2& outScale, Entity* outCanvas) {
    outTopLeft = {0.0f, 0.0f};
    outScale = {1.0f, 1.0f};
    if (!entity.IsValid() || entity.GetScene() != &scene) {
        return false;
    }

    Entity canvas;
    if (!FindCanvas(scene, entity, canvas)) {
        return false;
    }
    if (outCanvas) {
        *outCanvas = canvas;
    }

    std::vector<Entity> chain;
    for (Entity current = entity; current.IsValid() && current != canvas;
         current = scene.GetParent(current)) {
        chain.push_back(current);
    }
    std::reverse(chain.begin(), chain.end());

    glm::vec2 position{0.0f, 0.0f};
    glm::vec2 scale{1.0f, 1.0f};
    for (const Entity& node : chain) {
        if (const auto* transform = scene.GetRegistry().try_get<Transform>(node.GetHandle())) {
            position += glm::vec2(transform->Position.x, transform->Position.y) * scale;
            scale *= transform->Scale;
        }
    }
    outTopLeft = position;
    outScale = scale;
    return true;
}

void UISystem::Update(Scene& scene, const UIInputState& input) {
    auto& registry = scene.GetRegistry();
    for (auto [handle, button] : registry.view<UIButton>().each()) {
        button.Hovered = false;
        button.Clicked = false;
        (void)handle;
    }

    for (auto [handle, button] : registry.view<UIButton>().each()) {
        const Entity entity{handle, &scene};
        Entity canvas;
        glm::vec2 topLeft;
        glm::vec2 scale;
        if (!ResolveCanvasRect(scene, entity, topLeft, scale, &canvas)) {
            continue;
        }
        const auto* canvasData = registry.try_get<Canvas>(canvas.GetHandle());
        if (!canvasData) {
            continue;
        }
        const float width = std::max(1.0f, canvasData->ReferenceWidth);
        const float height = std::max(1.0f, canvasData->ReferenceHeight);
        const glm::vec2 pointer{input.Pointer.x * width, input.Pointer.y * height};
        const glm::vec2 size{button.Size.x * scale.x, button.Size.y * scale.y};
        const bool hovered = button.Interactable && pointer.x >= topLeft.x &&
                             pointer.y >= topLeft.y && pointer.x <= topLeft.x + size.x &&
                             pointer.y <= topLeft.y + size.y;
        button.Hovered = hovered;
        if (hovered && input.PointerPressed) {
            button.Pressed = true;
        }
        if (button.Pressed && input.PointerReleased && hovered) {
            button.Clicked = true;
            ++button.ClickCount;
        }
        if (input.PointerReleased || !input.PointerDown) {
            button.Pressed = false;
        }
    }
}

void UISystem::ResetRuntimeState(Scene& scene) {
    for (auto [handle, button] : scene.GetRegistry().view<UIButton>().each()) {
        (void)handle;
        button.Hovered = false;
        button.Pressed = false;
        button.Clicked = false;
        button.ClickCount = 0;
    }
}

void UISystem::RenderWorldText(Scene& scene, const OrthographicCamera& camera) {
    auto& registry = scene.GetRegistry();
    if (registry.view<TextComponent>().empty()) {
        return;
    }

    Renderer2D::BeginScene(camera);
    for (auto [handle, text] : registry.view<TextComponent>().each()) {
        const Entity entity{handle, &scene};
        Entity canvas;
        if (FindCanvas(scene, entity, canvas)) {
            continue;
        }
        const auto* transform = registry.try_get<Transform>(handle);
        const glm::vec2 position = transform
            ? glm::vec2(transform->Position.x, transform->Position.y) : glm::vec2(0.0f);
        const Ref<Font> font = GetFont(text.FontPath);
        DrawTextTopLeft(font, text.Text, position, text.FontSize, text.Color,
                        text.Alignment, position.x);
    }
    Renderer2D::EndScene();
}

void UISystem::RenderCanvases(Scene& scene) {
    auto& registry = scene.GetRegistry();
    for (auto [canvasHandle, canvas] : registry.view<Canvas>().each()) {
        const float width = std::max(1.0f, canvas.ReferenceWidth);
        const float height = std::max(1.0f, canvas.ReferenceHeight);
        const Entity canvasEntity{canvasHandle, &scene};

        std::vector<Entity> uiEntities;
        for (auto [handle, tag] : registry.view<Tag>().each()) {
            (void)tag;
            const Entity entity{handle, &scene};
            if (!entity.HasComponent<UIRect>() && !entity.HasComponent<UIButton>() &&
                !entity.HasComponent<TextComponent>()) {
                continue;
            }
            Entity foundCanvas;
            if (FindCanvas(scene, entity, foundCanvas) && foundCanvas == canvasEntity) {
                uiEntities.push_back(entity);
            }
        }
        if (uiEntities.empty()) {
            continue;
        }

        // 使用標準 Y 向上正交投影(文字貼圖方向才正確),Canvas 的 Y 向下座標
        // 在繪製時換算成 worldTop = height - uiY。
        OrthographicCamera uiCamera(0.0f, width, 0.0f, height);
        Renderer2D::BeginScene(uiCamera);

        // 背景與按鈕先畫,文字最後畫,確保文字在上層。
        for (const Entity& entity : uiEntities) {
            const auto handle = entity.GetHandle();
            if (const auto* rect = registry.try_get<UIRect>(handle)) {
                glm::vec2 topLeft;
                glm::vec2 scale;
                if (!ResolveCanvasRect(scene, entity, topLeft, scale)) {
                    continue;
                }
                const glm::vec2 size{rect->Size.x * scale.x, rect->Size.y * scale.y};
                if (size.x > 0.0f && size.y > 0.0f) {
                    const glm::vec2 worldCenter{
                        topLeft.x + size.x * 0.5f,
                        height - (topLeft.y + size.y * 0.5f)};
                    Renderer2D::DrawQuad(worldCenter, size, rect->Color);
                }
            }
        }
        for (const Entity& entity : uiEntities) {
            const auto* button = registry.try_get<UIButton>(entity.GetHandle());
            if (!button) {
                continue;
            }
            glm::vec2 topLeft;
            glm::vec2 scale;
            if (!ResolveCanvasRect(scene, entity, topLeft, scale)) {
                continue;
            }
            const glm::vec2 size{button->Size.x * scale.x, button->Size.y * scale.y};
            glm::vec4 color = button->NormalColor;
            if (button->Pressed) {
                color = button->PressedColor;
            } else if (button->Hovered) {
                color = button->HoverColor;
            }
            if (!button->Interactable) {
                color = button->NormalColor * glm::vec4(0.6f, 0.6f, 0.6f, 0.9f);
            }
            const glm::vec2 worldCenter{
                topLeft.x + size.x * 0.5f,
                height - (topLeft.y + size.y * 0.5f)};
            Renderer2D::DrawQuad(worldCenter, size, color);
        }
        for (const Entity& entity : uiEntities) {
            const auto handle = entity.GetHandle();
            if (const auto* button = registry.try_get<UIButton>(handle)) {
                glm::vec2 topLeft;
                glm::vec2 scale;
                if (!ResolveCanvasRect(scene, entity, topLeft, scale)) {
                    continue;
                }
                // 按鈕文字目前使用統一預設字型。
                const Ref<Font> font = GetFont("fonts/DejaVuSans.ttf");
                const glm::vec2 size{button->Size.x * scale.x, button->Size.y * scale.y};
                DrawCenteredText(font, button->Label, topLeft, size,
                                 button->FontSize * scale.y, button->TextColor,
                                 height);
            }
            if (const auto* text = registry.try_get<TextComponent>(handle)) {
                glm::vec2 topLeft;
                glm::vec2 scale;
                if (!ResolveCanvasRect(scene, entity, topLeft, scale)) {
                    continue;
                }
                const Ref<Font> font = GetFont(text->FontPath);
                DrawCanvasText(font, text->Text, topLeft, text->FontSize * scale.y,
                               text->Color, text->Alignment, topLeft.x, height);
            }
        }
        Renderer2D::EndScene();
    }
}

} // namespace engine
