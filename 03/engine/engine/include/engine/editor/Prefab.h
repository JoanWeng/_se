#pragma once

#include <engine/scene/Entity.h>

#include <glm/glm.hpp>

#include <string>

namespace engine {

class Scene;

// Prefab:將 Entity 子樹存成 JSON,並從 JSON 實例化到場景(保留元件與父子關係)。
class Prefab {
public:
    // 儲存 root 及其所有子孫 Entity;父 Entity 不在子樹中時會成為 Prefab 根。
    static bool SaveFromEntity(Scene& scene, Entity root, const std::string& filePath);

    // 從 Prefab 檔建立新 Entity 樹;所有 Entity 取得新 UUID。
    // position 非空時會覆寫根 Entity 的 Transform.Position。
    static Entity Instantiate(Scene& scene, const std::string& filePath,
                              const glm::vec3* position = nullptr);

    // 重新載入 PrefabInstance 來源檔,取代整個實例子樹並保留目前位置與父節點。
    static Entity ReloadInstance(Scene& scene, Entity instanceRoot);
};

} // namespace engine
