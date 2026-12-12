#pragma once

#include <string>

namespace engine {

class Scene;

// 將 Scene 的實體與元件存成 JSON,或從 JSON 還原(會先清空目前 Scene)。
class SceneSerializer {
public:
    explicit SceneSerializer(Scene& scene);

    bool Serialize(const std::string& filePath) const;
    bool Deserialize(const std::string& filePath);

private:
    Scene& m_Scene;
};

} // namespace engine
