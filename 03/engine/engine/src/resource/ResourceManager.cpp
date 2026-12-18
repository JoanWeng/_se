#include <engine/resource/ResourceManager.h>

#include <engine/Assert.h>

#include <string>

namespace engine {

Scope<ResourceCache<Texture2D>> ResourceManager::s_Textures;
Scope<ResourceCache<Shader>> ResourceManager::s_Shaders;
Scope<ResourceCache<Font>> ResourceManager::s_Fonts;

void ResourceManager::Init() {
    if (s_Textures) {
        return;
    }

    s_Textures = MakeScope<ResourceCache<Texture2D>>(
        [](const std::string& path) { return Texture2D::Create(path); });
    s_Shaders = MakeScope<ResourceCache<Shader>>(
        [](const std::string& name) { return Shader::Create(name); });
    s_Fonts = MakeScope<ResourceCache<Font>>([](const std::string& key) {
        const std::size_t separator = key.find('#');
        if (separator == std::string::npos) {
            return Font::Load(key);
        }
        const std::string path = key.substr(0, separator);
        const float height = std::stof(key.substr(separator + 1));
        return Font::Load(path, height);
    });
}

void ResourceManager::Shutdown() {
    if (s_Textures) {
        s_Textures->Clear();
    }
    if (s_Shaders) {
        s_Shaders->Clear();
    }
    if (s_Fonts) {
        s_Fonts->Clear();
    }

    s_Textures.reset();
    s_Shaders.reset();
    s_Fonts.reset();
}

bool ResourceManager::IsInitialized() {
    return s_Textures != nullptr;
}

Handle<Texture2D> ResourceManager::LoadTexture(const std::string& path) {
    ENGINE_ASSERT(s_Textures, "ResourceManager::Init() must be called before LoadTexture");
    if (!s_Textures) {
        return {};
    }
    return s_Textures->Load(path);
}

Handle<Shader> ResourceManager::LoadShader(const std::string& name) {
    ENGINE_ASSERT(s_Shaders, "ResourceManager::Init() must be called before LoadShader");
    if (!s_Shaders) {
        return {};
    }
    return s_Shaders->Load(name);
}

Handle<Font> ResourceManager::LoadFont(const std::string& path, float pixelHeight) {
    ENGINE_ASSERT(s_Fonts, "ResourceManager::Init() must be called before LoadFont");
    if (!s_Fonts) {
        return {};
    }
    const std::string key = path + "#" + std::to_string(pixelHeight);
    return s_Fonts->Load(key);
}

bool ResourceManager::ReleaseTexture(Handle<Texture2D> texture) {
    return s_Textures ? s_Textures->Release(texture) : false;
}

bool ResourceManager::ReleaseShader(Handle<Shader> shader) {
    return s_Shaders ? s_Shaders->Release(shader) : false;
}

ResourceCache<Texture2D>& ResourceManager::GetTextures() {
    ENGINE_ASSERT(s_Textures, "ResourceManager is not initialized");
    return *s_Textures;
}

ResourceCache<Shader>& ResourceManager::GetShaders() {
    ENGINE_ASSERT(s_Shaders, "ResourceManager is not initialized");
    return *s_Shaders;
}

std::string ResourceManager::GetTexturePath(Handle<Texture2D> texture) {
    if (!s_Textures) {
        return {};
    }
    return s_Textures->GetKey(texture);
}

} // namespace engine
