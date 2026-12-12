#pragma once

#include <engine/Types.h>

namespace engine {

struct FramebufferSpecification {
    u32 Width = 1;
    u32 Height = 1;
};

// 離屏渲染目標:一個顏色貼圖 + 一個深度/模板 renderbuffer。
class Framebuffer {
public:
    virtual ~Framebuffer() = default;

    // Bind 會同時設定 viewport 為 framebuffer 尺寸。
    virtual void Bind() = 0;
    virtual void Unbind() = 0;
    virtual void Resize(u32 width, u32 height) = 0;

    virtual u32 GetColorAttachmentID() const = 0;
    virtual const FramebufferSpecification& GetSpecification() const = 0;

    static Ref<Framebuffer> Create(const FramebufferSpecification& spec);
};

} // namespace engine
