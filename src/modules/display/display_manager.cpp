/**
 * @file display_manager.cpp
 * @brief Display management implementation
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#include "display_manager.h"
#include <Wire.h>
#include "../../config/config.h"

DisplayManager g_displayManager;

// Font size definitions
#define FONT_SIZE_SMALL   1
#define FONT_SIZE_MEDIUM  2
#define FONT_SIZE_LARGE   3

DisplayManager::DisplayManager() 
    : m_display(nullptr)
    , m_initialized(false)
    , m_currentPage(DISPLAY_PAGE_STATUS)
    , m_lastUpdate(0)
    , m_autoScrollInterval(AUTO_SCROLL_INTERVAL)
    , m_brightness(255)
    , m_isOn(true)
    , m_autoScroll(true)
    , m_totalPages(4) {
    
    memset(&m_sensorData, 0, sizeof(m_sensorData));
    memset(&m_networkData, 0, sizeof(m_networkData));
    memset(&m_systemData, 0, sizeof(m_systemData));
    
    strcpy(m_statusMessage, "Initializing...");
}

DisplayManager::~DisplayManager() {
    if (m_display) {
        delete m_display;
    }
}

DisplayError DisplayManager::begin() {
    // Initialize I2C for display
    Wire.begin(DISPLAY_SDA_PIN, DISPLAY_SCL_PIN);
    
    // Create display object
    m_display = new Adafruit_SSD1306(DISPLAY_WIDTH, DISPLAY_HEIGHT, &Wire, DISPLAY_RESET_PIN);
    
    if (!m_display) {
        Serial.println("Display: Failed to create display object");
        return DISPLAY_ERROR_INIT_FAILED;
    }
    
    // Initialize display
    if (!m_display->begin(SSD1306_SWITCHCAPVCC, DISPLAY_ADDRESS)) {
        Serial.println("Display: SSD1306 allocation failed");
        delete m_display;
        m_display = nullptr;
        return DISPLAY_ERROR_INIT_FAILED;
    }
    
    // Initial display setup
    m_display->clearDisplay();
    m_display->setTextSize(FONT_SIZE_MEDIUM);
    m_display->setTextColor(SSD1306_WHITE);
    m_display->setCursor(0, 0);
    m_display->println("AirMetrics");
    m_display->setTextSize(FONT_SIZE_SMALL);
    m_display->println("Starting up...");
    m_display->display();
    
    m_initialized = true;
    m_lastUpdate = millis();
    
    Serial.println("Display: Initialized successfully");
    return DISPLAY_OK;
}

void DisplayManager::loop() {
    if (!m_initialized || !m_display) return;
    
    unsigned long currentTime = millis();
    
    // Auto-scroll pages if enabled
    if (m_autoScroll && (currentTime - m_lastUpdate) >= m_autoScrollInterval) {
        nextPage();
        m_lastUpdate = currentTime;
    }
}

DisplayError DisplayManager::showPage(DisplayPage page) {
    if (!m_initialized || !m_display) {
        return DISPLAY_ERROR_NOT_INITIALIZED;
    }
    
    m_currentPage = page;
    m_lastUpdate = millis();
    
    m_display->clearDisplay();
    
    switch (page) {
        case DISPLAY_PAGE_STATUS:
            drawStatusPage();
            break;
            
        case DISPLAY_PAGE_SENSORS:
            drawSensorPage();
            break;
            
        case DISPLAY_PAGE_NETWORK:
            drawNetworkPage();
            break;
            
        case DISPLAY_PAGE_SYSTEM:
            drawSystemPage();
            break;
            
        default:
            drawStatusPage();
            break;
    }
    
    m_display->display();
    return DISPLAY_OK;
}

DisplayError DisplayManager::updateSensorData(const SensorData& data) {
    m_sensorData = data;
    
    // If currently showing sensor page, update immediately
    if (m_currentPage == DISPLAY_PAGE_SENSORS) {
        return showPage(DISPLAY_PAGE_SENSORS);
    }
    
    return DISPLAY_OK;
}

DisplayError DisplayManager::updateNetworkData(const NetworkData& data) {
    m_networkData = data;
    
    // If currently showing network page, update immediately
    if (m_currentPage == DISPLAY_PAGE_NETWORK) {
        return showPage(DISPLAY_PAGE_NETWORK);
    }
    
    return DISPLAY_OK;
}

DisplayError DisplayManager::updateSystemData(const SystemData& data) {
    m_systemData = data;
    
    // If currently showing system page, update immediately
    if (m_currentPage == DISPLAY_PAGE_SYSTEM) {
        return showPage(DISPLAY_PAGE_SYSTEM);
    }
    
    return DISPLAY_OK;
}

DisplayError DisplayManager::setStatusMessage(const char* message) {
    if (!message) return DISPLAY_ERROR_INVALID_PARAMS;
    
    strncpy(m_statusMessage, message, sizeof(m_statusMessage) - 1);
    m_statusMessage[sizeof(m_statusMessage) - 1] = '\0';
    
    // If currently showing status page, update immediately
    if (m_currentPage == DISPLAY_PAGE_STATUS) {
        return showPage(DISPLAY_PAGE_STATUS);
    }
    
    return DISPLAY_OK;
}

void DisplayManager::nextPage() {
    m_currentPage = (DisplayPage)((m_currentPage + 1) % m_totalPages);
    showPage(m_currentPage);
}

void DisplayManager::previousPage() {
    m_currentPage = (DisplayPage)((m_currentPage - 1 + m_totalPages) % m_totalPages);
    showPage(m_currentPage);
}

DisplayError DisplayManager::setBrightness(uint8_t brightness) {
    if (!m_initialized || !m_display) {
        return DISPLAY_ERROR_NOT_INITIALIZED;
    }
    
    m_brightness = brightness;
    
    // SSD1306 doesn't have built-in brightness control
    // This would need to be implemented with PWM on VCC if needed
    
    return DISPLAY_OK;
}

DisplayError DisplayManager::setAutoScroll(bool enable, uint32_t interval_ms) {
    m_autoScroll = enable;
    m_autoScrollInterval = interval_ms;
    
    if (enable) {
        m_lastUpdate = millis();
    }
    
    return DISPLAY_OK;
}

DisplayError DisplayManager::turnOn() {
    if (!m_initialized || !m_display) {
        return DISPLAY_ERROR_NOT_INITIALIZED;
    }
    
    m_display->ssd1306_command(SSD1306_DISPLAYON);
    m_isOn = true;
    
    return DISPLAY_OK;
}

DisplayError DisplayManager::turnOff() {
    if (!m_initialized || !m_display) {
        return DISPLAY_ERROR_NOT_INITIALIZED;
    }
    
    m_display->ssd1306_command(SSD1306_DISPLAYOFF);
    m_isOn = false;
    
    return DISPLAY_OK;
}

DisplayError DisplayManager::clear() {
    if (!m_initialized || !m_display) {
        return DISPLAY_ERROR_NOT_INITIALIZED;
    }
    
    m_display->clearDisplay();
    m_display->display();
    
    return DISPLAY_OK;
}

DisplayPage DisplayManager::getCurrentPage() const {
    return m_currentPage;
}

bool DisplayManager::isInitialized() const {
    return m_initialized;
}

void DisplayManager::drawStatusPage() {
    // Header
    m_display->setTextSize(FONT_SIZE_MEDIUM);
    m_display->setCursor(0, 0);
    m_display->println("AirMetrics");
    
    // Status message
    m_display->setTextSize(FONT_SIZE_SMALL);
    m_display->setCursor(0, 20);
    m_display->println(m_statusMessage);
    
    // Quick status indicators
    m_display->setCursor(0, 35);
    m_display->printf("WiFi: %s", m_networkData.wifi_connected ? "OK" : "---");
    
    m_display->setCursor(0, 45);
    m_display->printf("LoRa: %s", m_networkData.lorawan_joined ? "OK" : "---");
    
    m_display->setCursor(0, 55);
    m_display->printf("Uptime: %luh", m_systemData.uptime_hours);
    
    // Page indicator
    drawPageIndicator();
}

void DisplayManager::drawSensorPage() {
    // Header
    m_display->setTextSize(FONT_SIZE_SMALL);
    m_display->setCursor(0, 0);
    m_display->println("Sensor Data");
    
    // Temperature
    m_display->setCursor(0, 15);
    if (m_sensorData.temperature > -100) {
        m_display->printf("Temp: %.1f C", m_sensorData.temperature);
    } else {
        m_display->print("Temp: ---");
    }
    
    // Humidity
    m_display->setCursor(0, 25);
    if (m_sensorData.humidity >= 0) {
        m_display->printf("Hum:  %.1f %%", m_sensorData.humidity);
    } else {
        m_display->print("Hum:  ---");
    }
    
    // Pressure
    m_display->setCursor(0, 35);
    if (m_sensorData.pressure > 0) {
        m_display->printf("Pres: %.0f hPa", m_sensorData.pressure);
    } else {
        m_display->print("Pres: ---");
    }
    
    // Air Quality
    m_display->setCursor(0, 45);
    if (m_sensorData.air_quality >= 0) {
        m_display->printf("AQ:   %d %%", (int)m_sensorData.air_quality);
    } else {
        m_display->print("AQ:   ---");
    }
    
    // Gas resistance (BME680)
    m_display->setCursor(0, 55);
    if (m_sensorData.gas_resistance > 0) {
        m_display->printf("Gas:  %.0f Ohm", m_sensorData.gas_resistance);
    } else {
        m_display->print("Gas:  ---");
    }
    
    drawPageIndicator();
}

void DisplayManager::drawNetworkPage() {
    // Header
    m_display->setTextSize(FONT_SIZE_SMALL);
    m_display->setCursor(0, 0);
    m_display->println("Network Status");
    
    // WiFi Status
    m_display->setCursor(0, 15);
    m_display->printf("WiFi: %s", m_networkData.wifi_connected ? "Connected" : "Disconnected");
    
    if (m_networkData.wifi_connected) {
        m_display->setCursor(0, 25);
        m_display->printf("RSSI: %d dBm", m_networkData.wifi_rssi);
    }
    
    // LoRaWAN Status
    m_display->setCursor(0, 35);
    m_display->printf("LoRa: %s", m_networkData.lorawan_joined ? "Joined" : "Not joined");
    
    if (m_networkData.lorawan_joined) {
        m_display->setCursor(0, 45);
        m_display->printf("RSSI: %d dBm", m_networkData.lorawan_rssi);
        
        m_display->setCursor(0, 55);
        m_display->printf("Msgs: %d", m_networkData.messages_sent);
    }
    
    drawPageIndicator();
}

void DisplayManager::drawSystemPage() {
    // Header
    m_display->setTextSize(FONT_SIZE_SMALL);
    m_display->setCursor(0, 0);
    m_display->println("System Info");
    
    // Uptime
    m_display->setCursor(0, 15);
    m_display->printf("Uptime: %luh %lum", 
                     m_systemData.uptime_hours, 
                     m_systemData.uptime_minutes % 60);
    
    // Free heap
    m_display->setCursor(0, 25);
    m_display->printf("Heap: %lu KB", m_systemData.free_heap / 1024);
    
    // CPU usage
    m_display->setCursor(0, 35);
    m_display->printf("CPU: %d %%", m_systemData.cpu_usage);
    
    // Last error
    m_display->setCursor(0, 45);
    if (strlen(m_systemData.last_error) > 0) {
        m_display->printf("Err: %.10s", m_systemData.last_error);
    } else {
        m_display->print("Err: None");
    }
    
    // Version
    m_display->setCursor(0, 55);
    m_display->printf("Ver: %s", VERSION_STRING);
    
    drawPageIndicator();
}

void DisplayManager::drawPageIndicator() {
    // Draw page dots at bottom
    int dotSpacing = 8;
    int startX = (DISPLAY_WIDTH - (m_totalPages * dotSpacing)) / 2;
    int y = DISPLAY_HEIGHT - 5;
    
    for (int i = 0; i < m_totalPages; i++) {
        int x = startX + (i * dotSpacing);
        if (i == m_currentPage) {
            m_display->fillCircle(x, y, 2, SSD1306_WHITE);
        } else {
            m_display->drawCircle(x, y, 2, SSD1306_WHITE);
        }
    }
}

// Compatibility functions
void display_setup() {
    g_displayManager.begin();
}

void display_loop() {
    g_displayManager.loop();
}

void display_show_sensor_data(float temp, float hum, float press, float aq) {
    SensorData data = {
        .temperature = temp,
        .humidity = hum,
        .pressure = press,
        .air_quality = aq,
        .gas_resistance = 0,
        .valid = true
    };
    g_displayManager.updateSensorData(data);
}

void display_show_status(const char* message) {
    g_displayManager.setStatusMessage(message);
}