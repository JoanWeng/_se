#pragma once

#include <engine/scene/Entity.h>

#include <glm/glm.hpp>

namespace engine {

class Scene;
class OrthographicCamera;

// 滑鼠在 Canvas/視口上的正規化位置(0..1),避免不同 Canvas 解析度差異。
struct UIInputState {
    glm::vec2 Pointer{0.0f, 0.0f};
    bool PointerDown = false;
    bool PointerPressed = false;
    bool PointerReleased = false;
};

// M29 HUD/UI:更新 Canvas 內按鈕互動狀態,並繪製世界文字與 Canvas UI。
class UISystem {
public:
    // 更新所有 Canvas 子孫的 UIButton(Hovered/Pressed/Clicked/ClickCount)。
    static void Update(Scene& scene, const UIInputState& input);

    // 重設執行期互動狀態(停止 Play 或重新載入場景後呼叫)。
    static void ResetRuntimeState(Scene& scene);

    // 繪製不屬於任何 Canvas 的世界空間 TextComponent。
    static void RenderWorldText(Scene& scene, const OrthographicCamera& camera);

    // 以每個 Canvas 的參考解析度繪製 UIRect/UIButton/TextComponent。
    static void RenderCanvases(Scene& scene);

    // 將 Entity 的 UI 版面(左上角 + 縮放)轉成 Canvas 參考像素;不在 Canvas 下回傳 false。
    static bool ResolveCanvasRect(Scene& scene, Entity entity,
                                  glm::vec2& outTopLeft, glm::vec2& outScale,
                                  Entity* outCanvas = nullptr);
};

} // namespace engine
