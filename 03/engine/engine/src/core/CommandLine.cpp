#include <engine/CommandLine.h>

#include <cstdlib>

namespace engine {

namespace {

std::vector<std::string> s_Arguments;

} // namespace

void CommandLine::Init(int argc, char** argv) {
    s_Arguments.clear();
    if (argv == nullptr) {
        return;
    }
    s_Arguments.reserve(static_cast<std::size_t>(argc > 0 ? argc : 0));
    for (int i = 0; i < argc; ++i) {
        if (argv[i] != nullptr) {
            s_Arguments.emplace_back(argv[i]);
        }
    }
}

void CommandLine::Reset() {
    s_Arguments.clear();
}

const std::vector<std::string>& CommandLine::GetArguments() {
    return s_Arguments;
}

bool CommandLine::HasFlag(const std::string& flag) {
    for (const std::string& argument : s_Arguments) {
        if (argument == flag) {
            return true;
        }
    }
    return false;
}

std::string CommandLine::GetOption(const std::string& option,
                                   const std::string& fallback) {
    for (std::size_t i = 0; i < s_Arguments.size(); ++i) {
        const std::string& argument = s_Arguments[i];
        if (argument == option) {
            if (i + 1 < s_Arguments.size()) {
                return s_Arguments[i + 1];
            }
            return fallback;
        }
        if (argument.size() > option.size() &&
            argument.compare(0, option.size(), option) == 0 &&
            argument[option.size()] == '=') {
            return argument.substr(option.size() + 1);
        }
    }
    return fallback;
}

int CommandLine::GetIntOption(const std::string& option, int fallback) {
    const std::string value = GetOption(option);
    if (value.empty()) {
        return fallback;
    }
    char* end = nullptr;
    const long parsed = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str() || *end != '\0') {
        return fallback;
    }
    return static_cast<int>(parsed);
}

} // namespace engine
