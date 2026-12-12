#pragma once

#include <engine/renderer/Mesh.h>

#include <string>
#include <vector>

namespace engine {

struct ModelData {
    std::vector<MeshVertex> Vertices;
    std::vector<u32> Indices;

    bool IsValid() const { return !Vertices.empty() && !Indices.empty(); }
};

// 最小 OBJ 載入器:支援 v / vt / vn / f、三角化與負索引。
// 缺少法線時會以面法線補齊。
class ModelLoader {
public:
    static ModelData LoadObj(const std::string& path);
};

} // namespace engine
