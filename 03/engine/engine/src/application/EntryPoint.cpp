#include <engine/Application.h>
#include <engine/CommandLine.h>
#include <engine/Log.h>

namespace engine {
Scope<Application> CreateApplication();
}

int main(int argc, char** argv) {
    engine::Log::Init();
    engine::CommandLine::Init(argc, argv);
    ENGINE_CORE_INFO("Engine start");

    {
        auto app = engine::CreateApplication();
        app->Run();
    }

    ENGINE_CORE_INFO("Engine shutdown");
    return 0;
}
