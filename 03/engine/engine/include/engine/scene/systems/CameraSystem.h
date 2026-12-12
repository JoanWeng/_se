#pragma once

namespace engine {

class Scene;
class OrthographicCamera;

class CameraSystem {
public:
    // 回傳第一個 Primary 的相機;沒有則回傳 nullptr。
    static OrthographicCamera* GetPrimaryCamera(Scene& scene);
};

} // namespace engine
