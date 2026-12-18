#include <engine/editor/ConsolePanel.h>

#include <engine/Log.h>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace engine {

namespace {

ImVec4 LevelColor(spdlog::level::level_enum level) {
    switch (level) {
    case spdlog::level::trace:
        return {0.55f, 0.55f, 0.55f, 1.0f};
    case spdlog::level::debug:
        return {0.65f, 0.75f, 0.85f, 1.0f};
    case spdlog::level::info:
        return {0.88f, 0.88f, 0.92f, 1.0f};
    case spdlog::level::warn:
        return {0.95f, 0.80f, 0.35f, 1.0f};
    case spdlog::level::err:
        return {1.0f, 0.45f, 0.42f, 1.0f};
    case spdlog::level::critical:
        return {1.0f, 0.25f, 0.25f, 1.0f};
    default:
        return {1.0f, 1.0f, 1.0f, 1.0f};
    }
}

bool ContainsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    auto lower = [](std::string value) {
        std::transform(value.begin(), value.end(), value.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return value;
    };
    return lower(haystack).find(lower(needle)) != std::string::npos;
}

} // namespace

void ConsolePanel::OnImGuiRender() {
    const ImGuiCond layout = m_Relayout ? ImGuiCond_Always : ImGuiCond_FirstUseEver;
    ImGui::SetNextWindowPos(ImVec2(910.0f * m_UiScale, 520.0f * m_UiScale), layout);
    ImGui::SetNextWindowSize(ImVec2(360.0f * m_UiScale, 190.0f * m_UiScale), layout);
    m_Relayout = false;
    ImGui::Begin("Console");

    ImGui::Checkbox("Auto-scroll", &m_AutoScroll);
    ImGui::SameLine();
    ImGui::Checkbox("Trace", &m_ShowTrace);
    ImGui::SameLine();
    ImGui::Checkbox("Info", &m_ShowInfo);
    ImGui::SameLine();
    ImGui::Checkbox("Warn", &m_ShowWarn);
    ImGui::SameLine();
    ImGui::Checkbox("Error", &m_ShowError);
    ImGui::SameLine();
    if (ImGui::Button("Clear")) {
        Log::ClearHistory();
    }
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##Filter", "Filter messages/loggers...", m_Filter,
                             sizeof(m_Filter));

    ImGui::Separator();
    ImGui::BeginChild("##ConsoleEntries", ImVec2(0.0f, 0.0f), false);

    const std::vector<LogEntry> entries = Log::GetHistory();
    for (const LogEntry& entry : entries) {
        if (entry.Level == spdlog::level::trace && !m_ShowTrace) {
            continue;
        }
        if (entry.Level == spdlog::level::info && !m_ShowInfo) {
            continue;
        }
        if (entry.Level == spdlog::level::warn && !m_ShowWarn) {
            continue;
        }
        if ((entry.Level == spdlog::level::err ||
             entry.Level == spdlog::level::critical) && !m_ShowError) {
            continue;
        }
        if (!ContainsIgnoreCase(entry.Message, m_Filter) &&
            !ContainsIgnoreCase(entry.Logger, m_Filter)) {
            continue;
        }

        ImGui::TextColored(LevelColor(entry.Level), "[%s] %s", entry.Logger.c_str(),
                           entry.Message.c_str());
    }

    if (m_AutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f) {
        ImGui::SetScrollHereY(1.0f);
    }

    ImGui::EndChild();
    ImGui::End();
}

} // namespace engine
