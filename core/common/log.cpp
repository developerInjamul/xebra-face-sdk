#include "core/common/log.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <utility>

namespace far {

namespace {

std::atomic<int> g_log_level{static_cast<int>(LogLevel::Warn)};
std::mutex g_log_mutex;
LogSink g_log_sink;

const char* LevelToString(LogLevel level) {
  switch (level) {
    case LogLevel::Error:
      return "ERROR";
    case LogLevel::Warn:
      return "WARN";
    case LogLevel::Info:
      return "INFO";
    case LogLevel::Debug:
      return "DEBUG";
    case LogLevel::None:
    default:
      return "NONE";
  }
}

}  // namespace

void SetLogLevel(LogLevel level) {
  g_log_level.store(static_cast<int>(level), std::memory_order_relaxed);
}

LogLevel GetLogLevel() {
  return static_cast<LogLevel>(g_log_level.load(std::memory_order_relaxed));
}

void SetLogSink(LogSink sink) {
  std::lock_guard<std::mutex> lock(g_log_mutex);
  g_log_sink = std::move(sink);
}

void LogMessage(LogLevel level, const char* tag, const char* fmt, ...) {
  if (level == LogLevel::None ||
      static_cast<int>(level) > g_log_level.load(std::memory_order_relaxed)) {
    return;
  }

  char buffer[1024];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(buffer, sizeof(buffer), fmt ? fmt : "", args);
  va_end(args);

  const char* safe_tag = tag ? tag : "FAR";

  std::lock_guard<std::mutex> lock(g_log_mutex);
  if (g_log_sink) {
    g_log_sink(level, safe_tag, buffer);
    return;
  }

  std::fprintf(stderr, "[FAR][%s][%s] %s\n", LevelToString(level), safe_tag, buffer);
}

}  // namespace far
