#include <renderer/opengl/GlLoader.h>

#include <engine/Log.h>

// 定義放在全域命名空間,與 GlLoader.h 的 extern 宣告一致。
#define ENGINE_DEFINE_GL_PROC(type, name) type engine_##name = nullptr;
ENGINE_GL_FUNCTIONS(ENGINE_DEFINE_GL_PROC)
#undef ENGINE_DEFINE_GL_PROC

namespace engine::gl {

bool Load(LoadProc proc) {
    if (!proc) {
        ENGINE_CORE_ERROR("GL loader is null");
        return false;
    }

    bool ok = true;

#define ENGINE_LOAD_GL_PROC(type, name)                                    \
    engine_##name = reinterpret_cast<type>(proc(#name));                   \
    if (!engine_##name) {                                                  \
        ENGINE_CORE_ERROR("Failed to load GL function {}", #name);         \
        ok = false;                                                        \
    }
    ENGINE_GL_FUNCTIONS(ENGINE_LOAD_GL_PROC)
#undef ENGINE_LOAD_GL_PROC

    return ok;
}

} // namespace engine::gl
