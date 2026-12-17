#include <engine/editor/Gizmo.h>
#include <engine/renderer/CameraController.h>
#include <engine/renderer/OrthographicCamera.h>

#include <glm/gtc/matrix_transform.hpp>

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

bool NearVec(const glm::vec2& value, const glm::vec2& expected, float epsilon = 1e-4f) {
    return Near(value.x, expected.x, epsilon) && Near(value.y, expected.y, epsilon);
}

void TestSnap() {
    using namespace engine;

    Check(Near(Gizmo::SnapValue(0.26f, 0.1f), 0.3f), "snap value rounds to nearest step");
    Check(Near(Gizmo::SnapValue(-0.24f, 0.1f), -0.2f), "snap value works for negatives");
    Check(Near(Gizmo::SnapValue(1.2f, 0.0f), 1.2f), "zero step leaves value unchanged");
    Check(NearVec(Gizmo::SnapVector({0.14f, -0.16f}, 0.1f), {0.1f, -0.2f}),
          "snap vector rounds both axes");
}

void TestHitTest() {
    using namespace engine;

    GizmoHandle handle = GizmoHandle::None;
    Check(Gizmo::HitTest(GizmoMode::Translate, {0.0f, 0.0f}, 0.5f, {0.25f, 0.01f}, handle) &&
              handle == GizmoHandle::X,
          "translate hits X axis");
    Check(Gizmo::HitTest(GizmoMode::Translate, {0.0f, 0.0f}, 0.5f, {0.01f, 0.30f}, handle) &&
              handle == GizmoHandle::Y,
          "translate hits Y axis");
    Check(!Gizmo::HitTest(GizmoMode::Translate, {0.0f, 0.0f}, 0.5f, {0.25f, 0.25f}, handle),
          "translate misses away from axes");

    Check(Gizmo::HitTest(GizmoMode::Rotate, {0.0f, 0.0f}, 0.5f, {0.5f, 0.0f}, handle) &&
              handle == GizmoHandle::Ring,
          "rotate hits ring");
    Check(!Gizmo::HitTest(GizmoMode::Rotate, {0.0f, 0.0f}, 0.5f, {0.1f, 0.0f}, handle),
          "rotate misses inside ring");

    Check(Gizmo::HitTest(GizmoMode::Scale, {1.0f, 1.0f}, 0.5f, {1.02f, 1.01f}, handle) &&
              handle == GizmoHandle::Uniform,
          "scale hits center uniform handle");
    Check(Gizmo::HitTest(GizmoMode::Scale, {0.0f, 0.0f}, 0.5f, {0.0f, 0.48f}, handle) &&
              handle == GizmoHandle::Y,
          "scale hits Y handle");
}

void TestTranslateDrag() {
    using namespace engine;

    Transform transform;
    transform.Position = {1.0f, 2.0f, 0.5f};
    GizmoSettings settings;
    settings.Mode = GizmoMode::Translate;

    GizmoDragState drag;
    Check(Gizmo::BeginDrag(drag, transform, settings, {1.0f, 2.0f}, 0.5f, {1.3f, 2.0f}),
          "begin translate drag on X handle");
    Check(drag.Handle == GizmoHandle::X, "drag handle is X");

    const glm::mat4 world = glm::translate(glm::mat4(1.0f), transform.Position);
    Gizmo::UpdateDrag(drag, transform, settings, glm::mat4(1.0f), world, {1.3f, 2.25f});
    Check(NearVec(glm::vec2(transform.Position), {1.0f, 2.25f}),
          "translate applies world delta without snap");
    Check(Near(transform.Position.z, 0.5f), "translate preserves z");

    settings.Snap = true;
    Gizmo::UpdateDrag(drag, transform, settings, glm::mat4(1.0f), world, {1.34f, 2.36f});
    Check(NearVec(glm::vec2(transform.Position), {1.0f, 2.4f}),
          "translate snaps position when snap enabled");

    // 父節點位移 + 旋轉 90 度:X 世界位移轉為本地 Y 位移。
    transform.Position = {0.0f, 0.0f, 0.0f};
    Gizmo::BeginDrag(drag, transform, GizmoSettings{.Mode = GizmoMode::Translate},
                     {0.0f, 0.0f}, 0.5f, {0.2f, 0.0f});
    const glm::mat4 parent =
        glm::translate(glm::mat4(1.0f), {2.0f, 0.0f, 0.0f}) *
        glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), {0.0f, 0.0f, 1.0f});
    Gizmo::UpdateDrag(drag, transform, GizmoSettings{.Mode = GizmoMode::Translate}, parent,
                      parent, {0.2f, 1.0f});
    Check(NearVec(glm::vec2(transform.Position), {1.0f, 0.0f}),
          "translate converts world delta into parent-local delta");
}

void TestRotateDrag() {
    using namespace engine;

    Transform transform;
    GizmoSettings settings;
    settings.Mode = GizmoMode::Rotate;

    GizmoDragState drag;
    Check(Gizmo::BeginDrag(drag, transform, settings, {0.0f, 0.0f}, 1.0f, {1.0f, 0.0f}),
          "begin rotate drag on ring");
    Gizmo::UpdateDrag(drag, transform, settings, glm::mat4(1.0f), glm::mat4(1.0f),
                      {0.0f, 1.0f});
    Check(Near(transform.Rotation, glm::radians(90.0f)), "rotate by 90 degrees");

    settings.Snap = true;
    Gizmo::UpdateDrag(drag, transform, settings, glm::mat4(1.0f), glm::mat4(1.0f),
                      {0.0f, 1.0f});
    Check(Near(transform.Rotation, glm::radians(90.0f)), "rotate snapped stays 90");
    Gizmo::UpdateDrag(drag, transform, settings, glm::mat4(1.0f), glm::mat4(1.0f),
                      {1.0f, 0.25f});
    Check(Near(glm::degrees(transform.Rotation), 15.0f), "rotate snaps to 15 degree steps");
}

void TestScaleDrag() {
    using namespace engine;

    Transform transform;
    transform.Scale = {1.0f, 2.0f};
    GizmoSettings settings;
    settings.Mode = GizmoMode::Scale;

    GizmoDragState drag;
    Check(Gizmo::BeginDrag(drag, transform, settings, {0.0f, 0.0f}, 0.5f, {0.5f, 0.0f}),
          "begin scale drag on X handle");
    Gizmo::UpdateDrag(drag, transform, settings, glm::mat4(1.0f), glm::mat4(1.0f),
                      {1.0f, 0.0f});
    Check(NearVec(transform.Scale, {2.0f, 2.0f}), "scale X doubles X scale");

    settings.Snap = true;
    Gizmo::UpdateDrag(drag, transform, settings, glm::mat4(1.0f), glm::mat4(1.0f),
                      {0.6f, 0.0f});
    Check(NearVec(transform.Scale, {1.2f, 2.0f}), "scale snaps result");

    // Uniform handle 同時縮放兩軸;負縮放會被限制在最小值。
    transform.Scale = {1.0f, 1.0f};
    Gizmo::BeginDrag(drag, transform, GizmoSettings{.Mode = GizmoMode::Scale},
                     {0.0f, 0.0f}, 0.5f, {0.0f, 0.0f});
    Check(drag.Handle == GizmoHandle::Uniform, "scale center drags uniformly");
    Gizmo::UpdateDrag(drag, transform, GizmoSettings{.Mode = GizmoMode::Scale},
                      glm::mat4(1.0f), glm::mat4(1.0f), {0.5f, 0.5f});
    Check(transform.Scale.x > 1.999f && transform.Scale.y > 1.999f,
          "uniform scale grows both axes");
    Gizmo::UpdateDrag(drag, transform, GizmoSettings{.Mode = GizmoMode::Scale},
                      glm::mat4(1.0f), glm::mat4(1.0f), {-10.0f, -10.0f});
    Check(transform.Scale.x >= 0.001f && transform.Scale.y >= 0.001f,
          "scale clamps to minimum");
}

void TestCameraPan() {
    using namespace engine;

    OrthographicCamera camera(-1.6f, 1.6f, -0.9f, 0.9f);
    CameraController controller(camera, 16.0f / 9.0f, true);
    camera.SetPosition({0.5f, -0.25f, 0.0f});
    controller.Pan({0.25f, -0.5f});
    const glm::vec3& position = camera.GetPosition();
    Check(Near(position.x, 0.25f) && Near(position.y, 0.25f),
          "pan moves camera opposite to dragged world delta");

    controller.SetZoomLevel(2.0f);
    Check(Near(controller.GetZoomLevel(), 2.0f) && Near(camera.GetTop(), 2.0f),
          "zoom changes projection bounds");
    controller.Reset();
    Check(Near(camera.GetPosition().x, 0.0f) && Near(camera.GetPosition().y, 0.0f),
          "reset centers camera position");
    Check(Near(camera.GetRotation(), 0.0f), "reset clears camera rotation");
    Check(Near(controller.GetZoomLevel(), 1.0f) && Near(camera.GetTop(), 1.0f),
          "reset restores zoom to 1.0");
}

} // namespace

int main() {
    TestSnap();
    TestHitTest();
    TestTranslateDrag();
    TestRotateDrag();
    TestScaleDrag();
    TestCameraPan();

    if (g_Failures == 0) {
        std::printf("GizmoTests: all passed\n");
        return 0;
    }
    std::printf("GizmoTests: %d failure(s)\n", g_Failures);
    return 1;
}
