add_executable(EngineTests EventTests.cpp)

target_link_libraries(EngineTests PRIVATE Engine)

engine_target_warnings(EngineTests)

add_test(NAME EngineTests COMMAND EngineTests)

add_executable(RendererTests RendererTests.cpp)

target_link_libraries(RendererTests PRIVATE Engine)

engine_target_warnings(RendererTests)

add_test(NAME RendererTests COMMAND RendererTests)

add_executable(SceneTests SceneTests.cpp)

target_link_libraries(SceneTests PRIVATE Engine)

engine_target_warnings(SceneTests)

add_test(NAME SceneTests COMMAND SceneTests)

add_executable(ResourceTests ResourceTests.cpp)

target_link_libraries(ResourceTests PRIVATE Engine)

engine_target_warnings(ResourceTests)

add_test(NAME ResourceTests COMMAND ResourceTests)

add_executable(SceneSerializerTests SceneSerializerTests.cpp)

target_link_libraries(SceneSerializerTests PRIVATE Engine)

engine_target_warnings(SceneSerializerTests)

add_test(NAME SceneSerializerTests COMMAND SceneSerializerTests)

add_executable(PhysicsTests PhysicsTests.cpp)

target_link_libraries(PhysicsTests PRIVATE Engine)

engine_target_warnings(PhysicsTests)

add_test(NAME PhysicsTests COMMAND PhysicsTests)

add_executable(ScriptTests ScriptTests.cpp)

target_link_libraries(ScriptTests PRIVATE Engine)

engine_target_warnings(ScriptTests)

add_test(NAME ScriptTests COMMAND ScriptTests)

add_executable(GizmoTests GizmoTests.cpp)

target_link_libraries(GizmoTests PRIVATE Engine)

engine_target_warnings(GizmoTests)

add_test(NAME GizmoTests COMMAND GizmoTests)

add_executable(EditorHistoryTests EditorHistoryTests.cpp)

target_link_libraries(EditorHistoryTests PRIVATE Engine)

engine_target_warnings(EditorHistoryTests)

add_test(NAME EditorHistoryTests COMMAND EditorHistoryTests)

add_executable(PrefabTests PrefabTests.cpp)

target_link_libraries(PrefabTests PRIVATE Engine)

engine_target_warnings(PrefabTests)

add_test(NAME PrefabTests COMMAND PrefabTests)

add_executable(AnimationTilemapTests AnimationTilemapTests.cpp)

target_link_libraries(AnimationTilemapTests PRIVATE Engine)

engine_target_warnings(AnimationTilemapTests)

add_test(NAME AnimationTilemapTests COMMAND AnimationTilemapTests)

add_executable(AudioRuntimeTests AudioRuntimeTests.cpp)

target_link_libraries(AudioRuntimeTests PRIVATE Engine)

engine_target_warnings(AudioRuntimeTests)

add_test(NAME AudioRuntimeTests COMMAND AudioRuntimeTests)

add_executable(ExportTests ExportTests.cpp)

target_link_libraries(ExportTests PRIVATE Engine)

engine_target_warnings(ExportTests)

add_test(NAME ExportTests COMMAND ExportTests)

add_executable(ScriptApiTests ScriptApiTests.cpp)

target_link_libraries(ScriptApiTests PRIVATE Engine)

engine_target_warnings(ScriptApiTests)

add_test(NAME ScriptApiTests COMMAND ScriptApiTests)

add_executable(CollisionScriptTests CollisionScriptTests.cpp)

target_link_libraries(CollisionScriptTests PRIVATE Engine)

engine_target_warnings(CollisionScriptTests)

add_test(NAME CollisionScriptTests COMMAND CollisionScriptTests)

add_executable(ImportTests ImportTests.cpp)

target_link_libraries(ImportTests PRIVATE Engine)

engine_target_warnings(ImportTests)

add_test(NAME ImportTests COMMAND ImportTests)

add_executable(DinoTests DinoTests.cpp)

target_link_libraries(DinoTests PRIVATE Engine)

engine_target_warnings(DinoTests)

add_test(NAME DinoTests COMMAND DinoTests WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
