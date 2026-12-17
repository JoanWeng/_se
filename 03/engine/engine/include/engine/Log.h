#pragma once

#include <memory>
#include <string>
#include <vector>
#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

namespace engine {

struct LogEntry {
    std::string Logger;
    std::string Message;
    spdlog::level::level_enum Level = spdlog::level::info;
};

class Log {
public:
    static void Init();

    static std::shared_ptr<spdlog::logger>& CoreLogger() { return s_CoreLogger; }
    static std::shared_ptr<spdlog::logger>& AppLogger() { return s_AppLogger; }

    // 編輯器 Console 用:最近的 log(最多 500 筆),回傳副本避免跨執行緒問題。
    static std::vector<LogEntry> GetHistory();
    static void ClearHistory();

    // 供自訂 sink 使用。
    static void PushHistory(const std::string& logger, spdlog::level::level_enum level,
                            const std::string& message);

private:
    static std::shared_ptr<spdlog::logger> s_CoreLogger;
    static std::shared_ptr<spdlog::logger> s_AppLogger;
};

} // namespace engine

#define ENGINE_CORE_TRACE(...)    ::engine::Log::CoreLogger()->trace(__VA_ARGS__)
#define ENGINE_CORE_INFO(...)     ::engine::Log::CoreLogger()->info(__VA_ARGS__)
#define ENGINE_CORE_WARN(...)     ::engine::Log::CoreLogger()->warn(__VA_ARGS__)
#define ENGINE_CORE_ERROR(...)    ::engine::Log::CoreLogger()->error(__VA_ARGS__)
#define ENGINE_CORE_CRITICAL(...) ::engine::Log::CoreLogger()->critical(__VA_ARGS__)

#define ENGINE_APP_TRACE(...)     ::engine::Log::AppLogger()->trace(__VA_ARGS__)
#define ENGINE_APP_INFO(...)      ::engine::Log::AppLogger()->info(__VA_ARGS__)
#define ENGINE_APP_WARN(...)      ::engine::Log::AppLogger()->warn(__VA_ARGS__)
#define ENGINE_APP_ERROR(...)     ::engine::Log::AppLogger()->error(__VA_ARGS__)
#define ENGINE_APP_CRITICAL(...)  ::engine::Log::AppLogger()->critical(__VA_ARGS__)
