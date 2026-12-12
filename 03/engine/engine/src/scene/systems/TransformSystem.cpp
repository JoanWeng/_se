#include <engine/scene/systems/TransformSystem.h>

#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

#include <glm/gtc/matrix_transform.hpp>

namespace engine {

void TransformSystem::Update(Scene& scene) {
    for (auto [entity, transform] : scene.GetRegistry().view<Transform>().each()) {
        (void)entity;

        transform.Matrix =
            glm::translate(glm::mat4(1.0f), transform.Position) *
            glm::rotate(glm::mat4(1.0f), transform.Rotation, glm::vec3(0.0f, 0.0f, 1.0f)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(transform.Scale, 1.0f));
    }
}

} // namespace engine
