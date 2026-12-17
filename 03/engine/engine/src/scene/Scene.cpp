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

Entity Scene::GetEntityByUUID(UUID uuid) {
    if (uuid.GetValue() == 0) {
        return {};
    }
    for (auto [handle, id] : m_Registry.view<ID>().each()) {
        if (id.Value == uuid) {
            return Entity{handle, this};
        }
    }
    return {};
}

Entity Scene::GetParent(Entity entity) {
    if (!entity.IsValid()) {
        return {};
    }
    const auto* parent = m_Registry.try_get<Parent>(entity.GetHandle());
    if (!parent || parent->Handle == entt::null || !m_Registry.valid(parent->Handle)) {
        return {};
    }
    return Entity{parent->Handle, this};
}

std::vector<Entity> Scene::GetChildren(Entity entity) {
    std::vector<Entity> children;
    if (!entity.IsValid()) {
        return children;
    }

    const entt::entity handle = entity.GetHandle();
    for (auto [candidate, parent] : m_Registry.view<Parent>().each()) {
        if (parent.Handle == handle) {
            children.push_back(Entity{candidate, this});
        }
    }
    return children;
}

bool Scene::SetParent(Entity child, Entity parent) {
    if (!child.IsValid() || !parent.IsValid() || child == parent) {
        return false;
    }

    // 沿 parent 的祖先鏈檢查,避免把 child 接到自己的子孫下。
    for (Entity ancestor = parent; ancestor.IsValid();) {
        if (ancestor == child) {
            return false;
        }
        ancestor = GetParent(ancestor);
    }

    const UUID parentID = parent.HasComponent<ID>() ? parent.GetComponent<ID>().Value
                                                     : UUID{};
    if (auto* existing = m_Registry.try_get<Parent>(child.GetHandle())) {
        existing->Value = parentID;
        existing->Handle = parent.GetHandle();
    } else {
        child.AddComponent<Parent>(Parent{parentID, parent.GetHandle()});
    }
    return true;
}

void Scene::ClearParent(Entity entity) {
    if (entity.IsValid() && m_Registry.all_of<Parent>(entity.GetHandle())) {
        m_Registry.remove<Parent>(entity.GetHandle());
    }
}

u32 Scene::GetEntityCount() const {
    return static_cast<u32>(m_Registry.view<Tag>().size());
}

} // namespace engine
