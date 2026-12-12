#pragma once

namespace engine {

class Scene;

class TransformSystem {
public:
    // 由 Position/Rotation/Scale 重算 Transform::Matrix。
    static void Update(Scene& scene);
};

} // namespace engine
