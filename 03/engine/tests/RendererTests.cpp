#include <engine/renderer/BufferLayout.h>
#include <engine/renderer/OrthographicCamera.h>
#include <engine/renderer/PerspectiveCamera.h>

#include <glm/glm.hpp>

#include <cmath>
#include <cstdio>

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

void TestBufferLayout() {
    using namespace engine;

    Check(ShaderDataTypeSize(ShaderDataType::Float) == 4, "Float size");
    Check(ShaderDataTypeSize(ShaderDataType::Float3) == 12, "Float3 size");
    Check(ShaderDataTypeSize(ShaderDataType::Float4) == 16, "Float4 size");
    Check(ShaderDataTypeComponentCount(ShaderDataType::Float2) == 2, "Float2 components");

    BufferLayout layout{
        {ShaderDataType::Float3, "a_Position"},
        {ShaderDataType::Float2, "a_TexCoord"},
    };

    Check(layout.GetStride() == 20, "stride is 20");
    Check(layout.GetElements().size() == 2, "two elements");
    Check(layout.GetElements()[0].Offset == 0, "first offset is 0");
    Check(layout.GetElements()[1].Offset == 12, "second offset is 12");
    Check(layout.GetElements()[1].GetComponentCount() == 2, "texcoord has 2 components");
}

void TestOrthographicCamera() {
    using namespace engine;

    OrthographicCamera camera(0.0f, 1280.0f, 0.0f, 720.0f);

    glm::vec4 bottomLeft = camera.GetViewProjectionMatrix() * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    Check(Near(bottomLeft.x, -1.0f) && Near(bottomLeft.y, -1.0f), "ortho bottom-left -> (-1,-1)");

    glm::vec4 topRight = camera.GetViewProjectionMatrix() * glm::vec4(1280.0f, 720.0f, 0.0f, 1.0f);
    Check(Near(topRight.x, 1.0f) && Near(topRight.y, 1.0f), "ortho top-right -> (1,1)");

    camera.SetZoom(2.0f);
    glm::vec4 zoomedCenter =
        camera.GetViewProjectionMatrix() * glm::vec4(320.0f, 180.0f, 0.0f, 1.0f);
    Check(Near(zoomedCenter.x, 0.0f) && Near(zoomedCenter.y, 0.0f), "zoom centers visible area");

    camera.SetZoom(1.0f);
    camera.SetPosition({100.0f, 50.0f, 0.0f});

    glm::vec4 viewCenter = camera.GetViewMatrix() * glm::vec4(100.0f, 50.0f, 0.0f, 1.0f);
    Check(Near(viewCenter.x, 0.0f) && Near(viewCenter.y, 0.0f), "camera position moves view");

    OrthographicCamera centered(-640.0f, 640.0f, -360.0f, 360.0f);
    centered.SetPosition({100.0f, 50.0f, 0.0f});
    glm::vec4 ndcCenter =
        centered.GetViewProjectionMatrix() * glm::vec4(100.0f, 50.0f, 0.0f, 1.0f);
    Check(Near(ndcCenter.x, 0.0f) && Near(ndcCenter.y, 0.0f), "camera target maps to screen center");
}

void TestPerspectiveCamera() {
    using namespace engine;

    constexpr float kAspect = 16.0f / 9.0f;
    PerspectiveCamera camera(60.0f, kAspect, 0.1f, 100.0f);
    camera.SetPosition({0.0f, 0.0f, 5.0f});
    camera.LookAt({0.0f, 0.0f, 0.0f});

    const glm::vec4 center =
        camera.GetViewProjectionMatrix() * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    Check(Near(center.x, 0.0f) && Near(center.y, 0.0f), "perspective target at center");
    Check(center.w > 0.0f, "perspective target in front of camera");

    const float distance = 5.0f;
    const float halfHeight = std::tan(glm::radians(30.0f)) * distance;
    const float halfWidth = halfHeight * kAspect;
    const glm::vec4 right =
        camera.GetViewProjectionMatrix() * glm::vec4(halfWidth, 0.0f, 0.0f, 1.0f);
    Check(Near(right.x / right.w, 1.0f), "perspective aspect maps right edge to 1");

    const glm::vec4 top =
        camera.GetViewProjectionMatrix() * glm::vec4(0.0f, halfHeight, 0.0f, 1.0f);
    Check(Near(top.y / top.w, 1.0f), "perspective fov maps top edge to 1");
}

} // namespace

int main() {
    TestBufferLayout();
    TestOrthographicCamera();
    TestPerspectiveCamera();

    if (g_Failures == 0) {
        std::printf("RendererTests: all passed\n");
        return 0;
    }

    std::printf("RendererTests: %d failure(s)\n", g_Failures);
    return 1;
}
