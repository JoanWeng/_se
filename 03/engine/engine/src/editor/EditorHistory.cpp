#include <engine/editor/EditorHistory.h>

namespace engine {

namespace {
const std::string kEmptyName;
}

void EditorHistory::Clear() {
    m_Undo.clear();
    m_Redo.clear();
}

void EditorHistory::Push(const std::string& name, std::string before, std::string after) {
    if (before.empty() || after.empty() || before == after) {
        return;
    }
    m_Undo.push_back({name, std::move(before), std::move(after)});
    if (m_Undo.size() > kMaxEntries) {
        m_Undo.erase(m_Undo.begin());
    }
    m_Redo.clear();
}

const std::string& EditorHistory::GetUndoName() const {
    return m_Undo.empty() ? kEmptyName : m_Undo.back().Name;
}

const std::string& EditorHistory::GetRedoName() const {
    return m_Redo.empty() ? kEmptyName : m_Redo.back().Name;
}

bool EditorHistory::Undo(std::string& outState) {
    if (m_Undo.empty()) {
        return false;
    }
    Entry entry = std::move(m_Undo.back());
    m_Undo.pop_back();
    outState = entry.Before;
    m_Redo.push_back(std::move(entry));
    return true;
}

bool EditorHistory::Redo(std::string& outState) {
    if (m_Redo.empty()) {
        return false;
    }
    Entry entry = std::move(m_Redo.back());
    m_Redo.pop_back();
    outState = entry.After;
    m_Undo.push_back(std::move(entry));
    return true;
}

} // namespace engine
