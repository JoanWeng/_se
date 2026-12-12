#pragma once

#include <engine/Types.h>
#include <engine/renderer/Texture2D.h>

#include <glm/glm.hpp>

#include <array>
#include <string>

namespace engine {

struct FontGlyph {
    glm::vec2 UV0{0.0f};
    glm::vec2 UV1{0.0f};
    glm::vec2 Size{0.0f};
    glm::vec2 Offset{0.0f};
    float Advance = 0.0f;
};

// 由 TTF 檔在執行期產生 ASCII 32..126 的字型 atlas。
class Font {
public:
    static Ref<Font> Load(const std::string& path, float pixelHeight = 48.0f);

    const FontGlyph* GetGlyph(char c) const;
    const Ref<Texture2D>& GetTexture() const { return m_Texture; }
    float GetLineHeight() const { return m_LineHeight; }
    float GetPixelHeight() const { return m_PixelHeight; }
    bool IsValid() const { return m_Texture != nullptr; }

private:
    std::array<FontGlyph, 95> m_Glyphs{};
    Ref<Texture2D> m_Texture;
    float m_LineHeight = 0.0f;
    float m_PixelHeight = 0.0f;
};

} // namespace engine
