#pragma once

namespace engine {

// 顯示 Log::GetHistory() 的編輯器 Console 面板。
class ConsolePanel {
public:
    void OnImGuiRender();

private:
    bool m_AutoScroll = true;
    bool m_ShowTrace = false;
    bool m_ShowInfo = true;
    bool m_ShowWarn = true;
    bool m_ShowError = true;
    char m_Filter[128]{};
};

} // namespace engine
