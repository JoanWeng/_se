add_executable(EngineTests EventTests.cpp)

target_link_libraries(EngineTests PRIVATE Engine)

engine_target_warnings(EngineTests)

add_test(NAME EngineTests COMMAND EngineTests)

add_executable(RendererTests RendererTests.cpp)

target_link_libraries(RendererTests PRIVATE Engine)

engine_target_warnings(RendererTests)

add_test(NAME RendererTests COMMAND RendererTests)
