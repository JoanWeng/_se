#pragma once

#include <engine/renderer/Texture2D.h>

namespace engine {

class OpenGLTexture2D : public Texture2D {
public:
    OpenGLTexture2D(u32 width, u32 height, const void* data);
    ~OpenGLTexture2D() override;

    u32 GetWidth() const override { return m_Width; }
    u32 GetHeight() const override { return m_Height; }

    void Bind(u32 slot = 0) const override;
    void SetData(const void* data) override;
    u32 GetRendererID() const override { return m_RendererID; }

private:
    u32 m_RendererID = 0;
    u32 m_Width = 0;
    u32 m_Height = 0;
};

} // namespace engine
