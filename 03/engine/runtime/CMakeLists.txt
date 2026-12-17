add_executable(Runtime main.cpp)

target_link_libraries(Runtime PRIVATE Engine
                                      PRIVATE spdlog::spdlog)

engine_target_warnings(Runtime)
