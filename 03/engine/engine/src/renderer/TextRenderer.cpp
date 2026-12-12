#include <engine/renderer/TextRenderer.h>

#include <engine/renderer/Renderer2D.h>

#include <glm/gtc/matrix_transform.hpp>

namespace engine {

void TextRenderer::DrawString(const Ref<Font>& font, const std::string& text,
                              const glm::vec2& position, float scale,
                              const glm::vec4& color) {
    if (!font || !font->IsValid() || scale == 0.0f) {
        return;
    }

    float penX = position.x;
    float penY = position.y;

    for (const char c : text) {
        if (c == '\n') {
            penX = position.x;
            penY -= font->GetLineHeight() * scale;
            continue;
        }

        const FontGlyph* glyph = font->GetGlyph(c);
        if (!glyph) {
            continue;
        }

        if (glyph->Size.x > 0.0f && glyph->Size.y > 0.0f) {
            const glm::vec2 center{
                penX + (glyph->Offset.x + glyph->Size.x * 0.5f) * scale,
                penY - (glyph->Offset.y + glyph->Size.y * 0.5f) * scale};
            const glm::vec2 size = glyph->Size * scale;

            const glm::mat4 transform =
                glm::translate(glm::mat4(1.0f), glm::vec3(center, 0.0f)) *
                glm::scale(glm::mat4(1.0f), glm::vec3(size, 1.0f));

            Renderer2D::DrawQuad(transform, font->GetTexture(), glyph->UV0,
                                 glyph->UV1, color);
        }

        penX += glyph->Advance * scale;
    }
}

float TextRenderer::MeasureWidth(const Ref<Font>& font, const std::string& text,
                                 float scale) {
    if (!font || !font->IsValid()) {
        return 0.0f;
    }

    float width = 0.0f;
    for (const char c : text) {
        if (c == '\n') {
            continue;
        }
        if (const FontGlyph* glyph = font->GetGlyph(c)) {
            width += glyph->Advance * scale;
        }
    }
    return width;
}

} // namespace engine
