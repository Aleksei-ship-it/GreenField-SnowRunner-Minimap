#pragma once

// Bridges the reference SnowMap scanner's printf-style logging to the
// SnowLoader logger used by this host.
#include <core/logger.h>

#include <cstdio>
#include <string>

#define SM_LOG_IMPL(LEVEL, ...)                                        \
    do {                                                               \
        char sm_log_buffer_[2048];                                     \
        std::snprintf(sm_log_buffer_, sizeof(sm_log_buffer_), __VA_ARGS__); \
        LEVEL(std::string(sm_log_buffer_));                            \
    } while (false)

#define SM_INFO(...) SM_LOG_IMPL(Logger::Info, __VA_ARGS__)
#define SM_WARN(...) SM_LOG_IMPL(Logger::Warning, __VA_ARGS__)
#define SM_ERROR(...) SM_LOG_IMPL(Logger::Error, __VA_ARGS__)
