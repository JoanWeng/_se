#include <engine/imgui/ImGuiLayer.h>

#include <engine/Application.h>
#include <engine/events/Event.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

namespace engine {

ImGuiLayer::ImGuiLayer() : Layer("ImGui") {}

ImGuiLayer::~ImGuiLayer() = default;

void ImGuiLayer::OnAttach() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = "editor-layout.ini"; // 記住面板位置/大小,下次啟動還原

    ImGui::StyleColorsDark();

    GLFWwindow* window = static_cast<GLFWwindow*>(
        Application::Get().GetWindow().NativeContextHandle());
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 450 core");
}

void ImGuiLayer::OnDetach() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void ImGuiLayer::Begin() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::End() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void ImGuiLayer::OnEvent(Event& event) {
    const ImGuiIO& io = ImGui::GetIO();

    const bool mouseEvent = event.IsInCategory(EventCategoryMouse) ||
                            event.IsInCategory(EventCategoryMouseButton);
    if (mouseEvent && io.WantCaptureMouse) {
        event.SetHandled();
    }

    if (event.IsInCategory(EventCategoryKeyboard) && io.WantTextInput) {
        event.SetHandled();
    }
}

} // namespace engine
