#include <renderer/opengl/OpenGLMesh.h>

#include <array>

namespace engine {

namespace {

struct CubeFace {
    glm::vec3 Normal;
    glm::vec3 Corners[4];
};

// 每個面使用獨立頂點,讓法線保持平整。
constexpr CubeFace kFaces[] = {
    {{0.0f, 0.0f, 1.0f}, {{-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}}},
    {{0.0f, 0.0f, -1.0f}, {{0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}}},
    {{1.0f, 0.0f, 0.0f}, {{0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}}},
    {{-1.0f, 0.0f, 0.0f}, {{-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, -0.5f}}},
    {{0.0f, 1.0f, 0.0f}, {{-0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}}},
    {{0.0f, -1.0f, 0.0f}, {{-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, 0.5f}, {-0.5f, -0.5f, 0.5f}}},
};

} // namespace

OpenGLMesh::OpenGLMesh(const void* vertices, u32 vertexCount, const u32* indices,
                       u32 indexCount)
    : m_VertexCount(vertexCount), m_IndexCount(indexCount) {
    m_VertexArray = VertexArray::Create();

    m_VertexBuffer =
        VertexBuffer::Create(vertices, vertexCount * static_cast<u32>(sizeof(MeshVertex)));
    m_VertexBuffer->SetLayout({
        {ShaderDataType::Float3, "a_Position"},
        {ShaderDataType::Float3, "a_Normal"},
        {ShaderDataType::Float2, "a_TexCoord"},
    });
    m_VertexArray->AddVertexBuffer(m_VertexBuffer);

    m_IndexBuffer = IndexBuffer::Create(indices, indexCount);
    m_VertexArray->SetIndexBuffer(m_IndexBuffer);
}

void OpenGLMesh::Bind() const {
    m_VertexArray->Bind();
}

Ref<Mesh> Mesh::Create(const std::vector<MeshVertex>& vertices,
                       const std::vector<u32>& indices) {
    if (vertices.empty() || indices.empty()) {
        return nullptr;
    }

    return MakeRef<OpenGLMesh>(vertices.data(), static_cast<u32>(vertices.size()),
                               indices.data(), static_cast<u32>(indices.size()));
}

Ref<Mesh> Mesh::CreateCube(float size) {
    constexpr u32 kFaceCount = 6;
    std::array<MeshVertex, kFaceCount * 4> vertices{};
    std::array<u32, kFaceCount * 6> indices{};

    for (u32 face = 0; face < kFaceCount; ++face) {
        const CubeFace& source = kFaces[face];
        for (u32 corner = 0; corner < 4; ++corner) {
            MeshVertex& vertex = vertices[face * 4 + corner];
            vertex.Position = source.Corners[corner] * size;
            vertex.Normal = source.Normal;
            vertex.TexCoord = {
                corner == 1 || corner == 2 ? 1.0f : 0.0f,
                corner >= 2 ? 1.0f : 0.0f,
            };
        }

        const u32 base = face * 4;
        u32* out = &indices[face * 6];
        out[0] = base + 0;
        out[1] = base + 1;
        out[2] = base + 2;
        out[3] = base + 2;
        out[4] = base + 3;
        out[5] = base + 0;
    }

    return MakeRef<OpenGLMesh>(vertices.data(), static_cast<u32>(vertices.size()),
                               indices.data(), static_cast<u32>(indices.size()));
}

} // namespace engine
