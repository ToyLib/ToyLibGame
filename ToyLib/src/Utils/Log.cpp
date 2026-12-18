#include "Utils/Log.h"
#include <SDL3/SDL_log.h>
#include <cstdarg>

namespace toy {
namespace {
SDL_LogPriority Priority(LogLevel level)
{
    switch (level)
    {
    case LogLevel::Debug: return SDL_LOG_PRIORITY_DEBUG;
    case LogLevel::Info:  return SDL_LOG_PRIORITY_INFO;
    case LogLevel::Warn:  return SDL_LOG_PRIORITY_WARN;
    case LogLevel::Error: return SDL_LOG_PRIORITY_ERROR;
    }
    return SDL_LOG_PRIORITY_INFO;
}
} // namespace

void SetLogLevel(LogLevel minimum)
{
    SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, Priority(minimum));
}

void LogDebug(const char* format, ...)
{
    std::va_list args;
    va_start(args, format);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, Priority(LogLevel::Debug), format, args);
    va_end(args);
}

void Log(const char* format, ...)
{
    std::va_list args;
    va_start(args, format);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, Priority(LogLevel::Info), format, args);
    va_end(args);
}

void LogWarn(const char* format, ...)
{
    std::va_list args;
    va_start(args, format);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, Priority(LogLevel::Warn), format, args);
    va_end(args);
}

void LogError(const char* format, ...)
{
    std::va_list args;
    va_start(args, format);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, Priority(LogLevel::Error), format, args);
    va_end(args);
}

void LogAt(LogLevel level, const char* format, ...)
{
    std::va_list args;
    va_start(args, format);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, Priority(level), format, args);
    va_end(args);
}

} // namespace toy
