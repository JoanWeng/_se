#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace engine {

// 編輯器 Undo/Redo 堆疊:每筆記錄場景序列化前後的快照。
class EditorHistory {
public:
    static constexpr std::size_t kMaxEntries = 20;

    void Clear();
    void Push(const std::string& name, std::string before, std::string after);

    bool CanUndo() const { return !m_Undo.empty(); }
    bool CanRedo() const { return !m_Redo.empty(); }
    const std::string& GetUndoName() const;
    const std::string& GetRedoName() const;

    // 成功時將對應快照寫入 outState,呼叫端負責套用到 Scene。
    bool Undo(std::string& outState);
    bool Redo(std::string& outState);

    std::size_t GetUndoCount() const { return m_Undo.size(); }
    std::size_t GetRedoCount() const { return m_Redo.size(); }

private:
    struct Entry {
        std::string Name;
        std::string Before;
        std::string After;
    };

    std::vector<Entry> m_Undo;
    std::vector<Entry> m_Redo;
};

} // namespace engine
