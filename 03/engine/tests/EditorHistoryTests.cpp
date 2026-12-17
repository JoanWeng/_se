#include <engine/Log.h>
#include <engine/editor/EditorHistory.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>

#include <cstdio>
#include <string>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

void TestHistoryStack() {
    using namespace engine;

    EditorHistory history;
    Check(!history.CanUndo() && !history.CanRedo(), "new history is empty");
    Check(history.GetUndoName().empty(), "empty undo name");

    history.Push("First", "a", "b");
    history.Push("Second", "b", "c");
    Check(history.CanUndo() && !history.CanRedo(), "two entries pushed");
    Check(history.GetUndoCount() == 2, "undo count is two");
    Check(history.GetUndoName() == "Second", "top undo name");

    std::string state;
    Check(history.Undo(state) && state == "b", "undo restores previous state");
    Check(history.GetUndoName() == "First", "next undo name");
    Check(history.CanRedo() && history.GetRedoName() == "Second", "redo available");

    Check(history.Undo(state) && state == "a", "second undo restores initial state");
    Check(!history.Undo(state), "undo empty stack fails");

    Check(history.Redo(state) && state == "b", "redo restores first change");
    Check(history.Redo(state) && state == "c", "redo restores second change");
    Check(!history.Redo(state), "redo empty stack fails");

    // 新的編輯會清空 redo 分支。
    history.Undo(state);
    history.Push("Third", "b", "d");
    Check(!history.CanRedo(), "new push clears redo stack");
    Check(history.GetUndoName() == "Third", "new entry is on top");
}

void TestHistoryIgnoresNoOpAndCaps() {
    using namespace engine;

    EditorHistory history;
    history.Push("Noop", "same", "same");
    history.Push("Empty", "", "x");
    Check(!history.CanUndo(), "no-op/empty pushes are ignored");

    for (int i = 0; i < 30; ++i) {
        history.Push("Edit", std::to_string(i), std::to_string(i + 1));
    }
    Check(history.GetUndoCount() == EditorHistory::kMaxEntries,
          "history is capped at kMaxEntries");

    history.Clear();
    Check(!history.CanUndo() && !history.CanRedo(), "clear removes entries");
}

void TestSceneSnapshotRoundTrip() {
    using namespace engine;

    Scene scene;
    Entity entity = scene.CreateEntity("Player");
    auto& transform = entity.AddComponent<Transform>();
    transform.Position = {1.5f, -2.0f, 0.25f};
    transform.Rotation = 0.5f;
    transform.Scale = {2.0f, 3.0f};

    SceneSerializer serializer(scene);
    std::string before;
    Check(serializer.SerializeToString(before) && !before.empty(),
          "serialize scene to string");
    Check(!before.empty() && before.find("Player") != std::string::npos,
          "snapshot contains entity tag");

    transform.Position = {9.0f, 9.0f, 0.0f};
    std::string after;
    serializer.SerializeToString(after);

    Check(serializer.DeserializeFromString(before), "deserialize snapshot string");
    Entity restored;
    if (scene.GetRegistry().view<Tag>().size() == 1) {
        restored = Entity{*scene.GetRegistry().view<Tag>().begin(), &scene};
    }
    Check(restored.IsValid() && restored.GetComponent<Tag>().Name == "Player",
          "restored entity exists");
    if (restored.IsValid()) {
        Check(restored.GetComponent<Transform>().Position.x == 1.5f &&
                  restored.GetComponent<Transform>().Position.y == -2.0f,
              "restored transform matches snapshot");
    }
    Check(!serializer.DeserializeFromString("not json"), "invalid snapshot fails");
}

} // namespace

int main() {
    engine::Log::Init();
    TestHistoryStack();
    TestHistoryIgnoresNoOpAndCaps();
    TestSceneSnapshotRoundTrip();

    if (g_Failures == 0) {
        std::printf("EditorHistoryTests: all passed\n");
        return 0;
    }
    std::printf("EditorHistoryTests: %d failure(s)\n", g_Failures);
    return 1;
}
