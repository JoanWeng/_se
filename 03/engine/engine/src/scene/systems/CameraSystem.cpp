#include <engine/scene/systems/CameraSystem.h>

#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

namespace engine {

OrthographicCamera* CameraSystem::GetPrimaryCamera(Scene& scene) {
    for (auto [entity, cameraComponent] :
         scene.GetRegistry().view<CameraComponent>().each()) {
        (void)entity;

        if (cameraComponent.Primary && cameraComponent.Camera) {
            return cameraComponent.Camera.get();
        }
    }
    return nullptr;
}

} // namespace engine
