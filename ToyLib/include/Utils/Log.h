#pragma once

namespace toy {

enum class LogLevel { Debug, Info, Warn, Error };

// 指定したレベル以上のログを表示する。未設定時は SDL のアプリ設定に従う。
void SetLogLevel(LogLevel minimum);

// printf 形式。外部入力は書式にせず Log("%s", text) で渡す。
#if defined(__clang__) || defined(__GNUC__)
#define TOY_LOG_FORMAT(n, first) __attribute__((format(printf, n, first)))
#else
#define TOY_LOG_FORMAT(n, first)
#endif
void LogDebug(const char* format, ...) TOY_LOG_FORMAT(1, 2);
void Log(const char* format, ...) TOY_LOG_FORMAT(1, 2);
void LogWarn(const char* format, ...) TOY_LOG_FORMAT(1, 2);
void LogError(const char* format, ...) TOY_LOG_FORMAT(1, 2);
void LogAt(LogLevel level, const char* format, ...) TOY_LOG_FORMAT(2, 3);
#undef TOY_LOG_FORMAT

} // namespace toy
