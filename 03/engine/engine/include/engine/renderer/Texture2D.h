#pragma once

#include <engine/Types.h>

#include <string>

namespace engine {

class Texture2D {
public:
    virtual ~Texture2D() = default;

    virtual u32 GetWidth() const = 0;
    virtual u32 GetHeight() const = 0;

    virtual void Bind(u32 slot = 0) const = 0;
    virtual void SetData(const void* data) = 0;
    // 供 ImGui 縮圖等外部預覽使用;非 OpenGL 後端回傳 0。
    virtual u32 GetRendererID() const { return 0; }

    // 讀取 assets 下的圖片(png/jpg/bmp),一律轉成 RGBA8。
    static Ref<Texture2D> Create(const std::string& path);
    static Ref<Texture2D> Create(u32 width, u32 height, const void* data = nullptr);
};

} // namespace engine
