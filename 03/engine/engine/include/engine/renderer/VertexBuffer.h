#pragma once

#include <engine/Types.h>
#include <engine/renderer/BufferLayout.h>

namespace engine {

class VertexBuffer {
public:
    virtual ~VertexBuffer() = default;

    virtual void Bind() const = 0;
    virtual void Unbind() const = 0;
    virtual void SetData(const void* data, u32 size) = 0;

    virtual const BufferLayout& GetLayout() const = 0;
    virtual void SetLayout(const BufferLayout& layout) = 0;

    static Ref<VertexBuffer> Create(u32 size);
    static Ref<VertexBuffer> Create(const void* data, u32 size);
};

} // namespace engine
