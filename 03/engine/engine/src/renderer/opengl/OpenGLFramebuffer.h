#pragma once

#include <engine/renderer/Framebuffer.h>

namespace engine {

class OpenGLFramebuffer final : public Framebuffer {
public:
    explicit OpenGLFramebuffer(const FramebufferSpecification& spec);
    ~OpenGLFramebuffer() override;

    void Bind() override;
    void Unbind() override;
    void Resize(u32 width, u32 height) override;

    u32 GetColorAttachmentID() const override { return m_ColorAttachment; }
    const FramebufferSpecification& GetSpecification() const override { return m_Specification; }

private:
    void Invalidate();
    void Destroy();

    FramebufferSpecification m_Specification;
    u32 m_Framebuffer = 0;
    u32 m_ColorAttachment = 0;
    u32 m_DepthAttachment = 0;
};

} // namespace engine
