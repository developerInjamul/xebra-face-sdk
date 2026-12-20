#ifndef FAR_COMMON_LOG_H
#define FAR_COMMON_LOG_H

#include <functional>

namespace far {

enum class LogLevel {
  None = 0,
  Error = 1,
  Warn = 2,
  Info = 3,
  Debug = 4,
};

using LogSink = std::function<void(LogLevel level, const char* tag, const char* message)>;

/// Sets the minimum severity level emitted by FAR_LOG_* macros.
void SetLogLevel(LogLevel level);

/// Returns the current minimum severity level.
LogLevel GetLogLevel();

/// Registers a custom thread-safe log sink. Passing nullptr restores default stderr output.
void SetLogSink(LogSink sink);

/// Formats and emits a log message if `level <= GetLogLevel()`.
void LogMessage(LogLevel level, const char* tag, const char* fmt, ...);

}  // namespace far

#define FAR_LOG_ERROR(tag, ...) ::far::LogMessage(::far::LogLevel::Error, (tag), __VA_ARGS__)
#define FAR_LOG_WARN(tag, ...) ::far::LogMessage(::far::LogLevel::Warn, (tag), __VA_ARGS__)
#define FAR_LOG_INFO(tag, ...) ::far::LogMessage(::far::LogLevel::Info, (tag), __VA_ARGS__)
#define FAR_LOG_DEBUG(tag, ...) ::far::LogMessage(::far::LogLevel::Debug, (tag), __VA_ARGS__)

#endif  // FAR_COMMON_LOG_H
