#if !defined(AG_LOG_H)
#define AG_LOG_H

#include "Types.h"

enum LogVerbosity
{
	LOG_VERBOSITY_DEBUG,
	LOG_VERBOSITY_INFO,
	LOG_VERBOSITY_WARNING,
	LOG_VERBOSITY_ERROR
};

typedef void (*LogOutputCallback)(const char* text, usize length);

void LogSetOutputCallback(LogOutputCallback callback);
void Log(LogVerbosity verbosity, const char* format, ...);

#define AG_LOG_DEBUG(...) Log(LOG_VERBOSITY_DEBUG, __VA_ARGS__)
#define AG_LOG_INFO(...) Log(LOG_VERBOSITY_INFO, __VA_ARGS__)
#define AG_LOG_WARNING(...) Log(LOG_VERBOSITY_WARNING, __VA_ARGS__)
#define AG_LOG_ERROR(...) Log(LOG_VERBOSITY_ERROR, __VA_ARGS__)

#endif