#pragma once

#include <GL/glcorearb.h>

namespace engine::gl {

using LoadProc = void* (*)(const char* name);

// 載入 OpenGL 4.5 core 所需的函式指標。任何一個載入失敗都會回傳 false。
bool Load(LoadProc proc);

} // namespace engine::gl

// 以 X-macro 宣告所有需要的 GL 函式指標(等價於 glad 產生的程式碼)。
#define ENGINE_GL_FUNCTIONS(X)                          \
    X(PFNGLGETSTRINGPROC, glGetString)                  \
    X(PFNGLGETERRORPROC, glGetError)                    \
    X(PFNGLGETINTEGERVPROC, glGetIntegerv)              \
    X(PFNGLCLEARCOLORPROC, glClearColor)                \
    X(PFNGLCLEARPROC, glClear)                          \
    X(PFNGLVIEWPORTPROC, glViewport)                    \
    X(PFNGLENABLEPROC, glEnable)                        \
    X(PFNGLDISABLEPROC, glDisable)                      \
    X(PFNGLBLENDFUNCPROC, glBlendFunc)                  \
    X(PFNGLDEPTHFUNCPROC, glDepthFunc)                  \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays)                \
    X(PFNGLDRAWELEMENTSPROC, glDrawElements)            \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                \
    X(PFNGLBUFFERDATAPROC, glBufferData)                \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)          \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)          \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)      \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)      \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
    X(PFNGLCREATESHADERPROC, glCreateShader)            \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)            \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)          \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)              \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)    \
    X(PFNGLDELETESHADERPROC, glDeleteShader)            \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)          \
    X(PFNGLATTACHSHADERPROC, glAttachShader)            \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)              \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)            \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)  \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)          \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                  \
    X(PFNGLUNIFORM1IVPROC, glUniform1iv)                \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                  \
    X(PFNGLUNIFORM3FPROC, glUniform3f)                  \
    X(PFNGLUNIFORM4FPROC, glUniform4f)                  \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)    \
    X(PFNGLGENTEXTURESPROC, glGenTextures)              \
    X(PFNGLBINDTEXTUREPROC, glBindTexture)              \
    X(PFNGLTEXIMAGE2DPROC, glTexImage2D)                \
    X(PFNGLTEXPARAMETERIPROC, glTexParameteri)          \
    X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap)        \
    X(PFNGLDELETETEXTURESPROC, glDeleteTextures)        \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture)          \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei)              \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)      \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)      \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) \
    X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers)    \
    X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer)    \
    X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage) \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers)

#define ENGINE_DECLARE_GL_PROC(type, name) extern type engine_##name;
ENGINE_GL_FUNCTIONS(ENGINE_DECLARE_GL_PROC)
#undef ENGINE_DECLARE_GL_PROC

#define glGetString engine_glGetString
#define glGetError engine_glGetError
#define glGetIntegerv engine_glGetIntegerv
#define glClearColor engine_glClearColor
#define glClear engine_glClear
#define glViewport engine_glViewport
#define glEnable engine_glEnable
#define glDisable engine_glDisable
#define glBlendFunc engine_glBlendFunc
#define glDepthFunc engine_glDepthFunc
#define glDrawArrays engine_glDrawArrays
#define glDrawElements engine_glDrawElements
#define glGenBuffers engine_glGenBuffers
#define glBindBuffer engine_glBindBuffer
#define glBufferData engine_glBufferData
#define glBufferSubData engine_glBufferSubData
#define glDeleteBuffers engine_glDeleteBuffers
#define glGenVertexArrays engine_glGenVertexArrays
#define glBindVertexArray engine_glBindVertexArray
#define glDeleteVertexArrays engine_glDeleteVertexArrays
#define glEnableVertexAttribArray engine_glEnableVertexAttribArray
#define glDisableVertexAttribArray engine_glDisableVertexAttribArray
#define glVertexAttribPointer engine_glVertexAttribPointer
#define glCreateShader engine_glCreateShader
#define glShaderSource engine_glShaderSource
#define glCompileShader engine_glCompileShader
#define glGetShaderiv engine_glGetShaderiv
#define glGetShaderInfoLog engine_glGetShaderInfoLog
#define glDeleteShader engine_glDeleteShader
#define glCreateProgram engine_glCreateProgram
#define glAttachShader engine_glAttachShader
#define glLinkProgram engine_glLinkProgram
#define glGetProgramiv engine_glGetProgramiv
#define glGetProgramInfoLog engine_glGetProgramInfoLog
#define glUseProgram engine_glUseProgram
#define glDeleteProgram engine_glDeleteProgram
#define glGetUniformLocation engine_glGetUniformLocation
#define glUniform1i engine_glUniform1i
#define glUniform1iv engine_glUniform1iv
#define glUniform1f engine_glUniform1f
#define glUniform3f engine_glUniform3f
#define glUniform4f engine_glUniform4f
#define glUniformMatrix4fv engine_glUniformMatrix4fv
#define glGenTextures engine_glGenTextures
#define glBindTexture engine_glBindTexture
#define glTexImage2D engine_glTexImage2D
#define glTexParameteri engine_glTexParameteri
#define glGenerateMipmap engine_glGenerateMipmap
#define glDeleteTextures engine_glDeleteTextures
#define glActiveTexture engine_glActiveTexture
#define glPixelStorei engine_glPixelStorei
#define glGenFramebuffers engine_glGenFramebuffers
#define glBindFramebuffer engine_glBindFramebuffer
#define glFramebufferTexture2D engine_glFramebufferTexture2D
#define glCheckFramebufferStatus engine_glCheckFramebufferStatus
#define glDeleteFramebuffers engine_glDeleteFramebuffers
#define glGenRenderbuffers engine_glGenRenderbuffers
#define glBindRenderbuffer engine_glBindRenderbuffer
#define glRenderbufferStorage engine_glRenderbufferStorage
#define glFramebufferRenderbuffer engine_glFramebufferRenderbuffer
#define glDeleteRenderbuffers engine_glDeleteRenderbuffers
