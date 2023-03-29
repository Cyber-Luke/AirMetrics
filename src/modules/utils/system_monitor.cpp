/**
 * @file system_monitor.cpp
 * @brief System monitoring implementation
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#include "system_monitor.h"
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>

SystemMonitor g_systemMonitor;

SystemMonitor::SystemMonitor()
    : m_startTime(0)
    , m_lastCheck(0)
    , m_checkInterval(SYSTEM_CHECK_INTERVAL)
    , m_watchdogEnabled(false)
    , m_alertCallback(nullptr) {
    
    memset(&m_currentStats, 0, sizeof(m_currentStats));
    memset(&m_thresholds, 0, sizeof(m_thresholds));
    memset(m_lastError, 0, sizeof(m_lastError));
    
    // Set default thresholds
    setDefaultThresholds();
}

SystemMonitor::~SystemMonitor() {
    if (m_watchdogEnabled) {
        esp_task_wdt_delete(NULL);
    }
}

SystemError SystemMonitor::begin() {
    m_startTime = millis();
    m_lastCheck = m_startTime;
    
    // Enable watchdog
    esp_task_wdt_init(WATCHDOG_TIMEOUT_SECONDS, true);
    esp_task_wdt_add(NULL);
    m_watchdogEnabled = true;
    
    // Initial system check
    updateSystemStats();
    
    Serial.println("System Monitor: Initialized");
    return SYSTEM_OK;
}

void SystemMonitor::loop() {
    unsigned long currentTime = millis();
    
    if ((currentTime - m_lastCheck) >= m_checkInterval) {
        updateSystemStats();
        checkThresholds();
        m_lastCheck = currentTime;
    }
    
    // Feed watchdog
    if (m_watchdogEnabled) {
        esp_task_wdt_reset();
    }
}

SystemStats SystemMonitor::getSystemStats() const {
    return m_currentStats;
}

SystemError SystemMonitor::setThresholds(const SystemThresholds& thresholds) {
    m_thresholds = thresholds;
    return SYSTEM_OK;
}

SystemThresholds SystemMonitor::getThresholds() const {
    return m_thresholds;
}

void SystemMonitor::setAlertCallback(SystemAlertCallback callback) {
    m_alertCallback = callback;
}

const char* SystemMonitor::getLastError() const {
    return m_lastError;
}

uint32_t SystemMonitor::getUptime() const {
    return (millis() - m_startTime) / 1000;
}

uint32_t SystemMonitor::getFreeHeap() const {
    return esp_get_free_heap_size();
}

uint32_t SystemMonitor::getMinFreeHeap() const {
    return esp_get_minimum_free_heap_size();
}

float SystemMonitor::getCpuUsage() const {
    // Simple CPU usage estimation based on task statistics
    // This is a simplified implementation
    static uint32_t lastIdleTime = 0;
    static uint32_t lastTotalTime = 0;
    
    uint32_t idleTime = esp_timer_get_time() / 1000; // Convert to ms
    uint32_t totalTime = millis();
    
    if (lastTotalTime > 0) {
        uint32_t deltaIdle = idleTime - lastIdleTime;
        uint32_t deltaTotal = totalTime - lastTotalTime;
        
        if (deltaTotal > 0) {
            float usage = 100.0f - ((float)deltaIdle / (float)deltaTotal * 100.0f);
            lastIdleTime = idleTime;
            lastTotalTime = totalTime;
            return (usage < 0) ? 0 : ((usage > 100) ? 100 : usage);
        }
    }
    
    lastIdleTime = idleTime;
    lastTotalTime = totalTime;
    return 0.0f;
}

SystemError SystemMonitor::logError(const char* component, const char* error) {
    if (!component || !error) {
        return SYSTEM_ERROR_INVALID_PARAMS;
    }
    
    // Store last error
    snprintf(m_lastError, sizeof(m_lastError), "[%s] %s", component, error);
    
    // Print to serial
    Serial.printf("SYSTEM ERROR [%s]: %s\n", component, error);
    
    // Trigger alert if callback is set
    if (m_alertCallback) {
        SystemAlert alert = {
            .type = SYSTEM_ALERT_ERROR,
            .severity = SYSTEM_SEVERITY_HIGH,
            .timestamp = millis(),
            .component = component,
            .message = error
        };
        m_alertCallback(alert);
    }
    
    return SYSTEM_OK;
}

SystemError SystemMonitor::logWarning(const char* component, const char* warning) {
    if (!component || !warning) {
        return SYSTEM_ERROR_INVALID_PARAMS;
    }
    
    // Print to serial
    Serial.printf("SYSTEM WARNING [%s]: %s\n", component, warning);
    
    // Trigger alert if callback is set
    if (m_alertCallback) {
        SystemAlert alert = {
            .type = SYSTEM_ALERT_WARNING,
            .severity = SYSTEM_SEVERITY_MEDIUM,
            .timestamp = millis(),
            .component = component,
            .message = warning
        };
        m_alertCallback(alert);
    }
    
    return SYSTEM_OK;
}

SystemError SystemMonitor::restart(uint32_t delay_ms) {
    Serial.printf("System Monitor: Restarting in %lu ms...\n", delay_ms);
    
    if (delay_ms > 0) {
        delay(delay_ms);
    }
    
    ESP.restart();
    return SYSTEM_OK; // Will never be reached
}

void SystemMonitor::updateSystemStats() {
    // Update uptime
    m_currentStats.uptime_seconds = getUptime();
    
    // Update memory stats
    m_currentStats.free_heap = getFreeHeap();
    m_currentStats.min_free_heap = getMinFreeHeap();
    m_currentStats.heap_fragmentation = calculateHeapFragmentation();
    
    // Update CPU usage
    m_currentStats.cpu_usage = getCpuUsage();
    
    // Update task count (simplified)
    m_currentStats.task_count = uxTaskGetNumberOfTasks();
    
    // Update stack high water mark for current task
    m_currentStats.stack_high_water_mark = uxTaskGetStackHighWaterMark(NULL);
    
    // Update temperature (if available)
    m_currentStats.temperature = getChipTemperature();
    
    // Copy last error
    strncpy(m_currentStats.last_error, m_lastError, sizeof(m_currentStats.last_error) - 1);
    m_currentStats.last_error[sizeof(m_currentStats.last_error) - 1] = '\0';
}

void SystemMonitor::checkThresholds() {
    // Check free heap
    if (m_thresholds.min_free_heap > 0 && 
        m_currentStats.free_heap < m_thresholds.min_free_heap) {
        
        char message[64];
        snprintf(message, sizeof(message), "Low heap: %lu bytes", m_currentStats.free_heap);
        triggerAlert(SYSTEM_ALERT_LOW_MEMORY, SYSTEM_SEVERITY_HIGH, "System", message);
    }
    
    // Check CPU usage
    if (m_thresholds.max_cpu_usage > 0 && 
        m_currentStats.cpu_usage > m_thresholds.max_cpu_usage) {
        
        char message[64];
        snprintf(message, sizeof(message), "High CPU: %.1f%%", m_currentStats.cpu_usage);
        triggerAlert(SYSTEM_ALERT_HIGH_CPU, SYSTEM_SEVERITY_MEDIUM, "System", message);
    }
    
    // Check temperature
    if (m_thresholds.max_temperature > 0 && 
        m_currentStats.temperature > m_thresholds.max_temperature) {
        
        char message[64];
        snprintf(message, sizeof(message), "High temp: %.1f°C", m_currentStats.temperature);
        triggerAlert(SYSTEM_ALERT_HIGH_TEMPERATURE, SYSTEM_SEVERITY_HIGH, "System", message);
    }
}

void SystemMonitor::setDefaultThresholds() {
    m_thresholds.min_free_heap = 10240;      // 10 KB
    m_thresholds.max_cpu_usage = 95.0f;      // 95%
    m_thresholds.max_temperature = 85.0f;    // 85°C
    m_thresholds.min_stack_free = 512;       // 512 bytes
}

float SystemMonitor::calculateHeapFragmentation() {
    size_t total_free = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    size_t largest_free = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    
    if (total_free == 0) return 100.0f;
    
    return (1.0f - ((float)largest_free / (float)total_free)) * 100.0f;
}

float SystemMonitor::getChipTemperature() {
    // ESP32 doesn't have built-in temperature sensor accessible via public API
    // This would require using internal temperature sensor (if available)
    // For now, return a placeholder value
    return 0.0f;
}

void SystemMonitor::triggerAlert(SystemAlertType type, SystemSeverity severity, 
                                const char* component, const char* message) {
    if (m_alertCallback) {
        SystemAlert alert = {
            .type = type,
            .severity = severity,
            .timestamp = millis(),
            .component = component,
            .message = message
        };
        m_alertCallback(alert);
    }
    
    // Also log to serial
    const char* severityStr = (severity == SYSTEM_SEVERITY_LOW) ? "LOW" :
                             (severity == SYSTEM_SEVERITY_MEDIUM) ? "MEDIUM" : "HIGH";
    
    Serial.printf("SYSTEM ALERT [%s] %s: %s\n", severityStr, component, message);
}

// Compatibility functions
void system_monitor_setup() {
    g_systemMonitor.begin();
}

void system_monitor_loop() {
    g_systemMonitor.loop();
}

SystemStats system_get_stats() {
    return g_systemMonitor.getSystemStats();
}

void system_log_error(const char* component, const char* error) {
    g_systemMonitor.logError(component, error);
}

void system_log_warning(const char* component, const char* warning) {
    g_systemMonitor.logWarning(component, warning);
}