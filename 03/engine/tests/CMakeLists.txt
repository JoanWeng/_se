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

add_executable(ModelTests ModelTests.cpp)

target_link_libraries(ModelTests PRIVATE Engine)

engine_target_warnings(ModelTests)

add_test(NAME ModelTests COMMAND ModelTests)
