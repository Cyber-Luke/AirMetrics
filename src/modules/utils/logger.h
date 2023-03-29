/**
 * @file logger.h
 * @brief Logging system for AirMetrics
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#ifndef LOGGER_H
#define LOGGER_H

#include <Arduino.h>

/**
 * @brief Log levels
 */
enum LogLevel {
    LOG_LEVEL_NONE = 0,
    LOG_LEVEL_ERROR = 1,
    LOG_LEVEL_WARNING = 2,
    LOG_LEVEL_INFO = 3,
    LOG_LEVEL_DEBUG = 4,
    LOG_LEVEL_VERBOSE = 5
};

class Logger {
public:
    Logger();
    ~Logger();
    
    void begin(LogLevel level);
    void setLevel(LogLevel level);
    
    void error(const char* format, ...);
    void warning(const char* format, ...);
    void info(const char* format, ...);
    void debug(const char* format, ...);
    void verbose(const char* format, ...);
    
private:
    LogLevel m_level;
    void log(LogLevel level, const char* format, va_list args);
    const char* getLevelString(LogLevel level);
};

extern Logger g_logger;

#endif // LOGGER_H