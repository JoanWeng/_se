#pragma once

#include <engine/Layer.h>

namespace engine {

// Overlay layer:初始化 ImGui backends,並在 Application 的渲染尾端繪製 UI。
class ImGuiLayer final : public Layer {
public:
    ImGuiLayer();
    ~ImGuiLayer() override;

    void OnAttach() override;
    void OnDetach() override;
    void OnEvent(Event& event) override;

    void Begin();
    void End();
};

} // namespace engine
