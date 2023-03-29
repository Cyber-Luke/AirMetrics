/**
 * @file system_monitor.h
 * @brief System health monitoring and diagnostics
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#ifndef SYSTEM_MONITOR_H
#define SYSTEM_MONITOR_H

#include <Arduino.h>

/**
 * @brief System monitor error codes
 */
enum SystemError {
    SYSTEM_OK = 0,
    SYSTEM_ERROR_LOW_MEMORY = -1,
    SYSTEM_ERROR_WATCHDOG = -2,
    SYSTEM_ERROR_TEMPERATURE = -3,
    SYSTEM_ERROR_BATTERY_LOW = -4
};

/**
 * @brief System health structure
 */
struct SystemHealth {
    uint32_t free_heap;         ///< Free heap memory in bytes
    uint32_t min_free_heap;     ///< Minimum free heap since last reset
    float cpu_temperature;      ///< CPU temperature in Celsius
    float battery_voltage;      ///< Battery voltage
    int battery_level;          ///< Battery level percentage
    uint32_t uptime_seconds;    ///< System uptime in seconds
    uint32_t reset_count;       ///< Number of resets since power-on
    bool watchdog_triggered;    ///< Watchdog timer status
};

class SystemMonitor {
public:
    SystemMonitor();
    ~SystemMonitor();
    
    SystemError begin();
    void loop();
    
    SystemHealth getSystemHealth() const;
    int getBatteryLevel() const;
    float getBatteryVoltage() const;
    uint32_t getFreeHeap() const;
    float getCPUTemperature() const;
    
    void feedWatchdog();
    void enableWatchdog(uint32_t timeout_ms);
    void disableWatchdog();
    
private:
    SystemHealth m_health;
    uint32_t m_startTime;
    uint32_t m_lastUpdate;
    bool m_watchdogEnabled;
    
    void updateBatteryStatus();
    void updateMemoryStatus();
    void updateTemperature();
};

extern SystemMonitor g_systemMonitor;

#endif // SYSTEM_MONITOR_H