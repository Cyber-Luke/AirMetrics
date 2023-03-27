/**
 * @file display_manager.h
 * @brief Enhanced OLED display management for AirMetrics
 * 
 * This module provides a comprehensive display management system with
 * different screens, animations, and status indicators.
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>

/**
 * @brief Display screen types
 */
enum DisplayScreen {
    SCREEN_SPLASH,          ///< Startup splash screen
    SCREEN_MAIN,            ///< Main sensor data display
    SCREEN_STATUS,          ///< System status information
    SCREEN_NETWORK,         ///< Network connection status
    SCREEN_ERROR,           ///< Error messages
    SCREEN_OFF              ///< Display turned off
};

/**
 * @brief Display update modes
 */
enum DisplayMode {
    DISPLAY_MODE_NORMAL,    ///< Normal update frequency
    DISPLAY_MODE_FAST,      ///< Fast updates during activity
    DISPLAY_MODE_SLOW,      ///< Slow updates to save power
    DISPLAY_MODE_ONCE       ///< Update only once
};

/**
 * @brief System status for display
 */
struct DisplayStatus {
    bool lorawan_connected;
    bool gps_fix;
    bool sensor_ok;
    int wifi_strength;      // -100 to 0 dBm
    int battery_level;      // 0-100%
    unsigned long uptime;   // seconds
};

/**
 * @brief Sensor data for display
 */
struct DisplayData {
    float temperature;      // °C
    float humidity;         // %
    float pressure;         // hPa
    float air_quality;      // AQI
    bool data_valid;
    unsigned long timestamp;
};

class DisplayManager {
public:
    /**
     * @brief Constructor
     */
    DisplayManager();
    
    /**
     * @brief Destructor
     */
    ~DisplayManager();
    
    /**
     * @brief Initialize display
     * @return true if successful
     */
    bool begin();
    
    /**
     * @brief Update display (call in main loop)
     */
    void loop();
    
    /**
     * @brief Set current screen
     * @param screen Screen type to display
     * @param mode Update mode
     */
    void setScreen(DisplayScreen screen, DisplayMode mode = DISPLAY_MODE_NORMAL);
    
    /**
     * @brief Update sensor data on display
     * @param data Sensor data structure
     */
    void updateSensorData(const DisplayData& data);
    
    /**
     * @brief Update system status on display
     * @param status System status structure
     */
    void updateSystemStatus(const DisplayStatus& status);
    
    /**
     * @brief Show error message
     * @param error Error message (max 64 characters)
     * @param duration Duration to show error in ms
     */
    void showError(const char* error, unsigned long duration = 3000);
    
    /**
     * @brief Show progress bar
     * @param title Progress title
     * @param progress Progress value (0-100)
     */
    void showProgress(const char* title, int progress);
    
    /**
     * @brief Clear display
     */
    void clear();
    
    /**
     * @brief Turn display on/off
     * @param on true to turn on, false to turn off
     */
    void setPower(bool on);
    
    /**
     * @brief Set display brightness
     * @param brightness Brightness level (0-255)
     */
    void setBrightness(uint8_t brightness);
    
    /**
     * @brief Set display rotation
     * @param rotation Rotation (0, 90, 180, 270 degrees)
     */
    void setRotation(int rotation);
    
    /**
     * @brief Check if display is available
     * @return true if display is working
     */
    bool isAvailable() const;
    
    /**
     * @brief Get current screen
     * @return Current DisplayScreen
     */
    DisplayScreen getCurrentScreen() const;
    
    /**
     * @brief Enable/disable screen saver
     * @param enable Enable screen saver
     * @param timeout Timeout in seconds before screen saver activates
     */
    void setScreenSaver(bool enable, unsigned long timeout = 60);

private:
    DisplayScreen m_currentScreen;
    DisplayScreen m_previousScreen;
    DisplayMode m_updateMode;
    DisplayData m_sensorData;
    DisplayStatus m_systemStatus;
    
    bool m_initialized;
    bool m_powerOn;
    unsigned long m_lastUpdate;
    unsigned long m_updateInterval;
    unsigned long m_lastActivity;
    unsigned long m_screenSaverTimeout;
    bool m_screenSaverEnabled;
    
    // Error display
    char m_errorMessage[65];
    unsigned long m_errorShowTime;
    unsigned long m_errorDuration;
    bool m_showingError;
    
    // Progress display
    char m_progressTitle[33];
    int m_progressValue;
    bool m_showingProgress;
    
    // Animation state
    int m_animationFrame;
    unsigned long m_lastAnimationUpdate;
    
    // Private methods
    void drawSplashScreen();
    void drawMainScreen();
    void drawStatusScreen();
    void drawNetworkScreen();
    void drawErrorScreen();
    void drawProgressScreen();
    
    void drawHeader();
    void drawFooter();
    void drawStatusIcons();
    void drawSensorValues();
    void drawNetworkInfo();
    void drawSystemInfo();
    
    void updateAnimation();
    void resetActivity();
    
    // Utility methods
    void drawCenteredText(int y, const char* text);
    void drawProgressBar(int x, int y, int width, int height, int progress);
    void drawIcon(int x, int y, const char* icon);
    void formatValue(char* buffer, float value, const char* unit, int decimals = 1);
    void formatTime(char* buffer, unsigned long seconds);
    
    // Hardware-specific methods
    void initializeHardware();
    void updateHardware();
};

// Global instance
extern DisplayManager g_displayManager;

// Helper functions for backward compatibility
void setup_display();
void display_thp(float temperature, float humidity, float pressure);
void display_status(const char* status);
void clear_display();

#endif // DISPLAY_MANAGER_H