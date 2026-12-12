#include <engine/renderer/ModelLoader.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>

#include <glm/glm.hpp>

#include <sstream>
#include <string>
#include <unordered_map>

namespace engine {

namespace {

int ResolveIndex(int index, std::size_t count) {
    if (index > 0) {
        return index - 1;
    }
    if (index < 0) {
        return static_cast<int>(count) + index;
    }
    return -1;
}

} // namespace

ModelData ModelLoader::LoadObj(const std::string& path) {
    const std::string source = FileSystem::ReadTextFile(path);
    if (source.empty()) {
        return {};
    }

    std::vector<glm::vec3> positions;
    std::vector<glm::vec2> texCoords;
    std::vector<glm::vec3> normals;

    ModelData result;
    std::unordered_map<std::string, u32> uniqueVertices;
    std::vector<bool> hasNormal;

    struct FaceVertex {
        int Position = -1;
        int TexCoord = -1;
        int Normal = -1;
    };

    std::istringstream stream(source);
    std::string line;
    while (std::getline(stream, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }

        std::istringstream lineStream(line);
        std::string prefix;
        lineStream >> prefix;

        if (prefix == "v") {
            glm::vec3 position{0.0f};
            lineStream >> position.x >> position.y >> position.z;
            positions.push_back(position);
        } else if (prefix == "vt") {
            glm::vec2 uv{0.0f};
            lineStream >> uv.x >> uv.y;
            texCoords.push_back(uv);
        } else if (prefix == "vn") {
            glm::vec3 normal{0.0f};
            lineStream >> normal.x >> normal.y >> normal.z;
            normals.push_back(normal);
        } else if (prefix == "f") {
            std::vector<FaceVertex> face;
            std::string token;
            while (lineStream >> token) {
                std::istringstream tokenStream(token);
                std::string part;
                FaceVertex vertex;

                if (std::getline(tokenStream, part, '/')) {
                    vertex.Position = ResolveIndex(std::stoi(part), positions.size());
                }
                if (std::getline(tokenStream, part, '/') && !part.empty()) {
                    vertex.TexCoord = ResolveIndex(std::stoi(part), texCoords.size());
                }
                if (std::getline(tokenStream, part, '/') && !part.empty()) {
                    vertex.Normal = ResolveIndex(std::stoi(part), normals.size());
                }

                if (vertex.Position < 0 ||
                    static_cast<std::size_t>(vertex.Position) >= positions.size()) {
                    face.clear();
                    break;
                }
                face.push_back(vertex);
            }

            if (face.size() < 3) {
                continue;
            }

            for (std::size_t i = 1; i + 1 < face.size(); ++i) {
                const FaceVertex triangle[3] = {face[0], face[i], face[i + 1]};
                for (const FaceVertex& source : triangle) {
                    const std::string key =
                        std::to_string(source.Position) + "/" +
                        std::to_string(source.TexCoord) + "/" +
                        std::to_string(source.Normal);

                    const auto found = uniqueVertices.find(key);
                    if (found != uniqueVertices.end()) {
                        result.Indices.push_back(found->second);
                        continue;
                    }

                    MeshVertex vertex;
                    vertex.Position = positions[static_cast<std::size_t>(source.Position)];
                    if (source.TexCoord >= 0 &&
                        static_cast<std::size_t>(source.TexCoord) < texCoords.size()) {
                        vertex.TexCoord = texCoords[static_cast<std::size_t>(source.TexCoord)];
                    }
                    const bool vertexHasNormal =
                        source.Normal >= 0 &&
                        static_cast<std::size_t>(source.Normal) < normals.size();
                    if (vertexHasNormal) {
                        vertex.Normal = normals[static_cast<std::size_t>(source.Normal)];
                    } else {
                        vertex.Normal = glm::vec3(0.0f);
                    }

                    const u32 index = static_cast<u32>(result.Vertices.size());
                    result.Vertices.push_back(vertex);
                    hasNormal.push_back(vertexHasNormal);
                    uniqueVertices.emplace(key, index);
                    result.Indices.push_back(index);
                }
            }
        }
    }

    if (result.Vertices.empty()) {
        ENGINE_CORE_ERROR("OBJ '{}' contains no faces", path);
        return {};
    }

    // 以面法線補齊缺少的 normal。
    for (std::size_t i = 0; i + 2 < result.Indices.size(); i += 3) {
        const u32 a = result.Indices[i];
        const u32 b = result.Indices[i + 1];
        const u32 c = result.Indices[i + 2];

        const glm::vec3 normal = glm::cross(
            result.Vertices[b].Position - result.Vertices[a].Position,
            result.Vertices[c].Position - result.Vertices[a].Position);

        for (const u32 index : {a, b, c}) {
            if (!hasNormal[index]) {
                result.Vertices[index].Normal += normal;
            }
        }
    }

    for (std::size_t i = 0; i < result.Vertices.size(); ++i) {
        if (!hasNormal[i]) {
            const float length = glm::length(result.Vertices[i].Normal);
            if (length > 0.00001f) {
                result.Vertices[i].Normal /= length;
            } else {
                result.Vertices[i].Normal = {0.0f, 1.0f, 0.0f};
            }
        }
    }

    ENGINE_CORE_INFO("OBJ loaded: {} ({} vertices, {} indices)", path,
                     result.Vertices.size(), result.Indices.size());
    return result;
}

} // namespace engine
