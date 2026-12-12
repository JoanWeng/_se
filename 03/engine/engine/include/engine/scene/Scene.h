#pragma once

#include <engine/Types.h>
#include <engine/UUID.h>

#include <entt/entt.hpp>

#include <string>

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

    entt::registry& GetRegistry() { return m_Registry; }
    const entt::registry& GetRegistry() const { return m_Registry; }

    u32 GetEntityCount() const;

private:
    entt::registry m_Registry;
};

} // namespace engine
