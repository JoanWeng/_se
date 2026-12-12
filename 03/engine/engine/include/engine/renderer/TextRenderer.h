#pragma once

#include <engine/Types.h>
#include <engine/renderer/Font.h>

#include <glm/glm.hpp>

#include <string>

namespace engine {

// 使用 Renderer2D 繪製字型 atlas 文字;position 為 baseline 左端(世界座標)。
class TextRenderer {
public:
    static void DrawString(const Ref<Font>& font, const std::string& text,
                           const glm::vec2& position, float scale,
                           const glm::vec4& color = glm::vec4(1.0f));

    // 回傳單行文字的寬度(世界單位)。
    static float MeasureWidth(const Ref<Font>& font, const std::string& text,
                              float scale);
};

} // namespace engine
