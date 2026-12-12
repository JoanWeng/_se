#include <engine/renderer/Font.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>

#include <stb_truetype.h>

#include <algorithm>
#include <vector>

namespace engine {

namespace {

constexpr int kFirstChar = 32;
constexpr int kLastChar = 126;
constexpr int kAtlasWidth = 512;
constexpr int kAtlasHeight = 512;

} // namespace

Ref<Font> Font::Load(const std::string& path, float pixelHeight) {
    const std::vector<u8> fontData = FileSystem::ReadBinaryFile(path);
    if (fontData.empty()) {
        ENGINE_CORE_ERROR("Failed to read font '{}'", path);
        return nullptr;
    }

    stbtt_fontinfo info{};
    if (!stbtt_InitFont(&info, fontData.data(),
                        stbtt_GetFontOffsetForIndex(fontData.data(), 0))) {
        ENGINE_CORE_ERROR("Failed to parse font '{}'", path);
        return nullptr;
    }

    const float scale = stbtt_ScaleForPixelHeight(&info, pixelHeight);
    int ascent = 0;
    int descent = 0;
    int lineGap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);

    std::vector<unsigned char> atlas(kAtlasWidth * kAtlasHeight, 0);
    std::array<stbtt_packedchar, 95> packed{};

    stbtt_pack_context packContext{};
    if (!stbtt_PackBegin(&packContext, atlas.data(), kAtlasWidth, kAtlasHeight, 0, 1,
                         nullptr)) {
        ENGINE_CORE_ERROR("Failed to create font atlas for '{}'", path);
        return nullptr;
    }

    stbtt_PackSetOversampling(&packContext, 1, 1);
    stbtt_PackFontRange(&packContext, fontData.data(), 0, pixelHeight, kFirstChar,
                        kLastChar - kFirstChar + 1, packed.data());
    stbtt_PackEnd(&packContext);

    std::vector<u8> rgba(static_cast<std::size_t>(kAtlasWidth * kAtlasHeight * 4));
    for (std::size_t i = 0; i < atlas.size(); ++i) {
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = atlas[i];
    }

    auto font = MakeRef<Font>();
    font->m_Texture =
        Texture2D::Create(kAtlasWidth, kAtlasHeight, rgba.data());
    font->m_PixelHeight = pixelHeight;
    font->m_LineHeight =
        static_cast<float>(ascent - descent + lineGap) * scale;

    for (int i = 0; i < kLastChar - kFirstChar + 1; ++i) {
        const stbtt_packedchar& glyph = packed[static_cast<std::size_t>(i)];
        FontGlyph& out = font->m_Glyphs[static_cast<std::size_t>(i)];

        // atlas 由 stb_truetype 以左上為原點產生;OpenGL 取樣 (0,0) 在左下,
        // 因此把較低的 atlas 列對到 v 較小的一側。
        out.UV0 = {glyph.x0 / static_cast<float>(kAtlasWidth),
                   glyph.y1 / static_cast<float>(kAtlasHeight)};
        out.UV1 = {glyph.x1 / static_cast<float>(kAtlasWidth),
                   glyph.y0 / static_cast<float>(kAtlasHeight)};
        out.Size = {glyph.x1 - glyph.x0, glyph.y1 - glyph.y0};
        out.Offset = {glyph.xoff, glyph.yoff};
        out.Advance = glyph.xadvance;
    }

    ENGINE_CORE_INFO("Font loaded: {} ({}px, line height {:.1f})", path,
                     static_cast<int>(pixelHeight), font->m_LineHeight);
    return font;
}

const FontGlyph* Font::GetGlyph(char c) const {
    const int index = static_cast<unsigned char>(c);
    if (index < kFirstChar || index > kLastChar) {
        return nullptr;
    }
    return &m_Glyphs[static_cast<std::size_t>(index - kFirstChar)];
}

} // namespace engine
