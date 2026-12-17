#include <engine/scene/systems/TransformSystem.h>

#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

#include <glm/gtc/matrix_transform.hpp>

#include <unordered_set>

namespace engine {

namespace {

glm::mat4 LocalMatrix(const Transform& transform) {
    return glm::translate(glm::mat4(1.0f), transform.Position) *
           glm::rotate(glm::mat4(1.0f), transform.Rotation, glm::vec3(0.0f, 0.0f, 1.0f)) *
           glm::scale(glm::mat4(1.0f), glm::vec3(transform.Scale, 1.0f));
}

void UpdateEntity(entt::registry& registry, entt::entity handle,
                  const glm::mat4& parentMatrix, std::unordered_set<entt::entity>& visiting,
                  std::unordered_set<entt::entity>& visited) {
    if (!registry.valid(handle) || !registry.all_of<Transform>(handle) ||
        visiting.contains(handle)) {
        return;
    }

    visiting.insert(handle);
    auto& transform = registry.get<Transform>(handle);
    // Matrix 是相對於父 Entity 的世界矩陣;根 Entity 的父矩陣為單位矩陣。
    transform.Matrix = parentMatrix * LocalMatrix(transform);
    visited.insert(handle);

    for (auto [child, parent] : registry.view<Parent>().each()) {
        if (parent.Handle == handle) {
            UpdateEntity(registry, child, transform.Matrix, visiting, visited);
        }
    }

    visiting.erase(handle);
}

} // namespace

void TransformSystem::Update(Scene& scene) {
    auto& registry = scene.GetRegistry();

    std::unordered_set<entt::entity> visiting;
    std::unordered_set<entt::entity> visited;

    for (auto [entity, transform] : registry.view<Transform>().each()) {
        (void)transform;
        const auto* parent = registry.try_get<Parent>(entity);
        const bool hasParent = parent && parent->Handle != entt::null &&
                               registry.valid(parent->Handle);
        if (hasParent) {
            continue;
        }
        UpdateEntity(registry, entity, glm::mat4(1.0f), visiting, visited);
    }

    // 循環或懸空資料的保險:尚未更新者視為根節點。
    for (auto [entity, transform] : registry.view<Transform>().each()) {
        (void)transform;
        if (!visited.contains(entity)) {
            UpdateEntity(registry, entity, glm::mat4(1.0f), visiting, visited);
        }
    }
}

} // namespace engine
