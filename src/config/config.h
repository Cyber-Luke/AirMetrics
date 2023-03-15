/**
 * @file config.h - IMPROVED VERSION
 * @brief Enhanced central configuration management for AirMetrics
 * 
 * This file contains all configurable parameters and hardware definitions
 * for the AirMetrics system with improved type safety and validation.
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.2.0
 * @date 2025-09-29
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <chrono>
#include <type_traits>

// === FIRMWARE INFORMATION ===
namespace AirMetrics::Info {
    constexpr const char* VERSION = "1.2.0";
    constexpr const char* BUILD_DATE = __DATE__ " " __TIME__;
    constexpr const char* PROJECT_NAME = "AirMetrics";
    constexpr const char* MANUFACTURER = "DHBW Stuttgart";
    constexpr uint32_t API_VERSION = 2; // For compatibility checking
}

// === HARDWARE CONFIGURATION ===
namespace AirMetrics::Hardware {
    
    // Board type enum for type safety
    enum class BoardType : uint8_t {
        HeltecWiFiKit32 = 1,
        HeltecWiFiLoRa32V2 = 2,
        HeltecWirelessStick = 3
    };
    
    // Compile-time board selection
    #if defined(BOARD_HELTEC_WIFI_LORA_32_V2)
        constexpr BoardType BOARD_TYPE = BoardType::HeltecWiFiLoRa32V2;
    #elif defined(BOARD_HELTEC_WIFI_KIT_32)
        constexpr BoardType BOARD_TYPE = BoardType::HeltecWiFiKit32;
    #elif defined(BOARD_HELTEC_WIRELESS_STICK)
        constexpr BoardType BOARD_TYPE = BoardType::HeltecWirelessStick;
    #else
        #error "No board type defined! Please define a board type."
    #endif
    
    // Type-safe pin definitions
    struct PinConfig {
        // LoRa pins (constexpr for compile-time optimization)
        static constexpr uint8_t LORA_SCK = 5;
        static constexpr uint8_t LORA_MISO = 19;
        static constexpr uint8_t LORA_MOSI = 27;
        static constexpr uint8_t LORA_CS = 18;
        static constexpr uint8_t LORA_RST = 14;
        static constexpr uint8_t LORA_DIO0 = 26;
        static constexpr uint8_t LORA_DIO1 = 35;
        static constexpr uint8_t LORA_DIO2 = 34;
        
        // Display pins
        static constexpr uint8_t OLED_RST = 16;
        static constexpr uint8_t OLED_SCL = 15;
        static constexpr uint8_t OLED_SDA = 4;
        static constexpr uint8_t OLED_POWER = 25;
        
        // I2C for sensors
        static constexpr uint8_t I2C_SDA = 21;
        static constexpr uint8_t I2C_SCL = 22;
        static constexpr uint32_t I2C_FREQUENCY = 100000; // 100kHz
        
        // GPS UART
        static constexpr uint8_t GPS_RX = 23;
        static constexpr uint8_t GPS_TX = 17;
        
        // Additional pins
        static constexpr uint8_t LED_BUILTIN = 25;
        static constexpr uint8_t BUTTON_BUILTIN = 0;
        static constexpr uint8_t BATTERY_ADC = 37;
        
        // Validation functions
        static constexpr bool isValidPin(uint8_t pin) {
            return pin < 40; // ESP32 has max 39 GPIO pins
        }
        
        static constexpr bool isPWMCapable(uint8_t pin) {
            // ESP32 PWM-capable pins
            return pin != LORA_MISO && pin != LORA_MOSI; // Simplified check
        }
    };
}

// === SENSOR CONFIGURATION ===
namespace AirMetrics::Sensors {
    
    // Sensor types with explicit underlying type
    enum class Type : uint8_t {
        None = 0,
        BME280 = 1,
        BME680 = 2,
        DHT11 = 3,
        DHT22 = 4
    };
    
    // I2C addresses as enum class for type safety
    enum class I2CAddress : uint8_t {
        BME280_PRIMARY = 0x77,
        BME280_SECONDARY = 0x76,
        BME680_PRIMARY = 0x77,
        BME680_SECONDARY = 0x76
    };
    
    // DHT configuration
    struct DHTConfig {
        static constexpr uint8_t TYPE = 11; // DHT11
        static constexpr uint8_t PIN = 12;
    };
    
    // Timing configuration with type-safe chrono
    struct Timing {
        static constexpr auto READ_INTERVAL = std::chrono::milliseconds{2000};
        static constexpr auto ERROR_RETRY_INTERVAL = std::chrono::seconds{5};
        static constexpr uint8_t AVERAGING_SAMPLES = 5;
        static constexpr uint8_t MAX_CONSECUTIVE_ERRORS = 5;
    };
    
    // Physical ranges with units
    struct PhysicalLimits {
        struct Temperature {
            static constexpr float MIN_CELSIUS = -40.0f;
            static constexpr float MAX_CELSIUS = 85.0f;
            static constexpr float CALIBRATION_OFFSET = 0.0f;
        };
        
        struct Humidity {
            static constexpr float MIN_PERCENT = 0.0f;
            static constexpr float MAX_PERCENT = 100.0f;
            static constexpr float CALIBRATION_OFFSET = 0.0f;
        };
        
        struct Pressure {
            static constexpr float MIN_HPA = 300.0f;
            static constexpr float MAX_HPA = 1100.0f;
            static constexpr float CALIBRATION_OFFSET = 0.0f;
        };
    };
    
    // Validation functions
    constexpr bool isValidTemperature(float temp) {
        return temp >= PhysicalLimits::Temperature::MIN_CELSIUS && 
               temp <= PhysicalLimits::Temperature::MAX_CELSIUS;
    }
    
    constexpr bool isValidHumidity(float humidity) {
        return humidity >= PhysicalLimits::Humidity::MIN_PERCENT && 
               humidity <= PhysicalLimits::Humidity::MAX_PERCENT;
    }
    
    constexpr bool isValidPressure(float pressure) {
        return pressure >= PhysicalLimits::Pressure::MIN_HPA && 
               pressure <= PhysicalLimits::Pressure::MAX_HPA;
    }
}

// === LORAWAN CONFIGURATION ===
namespace AirMetrics::LoRaWAN {
    
    // LoRaWAN region enum
    enum class Region : uint8_t {
        EU868 = 1,
        US915 = 2,
        AS923 = 3,
        AU915 = 4
    };
    
    constexpr Region REGION = Region::EU868;
    
    // Transmission configuration
    struct Transmission {
        static constexpr auto INTERVAL = std::chrono::minutes{5}; // 5 minutes default
        static constexpr uint8_t PORT = 1;
        static constexpr uint8_t MAX_RETRIES = 3;
        static constexpr auto TIMEOUT = std::chrono::seconds{30};
        static constexpr auto JOIN_TIMEOUT = std::chrono::minutes{1};
    };
    
    // Radio configuration
    struct Radio {
        static constexpr bool ADR_ENABLED = true;
        static constexpr uint8_t INITIAL_DATARATE = 5; // SF7/125kHz
        static constexpr uint8_t INITIAL_TXPOWER = 14; // 14 dBm
    };
    
    // Payload configuration
    struct Payload {
        static constexpr uint8_t MAX_SIZE = 51; // Maximum payload size
        static constexpr int16_t OFFSET = 500; // Offset for negative values
    };
    
    // Validation
    constexpr bool isValidPort(uint8_t port) {
        return port >= 1 && port <= 223;
    }
    
    constexpr bool isValidPayloadSize(size_t size) {
        return size <= Payload::MAX_SIZE;
    }
}

// === DISPLAY CONFIGURATION ===
namespace AirMetrics::Display {
    
    enum class Type : uint8_t {
        SSD1306_128x64 = 1,
        SSD1306_128x32 = 2,
        SSD1327_128x128 = 3
    };
    
    constexpr Type DISPLAY_TYPE = Type::SSD1306_128x64;
    
    struct Timing {
        static constexpr auto UPDATE_INTERVAL = std::chrono::seconds{1};
        static constexpr auto SCREENSAVER_TIMEOUT = std::chrono::minutes{1};
        static constexpr uint8_t BRIGHTNESS = 128; // 0-255
    };
    
    struct ScreenDuration {
        static constexpr auto SPLASH = std::chrono::seconds{3};
        static constexpr auto ERROR = std::chrono::seconds{5};
        static constexpr auto STATUS = std::chrono::seconds{10};
    };
}

// === GPS CONFIGURATION ===
namespace AirMetrics::GPS {
    
    struct UART {
        static constexpr uint32_t BAUD_RATE = 9600;
        static constexpr auto TIMEOUT = std::chrono::seconds{5};
    };
    
    struct Fix {
        static constexpr auto TIMEOUT = std::chrono::minutes{1};
        static constexpr auto UPDATE_INTERVAL = std::chrono::seconds{5};
        static constexpr uint8_t MIN_SATELLITES = 4;
    };
}

// === SYSTEM CONFIGURATION ===
namespace AirMetrics::System {
    
    struct Serial {
        static constexpr uint32_t BAUD_RATE = 115200;
        static constexpr auto TIMEOUT = std::chrono::seconds{1};
    };
    
    struct Watchdog {
        static constexpr bool ENABLED = true;
        static constexpr auto TIMEOUT = std::chrono::seconds{30};
    };
    
    struct Memory {
        static constexpr size_t MIN_FREE_HEAP_BYTES = 10000;
        static constexpr auto CHECK_INTERVAL = std::chrono::minutes{1};
    };
    
    struct Health {
        static constexpr auto CHECK_INTERVAL = std::chrono::seconds{30};
        static constexpr uint8_t MAX_CONSECUTIVE_ERRORS = 10;
    };
}

// === POWER MANAGEMENT ===
namespace AirMetrics::Power {
    
    struct Battery {
        static constexpr bool ADC_ENABLED = true;
        static constexpr float LOW_VOLTAGE_THRESHOLD = 3.3f;
        static constexpr auto CHECK_INTERVAL = std::chrono::minutes{1};
    };
    
    struct Sleep {
        static constexpr bool DEEP_SLEEP_ENABLED = false;
        static constexpr bool LIGHT_SLEEP_ENABLED = false;
        static constexpr auto DURATION = std::chrono::seconds{30};
    };
}

// === DEBUGGING ===
namespace AirMetrics::Debug {
    
    enum class Level : uint8_t {
        None = 0,
        Error = 1,
        Warning = 2,
        Info = 3,
        Debug = 4,
        Verbose = 5
    };
    
    constexpr Level LEVEL = Level::Info;
    
    struct Features {
        static constexpr bool MEMORY_USAGE = true;
        static constexpr bool TIMING = true;
        static constexpr bool LORAWAN = true;
        static constexpr bool SENSORS = true;
        static constexpr bool DISPLAY = false;
    };
}

// === FEATURE FLAGS ===
namespace AirMetrics::Features {
    
    // Compile-time feature flags
    constexpr bool LORAWAN = true;
    constexpr bool GPS = true;
    constexpr bool DISPLAY = true;
    constexpr bool RTC = true;
    constexpr bool WEB_CONFIG = false;
    constexpr bool OTA_UPDATE = false;
    constexpr bool SD_LOGGING = false;
    constexpr bool BLUETOOTH = false;
    
    // Feature validation at compile time
    static_assert(LORAWAN || GPS || DISPLAY, "At least one major feature must be enabled");
}

// === UTILITY FUNCTIONS ===
namespace AirMetrics::Utils {
    
    // Convert chrono durations to milliseconds
    template<typename Duration>
    constexpr uint32_t toMilliseconds(Duration duration) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
    }
    
    // Convert chrono durations to seconds
    template<typename Duration>
    constexpr uint32_t toSeconds(Duration duration) {
        return std::chrono::duration_cast<std::chrono::seconds>(duration).count();
    }
    
    // Safe array size calculation
    template<typename T, size_t N>
    constexpr size_t arraySize(const T (&)[N]) {
        return N;
    }
    
    // Type-safe min/max
    template<typename T>
    constexpr const T& min(const T& a, const T& b) {
        return (a < b) ? a : b;
    }
    
    template<typename T>
    constexpr const T& max(const T& a, const T& b) {
        return (a > b) ? a : b;
    }
    
    // Clamp function with type safety
    template<typename T>
    constexpr const T& clamp(const T& value, const T& min_val, const T& max_val) {
        return min(max(value, min_val), max_val);
    }
}

// === COMPILE-TIME VALIDATION ===
namespace AirMetrics::Validation {
    
    // Validate configuration at compile time
    static_assert(LoRaWAN::Transmission::INTERVAL >= std::chrono::seconds{30}, 
                  "LoRaWAN transmission interval must be at least 30 seconds for duty cycle compliance");
    
    static_assert(Debug::LEVEL <= Debug::Level::Verbose, 
                  "Invalid debug level");
    
    static_assert(Hardware::PinConfig::isValidPin(Hardware::PinConfig::LED_BUILTIN), 
                  "Invalid LED pin number");
    
    static_assert(LoRaWAN::isValidPort(LoRaWAN::Transmission::PORT), 
                  "Invalid LoRaWAN port number");
    
    // Ensure reasonable memory limits
    static_assert(System::Memory::MIN_FREE_HEAP_BYTES >= 5000, 
                  "Minimum free heap should be at least 5KB");
}

// === BACKWARD COMPATIBILITY (DEPRECATED) ===
// These definitions are kept for backward compatibility but should not be used in new code
#ifdef ENABLE_LEGACY_DEFINES
    #warning "Legacy defines are deprecated. Please use the new namespace-based configuration."
    
    #define FIRMWARE_VERSION AirMetrics::Info::VERSION
    #define SENSOR_READ_INTERVAL_MS AirMetrics::Utils::toMilliseconds(AirMetrics::Sensors::Timing::READ_INTERVAL)
    #define LORAWAN_TX_INTERVAL_SEC AirMetrics::Utils::toSeconds(AirMetrics::LoRaWAN::Transmission::INTERVAL)
    #define DEBUG_LEVEL static_cast<int>(AirMetrics::Debug::LEVEL)
#endif

#endif // CONFIG_H