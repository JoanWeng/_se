#pragma once

#include <string>
#include <vector>

namespace engine {

// 由 EntryPoint(或 Runtime 的 main)保存命令列參數,供 Layer/編輯器查詢。
// 支援 `--flag`、`--option value` 與 `--option=value` 三種形式。
class CommandLine {
public:
    static void Init(int argc, char** argv);
    static void Reset();

    static const std::vector<std::string>& GetArguments();

    static bool HasFlag(const std::string& flag);
    static std::string GetOption(const std::string& option,
                                 const std::string& fallback = {});
    static int GetIntOption(const std::string& option, int fallback);
};

} // namespace engine
