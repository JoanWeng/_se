#include <engine/Log.h>

#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <deque>
#include <mutex>
#include <string>

namespace engine {

namespace {

constexpr std::size_t kMaxHistoryEntries = 500;

std::mutex g_HistoryMutex;
std::deque<LogEntry> g_History;

class HistorySink : public spdlog::sinks::base_sink<std::mutex> {
protected:
    void sink_it_(const spdlog::details::log_msg& msg) override {
        const std::string loggerName(msg.logger_name.data(), msg.logger_name.size());
        const std::string message(msg.payload.data(), msg.payload.size());
        Log::PushHistory(loggerName, msg.level, message);
    }

    void flush_() override {}
};

} // namespace

std::shared_ptr<spdlog::logger> Log::s_CoreLogger;
std::shared_ptr<spdlog::logger> Log::s_AppLogger;

void Log::Init() {
    spdlog::set_pattern("%^[%T] %n: %v%$");

    s_CoreLogger = spdlog::stdout_color_mt("ENGINE");
    s_CoreLogger->set_level(spdlog::level::trace);
    s_CoreLogger->sinks().push_back(std::make_shared<HistorySink>());

    s_AppLogger = spdlog::stdout_color_mt("APP");
    s_AppLogger->set_level(spdlog::level::trace);
    s_AppLogger->sinks().push_back(std::make_shared<HistorySink>());
}

void Log::PushHistory(const std::string& logger, spdlog::level::level_enum level,
                      const std::string& message) {
    std::lock_guard<std::mutex> lock(g_HistoryMutex);
    g_History.push_back(LogEntry{logger, message, level});
    while (g_History.size() > kMaxHistoryEntries) {
        g_History.pop_front();
    }
}

std::vector<LogEntry> Log::GetHistory() {
    std::lock_guard<std::mutex> lock(g_HistoryMutex);
    return {g_History.begin(), g_History.end()};
}

void Log::ClearHistory() {
    std::lock_guard<std::mutex> lock(g_HistoryMutex);
    g_History.clear();
}

} // namespace engine
