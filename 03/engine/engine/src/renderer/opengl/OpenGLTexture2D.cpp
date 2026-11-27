#include <renderer/opengl/OpenGLTexture2D.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <renderer/opengl/GlLoader.h>

#include <stb_image.h>

namespace engine {

OpenGLTexture2D::OpenGLTexture2D(u32 width, u32 height, const void* data)
    : m_Width(width), m_Height(height) {
    glGenTextures(1, &m_RendererID);
    glBindTexture(GL_TEXTURE_2D, m_RendererID);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                 static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, data);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

OpenGLTexture2D::~OpenGLTexture2D() {
    glDeleteTextures(1, &m_RendererID);
}

void OpenGLTexture2D::Bind(u32 slot) const {
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, m_RendererID);
}

void OpenGLTexture2D::SetData(const void* data) {
    glBindTexture(GL_TEXTURE_2D, m_RendererID);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                 static_cast<GLsizei>(m_Width), static_cast<GLsizei>(m_Height), 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, data);
}

Ref<Texture2D> Texture2D::Create(const std::string& path) {
    const std::vector<u8> fileData = FileSystem::ReadBinaryFile(path);
    if (fileData.empty()) {
        ENGINE_CORE_ERROR("Failed to read texture file '{}'", path);
        return Create(1, 1, nullptr);
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_set_flip_vertically_on_load(1);
    stbi_uc* pixels = stbi_load_from_memory(fileData.data(),
                                            static_cast<int>(fileData.size()),
                                            &width, &height, &channels, 4);
    if (!pixels) {
        ENGINE_CORE_ERROR("Failed to decode texture '{}': {}", path, stbi_failure_reason());
        return Create(1, 1, nullptr);
    }

    auto texture = MakeRef<OpenGLTexture2D>(static_cast<u32>(width),
                                            static_cast<u32>(height),
                                            pixels);
    stbi_image_free(pixels);

    ENGINE_CORE_TRACE("Texture loaded: {} ({}x{}, {} channels)", path, width, height, channels);
    return texture;
}

Ref<Texture2D> Texture2D::Create(u32 width, u32 height, const void* data) {
    return MakeRef<OpenGLTexture2D>(width, height, data);
}

} // namespace engine
