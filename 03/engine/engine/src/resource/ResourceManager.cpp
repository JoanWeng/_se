#include <engine/resource/ResourceManager.h>

#include <engine/Assert.h>

namespace engine {

Scope<ResourceCache<Texture2D>> ResourceManager::s_Textures;
Scope<ResourceCache<Shader>> ResourceManager::s_Shaders;

void ResourceManager::Init() {
    if (s_Textures) {
        return;
    }

    s_Textures = MakeScope<ResourceCache<Texture2D>>(
        [](const std::string& path) { return Texture2D::Create(path); });
    s_Shaders = MakeScope<ResourceCache<Shader>>(
        [](const std::string& name) { return Shader::Create(name); });
}

void ResourceManager::Shutdown() {
    if (s_Textures) {
        s_Textures->Clear();
    }
    if (s_Shaders) {
        s_Shaders->Clear();
    }

    s_Textures.reset();
    s_Shaders.reset();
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
