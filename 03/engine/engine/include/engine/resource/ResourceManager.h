#pragma once

#include <engine/Types.h>
#include <engine/resource/ResourceCache.h>
#include <engine/renderer/Font.h>
#include <engine/renderer/Shader.h>
#include <engine/renderer/Texture2D.h>

#include <string>

namespace engine {

// 全域貼圖/著色器快取。Init 之後才能 Load;Shutdown 會使所有 Handle 失效。
class ResourceManager {
public:
    static void Init();
    static void Shutdown();
    static bool IsInitialized();

    static Handle<Texture2D> LoadTexture(const std::string& path);
    static Handle<Shader> LoadShader(const std::string& name);
    static Handle<Font> LoadFont(const std::string& path, float pixelHeight = 48.0f);

    static bool ReleaseTexture(Handle<Texture2D> texture);
    static bool ReleaseShader(Handle<Shader> shader);

    static ResourceCache<Texture2D>& GetTextures();
    static ResourceCache<Shader>& GetShaders();

    // 取得貼圖在快取中的原始路徑(序列化用);無效 Handle 回傳空字串。
    static std::string GetTexturePath(Handle<Texture2D> texture);

private:
    static Scope<ResourceCache<Texture2D>> s_Textures;
    static Scope<ResourceCache<Shader>> s_Shaders;
    static Scope<ResourceCache<Font>> s_Fonts;
};

} // namespace engine
