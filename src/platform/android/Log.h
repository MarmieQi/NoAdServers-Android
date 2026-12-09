#pragma once

#include <android/log.h>

namespace noadservers::platform {

inline void logInfo(char const* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    __android_log_vprint(ANDROID_LOG_INFO, "NoAdServers", fmt, args);
    va_end(args);
}

inline void logError(char const* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    __android_log_vprint(ANDROID_LOG_ERROR, "NoAdServers", fmt, args);
    va_end(args);
}

} // namespace noadservers::platform
