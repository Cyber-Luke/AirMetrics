/**
 * @file logger.cpp
 * @brief Logging system implementation
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#include "logger.h"
#include <stdarg.h>
#include <time.h>

Logger g_logger;

// Log level names
const char* LOG_LEVEL_NAMES[] = {
    "NONE",
    "ERROR",
    "WARN",
    "INFO", 
    "DEBUG",
    "VERBOSE"
};

Logger::Logger()
    : m_level(LOG_LEVEL_INFO)
    , m_enabled(true)
    , m_bufferIndex(0)
    , m_bufferWrapped(false)
    , m_serialEnabled(true)
    , m_timestampEnabled(true) {
    
    memset(m_buffer, 0, sizeof(m_buffer));
}

Logger::~Logger() {
    // Nothing to clean up
}

LogError Logger::begin(LogLevel level) {
    m_level = level;
    m_enabled = true;
    
    Serial.printf("Logger: Initialized with level %s\n", LOG_LEVEL_NAMES[level]);
    return LOG_OK;
}

void Logger::setLevel(LogLevel level) {
    m_level = level;
}

LogLevel Logger::getLevel() const {
    return m_level;
}

void Logger::enable(bool enabled) {
    m_enabled = enabled;
}

bool Logger::isEnabled() const {
    return m_enabled;
}

void Logger::enableSerial(bool enabled) {
    m_serialEnabled = enabled;
}

void Logger::enableTimestamp(bool enabled) {
    m_timestampEnabled = enabled;
}

LogError Logger::log(LogLevel level, const char* tag, const char* format, ...) {
    if (!m_enabled || level > m_level || !format) {
        return LOG_OK;
    }
    
    va_list args;
    va_start(args, format);
    LogError result = vlog(level, tag, format, args);
    va_end(args);
    
    return result;
}

LogError Logger::vlog(LogLevel level, const char* tag, const char* format, va_list args) {
    if (!m_enabled || level > m_level || !format) {
        return LOG_OK;
    }
    
    char message[LOG_MESSAGE_MAX_LENGTH];
    vsnprintf(message, sizeof(message), format, args);
    
    return writeLog(level, tag, message);
}

LogError Logger::error(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    LogError result = vlog(LOG_LEVEL_ERROR, tag, format, args);
    va_end(args);
    return result;
}

LogError Logger::warning(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    LogError result = vlog(LOG_LEVEL_WARNING, tag, format, args);
    va_end(args);
    return result;
}

LogError Logger::info(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    LogError result = vlog(LOG_LEVEL_INFO, tag, format, args);
    va_end(args);
    return result;
}

LogError Logger::debug(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    LogError result = vlog(LOG_LEVEL_DEBUG, tag, format, args);
    va_end(args);
    return result;
}

LogError Logger::verbose(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    LogError result = vlog(LOG_LEVEL_VERBOSE, tag, format, args);
    va_end(args);
    return result;
}

LogError Logger::writeLog(LogLevel level, const char* tag, const char* message) {
    if (!m_enabled) return LOG_OK;
    
    char logLine[LOG_LINE_MAX_LENGTH];
    char timestamp[32] = "";
    
    // Generate timestamp if enabled
    if (m_timestampEnabled) {
        generateTimestamp(timestamp, sizeof(timestamp));
    }
    
    // Format log line
    int written = snprintf(logLine, sizeof(logLine), "%s[%s] %s: %s\n",
                          timestamp,
                          LOG_LEVEL_NAMES[level],
                          tag ? tag : "LOG",
                          message);
    
    if (written < 0 || written >= sizeof(logLine)) {
        return LOG_ERROR_BUFFER_FULL;
    }
    
    // Write to serial if enabled
    if (m_serialEnabled) {
        Serial.print(logLine);
    }
    
    // Store in circular buffer
    storeInBuffer(logLine);
    
    return LOG_OK;
}

void Logger::generateTimestamp(char* buffer, size_t bufferSize) {
    if (!buffer || bufferSize < 16) return;
    
    unsigned long ms = millis();
    unsigned long seconds = ms / 1000;
    unsigned long minutes = seconds / 60;
    unsigned long hours = minutes / 60;
    
    snprintf(buffer, bufferSize, "[%02lu:%02lu:%02lu.%03lu] ",
             hours % 24, minutes % 60, seconds % 60, ms % 1000);
}

void Logger::storeInBuffer(const char* logLine) {
    if (!logLine) return;
    
    size_t lineLength = strlen(logLine);
    if (lineLength >= LOG_LINE_MAX_LENGTH) return;
    
    // Check if we need to wrap around
    if (m_bufferIndex + lineLength >= LOG_BUFFER_SIZE) {
        m_bufferIndex = 0;
        m_bufferWrapped = true;
    }
    
    // Copy the log line
    strncpy(&m_buffer[m_bufferIndex], logLine, LOG_BUFFER_SIZE - m_bufferIndex - 1);
    m_bufferIndex += lineLength;
    
    // Ensure null termination
    if (m_bufferIndex < LOG_BUFFER_SIZE) {
        m_buffer[m_bufferIndex] = '\0';
    }
}

size_t Logger::getLogBuffer(char* buffer, size_t bufferSize) const {
    if (!buffer || bufferSize == 0) return 0;
    
    size_t copySize = 0;
    
    if (m_bufferWrapped) {
        // Buffer has wrapped, copy from current position to end, then from start
        size_t tailSize = LOG_BUFFER_SIZE - m_bufferIndex;
        size_t headSize = m_bufferIndex;
        
        if (bufferSize > tailSize) {
            memcpy(buffer, &m_buffer[m_bufferIndex], tailSize);
            copySize += tailSize;
            
            size_t remainingSize = bufferSize - tailSize - 1; // Leave space for null terminator
            if (remainingSize > headSize) remainingSize = headSize;
            
            memcpy(&buffer[copySize], m_buffer, remainingSize);
            copySize += remainingSize;
        } else {
            memcpy(buffer, &m_buffer[m_bufferIndex], bufferSize - 1);
            copySize = bufferSize - 1;
        }
    } else {
        // Buffer hasn't wrapped, copy from start to current position
        copySize = (m_bufferIndex < bufferSize - 1) ? m_bufferIndex : bufferSize - 1;
        memcpy(buffer, m_buffer, copySize);
    }
    
    buffer[copySize] = '\0';
    return copySize;
}

void Logger::clearBuffer() {
    memset(m_buffer, 0, sizeof(m_buffer));
    m_bufferIndex = 0;
    m_bufferWrapped = false;
}

void Logger::printBuffer() const {
    if (!m_serialEnabled) return;
    
    Serial.println("=== Log Buffer ===");
    
    if (m_bufferWrapped) {
        // Print from current position to end
        Serial.print(&m_buffer[m_bufferIndex]);
        // Print from start to current position
        char temp = m_buffer[m_bufferIndex];
        const_cast<char&>(m_buffer[m_bufferIndex]) = '\0';
        Serial.print(m_buffer);
        const_cast<char&>(m_buffer[m_bufferIndex]) = temp;
    } else {
        Serial.print(m_buffer);
    }
    
    Serial.println("=== End Buffer ===");
}

size_t Logger::getBufferUsage() const {
    if (m_bufferWrapped) {
        return LOG_BUFFER_SIZE;
    } else {
        return m_bufferIndex;
    }
}

// Convenience macros implementation helpers
void Logger::logWithLocation(LogLevel level, const char* file, int line, 
                           const char* tag, const char* format, ...) {
    if (!m_enabled || level > m_level) return;
    
    char extendedTag[64];
    snprintf(extendedTag, sizeof(extendedTag), "%s:%d", 
             strrchr(file, '/') ? strrchr(file, '/') + 1 : file, line);
    
    va_list args;
    va_start(args, format);
    vlog(level, extendedTag, format, args);
    va_end(args);
}

// Global convenience functions
void log_setup(LogLevel level) {
    g_logger.begin(level);
}

void log_error(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    g_logger.vlog(LOG_LEVEL_ERROR, tag, format, args);
    va_end(args);
}

void log_warning(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    g_logger.vlog(LOG_LEVEL_WARNING, tag, format, args);
    va_end(args);
}

void log_info(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    g_logger.vlog(LOG_LEVEL_INFO, tag, format, args);
    va_end(args);
}

void log_debug(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    g_logger.vlog(LOG_LEVEL_DEBUG, tag, format, args);
    va_end(args);
}

void log_verbose(const char* tag, const char* format, ...) {
    va_list args;
    va_start(args, format);
    g_logger.vlog(LOG_LEVEL_VERBOSE, tag, format, args);
    va_end(args);
}