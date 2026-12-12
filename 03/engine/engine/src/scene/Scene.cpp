#include <engine/scene/Scene.h>

#include <engine/Assert.h>
#include <engine/UUID.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>

namespace engine {

Scene::Scene() = default;
Scene::~Scene() = default;

Entity Scene::CreateEntity(const std::string& name) {
    return CreateEntityWithUUID(UUID::Generate(), name);
}

Entity Scene::CreateEntityWithUUID(UUID uuid, const std::string& name) {
    Entity entity{m_Registry.create(), this};
    entity.AddComponent<Tag>(Tag{name});
    entity.AddComponent<ID>(ID{uuid});
    return entity;
}

void Scene::DestroyEntity(Entity entity) {
    ENGINE_ASSERT(entity.IsValid(), "DestroyEntity called with invalid entity");
    if (!entity.IsValid()) {
        return;
    }
    m_Registry.destroy(entity);
}

u32 Scene::GetEntityCount() const {
    return static_cast<u32>(m_Registry.view<Tag>().size());
}

} // namespace engine
