#pragma once

#include <engine/Assert.h>
#include <engine/scene/Scene.h>

#include <entt/entt.hpp>

#include <utility>

namespace engine {

// 輕量 Entity 包裝:entity handle + 所屬 Scene。
class Entity {
public:
    Entity() = default;
    Entity(entt::entity handle, Scene* scene) : m_Handle(handle), m_Scene(scene) {}

    template<typename T, typename... Args>
    T& AddComponent(Args&&... args) {
        ENGINE_ASSERT(!HasComponent<T>(), "Entity already has component");
        return m_Scene->GetRegistry().emplace<T>(m_Handle, std::forward<Args>(args)...);
    }

    template<typename T>
    T& GetComponent() {
        ENGINE_ASSERT(HasComponent<T>(), "Entity is missing component");
        return m_Scene->GetRegistry().get<T>(m_Handle);
    }

    template<typename T>
    const T& GetComponent() const {
        ENGINE_ASSERT(HasComponent<T>(), "Entity is missing component");
        return m_Scene->GetRegistry().get<T>(m_Handle);
    }

    template<typename T>
    bool HasComponent() const {
        if (!IsValid()) {
            return false;
        }
        return m_Scene->GetRegistry().all_of<T>(m_Handle);
    }

    template<typename T>
    void RemoveComponent() {
        ENGINE_ASSERT(HasComponent<T>(), "Entity is missing component");
        m_Scene->GetRegistry().remove<T>(m_Handle);
    }

    bool IsValid() const {
        return m_Scene != nullptr && m_Handle != entt::null &&
               m_Scene->GetRegistry().valid(m_Handle);
    }

    entt::entity GetHandle() const { return m_Handle; }
    Scene* GetScene() const { return m_Scene; }

    operator entt::entity() const { return m_Handle; }
    explicit operator bool() const { return IsValid(); }

    bool operator==(const Entity& other) const {
        return m_Handle == other.m_Handle && m_Scene == other.m_Scene;
    }
    bool operator!=(const Entity& other) const { return !(*this == other); }

private:
    entt::entity m_Handle{entt::null};
    Scene* m_Scene = nullptr;
};

} // namespace engine
