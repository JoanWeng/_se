#pragma once

#include <engine/Types.h>
#include <engine/UUID.h>

#include <entt/entt.hpp>

#include <string>
#include <vector>

namespace engine {

class Entity;

class Scene {
public:
    Scene();
    ~Scene();

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // 建立 Entity,並附上 Tag 與 ID component。
    Entity CreateEntity(const std::string& name = "Entity");
    Entity CreateEntityWithUUID(UUID uuid, const std::string& name = "Entity");
    void DestroyEntity(Entity entity);

    // 依 UUID 找 Entity(序列化與編輯器用);找不到回傳無效 Entity。
    Entity GetEntityByUUID(UUID uuid);

    // Entity 階層:SetParent 會拒絕無效、自身或會造成循環的指定。
    Entity GetParent(Entity entity);
    std::vector<Entity> GetChildren(Entity entity);
    bool SetParent(Entity child, Entity parent);
    void ClearParent(Entity entity);

    entt::registry& GetRegistry() { return m_Registry; }
    const entt::registry& GetRegistry() const { return m_Registry; }

    u32 GetEntityCount() const;

private:
    entt::registry m_Registry;
};

} // namespace engine
