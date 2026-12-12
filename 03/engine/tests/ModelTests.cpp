#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/renderer/ModelLoader.h>

#include <cmath>
#include <cstdio>
#include <filesystem>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

bool Near(float a, float b, float epsilon = 1e-4f) {
    return std::fabs(a - b) <= epsilon;
}

const char* kObjPath = "model-test.obj";

const char* kQuadWithUv = R"(
v 0 0 0
v 1 0 0
v 1 1 0
v 0 1 0
vt 0 0
vt 1 0
vt 1 1
vt 0 1
f 1/1 2/2 3/3 4/4
)";

const char* kTriangleNegative = R"(
v 0 0 0
v 1 0 0
v 0 1 0
vn 0 0 1
f -3//1 -2//1 -1//1
)";

} // namespace

int main() {
    using namespace engine;

    Log::Init();

    Check(FileSystem::WriteTextFile(kObjPath, kQuadWithUv), "quad obj written");

    ModelData quad = ModelLoader::LoadObj(kObjPath);
    Check(quad.IsValid(), "quad loads");
    Check(quad.Vertices.size() == 4, "quad has 4 unique vertices");
    Check(quad.Indices.size() == 6, "quad triangulates to 6 indices");

    bool normalsValid = true;
    for (const MeshVertex& vertex : quad.Vertices) {
        normalsValid = normalsValid && Near(glm::length(vertex.Normal), 1.0f) &&
                       Near(vertex.Normal.z, 1.0f);
    }
    Check(normalsValid, "missing normals are generated");
    Check(Near(quad.Vertices[2].TexCoord.x, 1.0f) &&
              Near(quad.Vertices[2].TexCoord.y, 1.0f),
          "uv coordinates preserved");

    Check(FileSystem::WriteTextFile(kObjPath, kTriangleNegative),
          "negative obj written");
    ModelData triangle = ModelLoader::LoadObj(kObjPath);
    Check(triangle.IsValid(), "negative indices load");
    Check(triangle.Vertices.size() == 3 && triangle.Indices.size() == 3,
          "negative indices resolve");
    Check(Near(triangle.Vertices[0].Normal.z, 1.0f), "supplied normal preserved");

    ModelData missing = ModelLoader::LoadObj("does-not-exist.obj");
    Check(!missing.IsValid(), "missing obj returns invalid data");

    std::error_code ec;
    std::filesystem::remove(kObjPath, ec);

    if (g_Failures == 0) {
        std::printf("ModelTests: all passed\n");
        return 0;
    }

    std::printf("ModelTests: %d failure(s)\n", g_Failures);
    return 1;
}
