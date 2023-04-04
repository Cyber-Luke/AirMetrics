/**
 * @file main_improved.cpp
 * @brief AirMetrics ESP32 LoRaWAN Gateway - Improved Main Application
 * 
 * This is an improved version of the main application file for the AirMetrics 
 * IoT air quality monitoring system with better architecture, error handling,
 * and maintainability.
 * 
 * Key Improvements:
 * - Event-driven architecture with Observer pattern
 * - RAII resource management
 * - Type-safe configuration
 * - Better error handling and recovery
 * - Modular task scheduling
 * - Comprehensive logging
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.2.0
 * @date 2025-09-29
 */

#include <Arduino.h>
#include <memory>
#include <chrono>

// Enhanced configuration
#include "config/config.h"

// Core modules with improved interfaces
#include "modules/sensors/sensor_manager.h"
#include "modules/communication/lorawan_manager.h"
#include "modules/display/display_manager.h"
#include "modules/utils/system_monitor.h"
#include "modules/utils/logger.h"

// New architectural components
#include "core/event_bus.h"
#include "core/service_container.h"
#include "core/task_scheduler.h"
#include "patterns/state_machine.h"

// Hardware abstraction
#include "hal/heltecv2.h"

using namespace AirMetrics;
using namespace std::chrono;

// ============================================================================
// APPLICATION STATE MACHINE
// ============================================================================

enum class AppState : uint8_t {
    Initializing,
    Running,
    Error,
    Recovery,
    Shutdown
};

class ApplicationStateMachine {
public:
    AppState getCurrentState() const { return m_currentState; }
    
    void transition(AppState newState) {
        if (isValidTransition(m_currentState, newState)) {
            onStateExit(m_currentState);
            AppState oldState = m_currentState;
            m_currentState = newState;
            onStateEnter(m_currentState);
            
            Logger::info("State transition: {} -> {}", 
                        stateToString(oldState), stateToString(newState));
        } else {
            Logger::warning("Invalid state transition: {} -> {}", 
                           stateToString(m_currentState), stateToString(newState));
        }
    }
    
    void handleError(const std::string& error) {
        Logger::error("Application error: {}", error);
        m_errorCount++;
        
        if (m_errorCount >= System::Health::MAX_CONSECUTIVE_ERRORS) {
            transition(AppState::Error);
        } else {
            transition(AppState::Recovery);
        }
    }
    
    void resetErrorCount() { m_errorCount = 0; }
    uint32_t getErrorCount() const { return m_errorCount; }

private:
    AppState m_currentState = AppState::Initializing;
    uint32_t m_errorCount = 0;
    
    bool isValidTransition(AppState from, AppState to) {
        // Define valid state transitions
        switch (from) {
            case AppState::Initializing:
                return to == AppState::Running || to == AppState::Error;
            case AppState::Running:
                return to == AppState::Error || to == AppState::Recovery || to == AppState::Shutdown;
            case AppState::Error:
                return to == AppState::Recovery || to == AppState::Shutdown;
            case AppState::Recovery:
                return to == AppState::Running || to == AppState::Error;
            case AppState::Shutdown:
                return false; // No transitions from shutdown
        }
        return false;
    }
    
    void onStateEnter(AppState state) {
        switch (state) {
            case AppState::Running:
                resetErrorCount();
                break;
            case AppState::Error:
                // Stop all non-critical operations
                break;
            case AppState::Recovery:
                // Attempt to reinitialize failed components
                break;
            case AppState::Shutdown:
                // Cleanup and prepare for shutdown
                break;
            default:
                break;
        }
    }
    
    void onStateExit(AppState state) {
        // Cleanup actions when leaving a state
    }
    
    const char* stateToString(AppState state) {
        switch (state) {
            case AppState::Initializing: return "Initializing";
            case AppState::Running: return "Running";
            case AppState::Error: return "Error";
            case AppState::Recovery: return "Recovery";
            case AppState::Shutdown: return "Shutdown";
        }
        return "Unknown";
    }
};

// ============================================================================
// GLOBAL INSTANCES AND SERVICES
// ============================================================================

// Service container for dependency injection
static ServiceContainer g_services;

// Task scheduler for non-blocking operations
static TaskScheduler g_taskScheduler;

// Event bus for loose coupling
static EventBus g_eventBus;

// Application state machine
static ApplicationStateMachine g_appStateMachine;

// Application metrics
struct AppMetrics {
    steady_clock::time_point startTime;
    uint32_t sensorReadings = 0;
    uint32_t lorawanTransmissions = 0;
    uint32_t displayUpdates = 0;
    uint32_t totalErrors = 0;
    
    auto getUptime() const {
        return steady_clock::now() - startTime;
    }
};

static AppMetrics g_metrics;

// ============================================================================
// SERVICE INITIALIZATION
// ============================================================================

/**
 * @brief Initialize and register all services
 */
bool initializeServices() {
    Logger::info("Initializing services...");
    
    try {
        // Initialize logger first
        auto logger = std::make_unique<Logger>();
        if (!logger->initialize(Debug::LEVEL)) {
            Serial.println("Failed to initialize logger");
            return false;
        }
        g_services.registerService(std::move(logger));
        
        // Initialize system monitor
        auto systemMonitor = std::make_unique<SystemMonitor>();
        if (!systemMonitor->initialize()) {
            Logger::error("Failed to initialize system monitor");
            return false;
        }
        g_services.registerService(std::move(systemMonitor));
        
        // Initialize sensor manager
        auto sensorManager = std::make_unique<SensorManager>();
        auto sensorResult = sensorManager->initialize();
        if (sensorResult != SensorError::Ok) {
            Logger::error("Failed to initialize sensors: {}", 
                         sensorManager->getLastError());
            return false;
        }
        g_services.registerService(std::move(sensorManager));
        
        // Initialize display manager
        if constexpr (Features::DISPLAY) {
            auto displayManager = std::make_unique<DisplayManager>();
            if (!displayManager->initialize()) {
                Logger::warning("Failed to initialize display (non-critical)");
                // Display failure is not critical - continue
            } else {
                g_services.registerService(std::move(displayManager));
            }
        }
        
        // Initialize LoRaWAN manager
        if constexpr (Features::LORAWAN) {
            auto lorawanManager = std::make_unique<LoRaWANManager>();
            // Credentials should be loaded from secure storage or environment
            auto lorawanResult = lorawanManager->initialize();
            if (lorawanResult != LoRaWANError::Ok) {
                Logger::error("Failed to initialize LoRaWAN: {}", 
                             lorawanManager->getLastError());
                return false;
            }
            g_services.registerService(std::move(lorawanManager));
        }
        
        Logger::info("All services initialized successfully");
        return true;
        
    } catch (const std::exception& e) {
        Logger::error("Exception during service initialization: {}", e.what());
        return false;
    }
}

/**
 * @brief Configure event subscriptions between services
 */
void configureEventHandlers() {
    Logger::info("Configuring event handlers...");
    
    // Subscribe display to sensor events
    if (auto displayManager = g_services.getService<DisplayManager>()) {
        g_eventBus.subscribe<SensorDataEvent>([displayManager](const SensorDataEvent& event) {
            displayManager->updateSensorData(event.data);
            g_metrics.displayUpdates++;
        });
    }
    
    // Subscribe LoRaWAN to sensor events
    if (auto lorawanManager = g_services.getService<LoRaWANManager>()) {
        g_eventBus.subscribe<SensorDataEvent>([lorawanManager](const SensorDataEvent& event) {
            static auto lastTransmission = steady_clock::now();
            auto now = steady_clock::now();
            
            if (now - lastTransmission >= LoRaWAN::Transmission::INTERVAL) {
                if (lorawanManager->isConnected()) {
                    auto payload = encodePayload(event.data);
                    auto result = lorawanManager->transmit(LoRaWAN::Transmission::PORT, payload);
                    
                    if (result == LoRaWANError::Ok) {
                        g_metrics.lorawanTransmissions++;
                        lastTransmission = now;
                        Logger::info("Data transmitted successfully");
                    } else {
                        Logger::error("Failed to transmit data");
                        g_appStateMachine.handleError("LoRaWAN transmission failed");
                    }
                }
            }
        });
    }
    
    // Subscribe to error events
    g_eventBus.subscribe<ErrorEvent>([](const ErrorEvent& event) {
        g_metrics.totalErrors++;
        g_appStateMachine.handleError(event.message);
    });
    
    // Subscribe to system health events
    g_eventBus.subscribe<SystemHealthEvent>([](const SystemHealthEvent& event) {
        if (event.type == SystemHealthEvent::Type::LowMemory) {
            Logger::warning("Low memory detected: {} bytes free", event.freeHeap);
        }
    });
}

/**
 * @brief Schedule recurring tasks
 */
void scheduleRecurringTasks() {
    Logger::info("Scheduling recurring tasks...");
    
    // Schedule sensor readings
    g_taskScheduler.scheduleRepeating([&]() {
        if (g_appStateMachine.getCurrentState() != AppState::Running) {
            return;
        }
        
        auto sensorManager = g_services.getService<SensorManager>();
        if (sensorManager) {
            SensorReading reading;
            auto result = sensorManager->readSensors(reading);
            
            if (result == SensorError::Ok) {
                g_metrics.sensorReadings++;
                
                // Publish sensor data event
                SensorDataEvent event{
                    .data = reading,
                    .timestamp = system_clock::now(),
                    .source = sensorManager->getActiveSensorType()
                };
                g_eventBus.publish(event);
                
                Logger::debug("Sensor reading: T={:.1f}°C, H={:.1f}%, P={:.1f}hPa", 
                             reading.temperature, reading.humidity, reading.pressure);
            } else {
                Logger::error("Sensor reading failed: {}", sensorManager->getLastError());
                g_appStateMachine.handleError("Sensor reading failed");
            }
        }
    }, Sensors::Timing::READ_INTERVAL);
    
    // Schedule system health monitoring
    g_taskScheduler.scheduleRepeating([&]() {
        auto systemMonitor = g_services.getService<SystemMonitor>();
        if (systemMonitor) {
            auto health = systemMonitor->getSystemHealth();
            
            // Check memory
            if (health.freeHeap < System::Memory::MIN_FREE_HEAP_BYTES) {
                SystemHealthEvent event{
                    .type = SystemHealthEvent::Type::LowMemory,
                    .freeHeap = health.freeHeap
                };
                g_eventBus.publish(event);
            }
            
            // Reset watchdog
            if constexpr (System::Watchdog::ENABLED) {
                systemMonitor->feedWatchdog();
            }
        }
    }, System::Health::CHECK_INTERVAL);
    
    // Schedule display updates
    if constexpr (Features::DISPLAY) {
        g_taskScheduler.scheduleRepeating([&]() {
            auto displayManager = g_services.getService<DisplayManager>();
            if (displayManager) {
                // Update system status
                DisplayStatus status{
                    .state = g_appStateMachine.getCurrentState(),
                    .uptime = duration_cast<seconds>(g_metrics.getUptime()).count(),
                    .sensorReadings = g_metrics.sensorReadings,
                    .transmissions = g_metrics.lorawanTransmissions,
                    .errors = g_metrics.totalErrors
                };
                
                displayManager->updateSystemStatus(status);
                displayManager->refresh();
            }
        }, Display::Timing::UPDATE_INTERVAL);
    }
    
    // Schedule periodic error count reset
    g_taskScheduler.scheduleRepeating([&]() {
        if (g_appStateMachine.getCurrentState() == AppState::Running) {
            g_appStateMachine.resetErrorCount();
            Logger::info("Periodic error count reset");
        }
    }, minutes{10});
}

// ============================================================================
// PAYLOAD ENCODING
// ============================================================================

/**
 * @brief Encode sensor data for LoRaWAN transmission
 */
std::vector<uint8_t> encodePayload(const SensorReading& reading) {
    std::vector<uint8_t> payload(8);
    
    // Temperature with offset (to handle negative values)
    uint16_t tempEncoded = static_cast<uint16_t>(
        (reading.temperature + LoRaWAN::Payload::OFFSET) * 100);
    payload[0] = (tempEncoded >> 8) & 0xFF;
    payload[1] = tempEncoded & 0xFF;
    
    // Humidity
    uint16_t humEncoded = static_cast<uint16_t>(reading.humidity * 100);
    payload[2] = (humEncoded >> 8) & 0xFF;
    payload[3] = humEncoded & 0xFF;
    
    // Pressure
    uint16_t pressureEncoded = static_cast<uint16_t>(reading.pressure);
    payload[4] = (pressureEncoded >> 8) & 0xFF;
    payload[5] = pressureEncoded & 0xFF;
    
    // Air quality
    uint16_t aqiEncoded = static_cast<uint16_t>(reading.air_quality * 10);
    payload[6] = (aqiEncoded >> 8) & 0xFF;
    payload[7] = aqiEncoded & 0xFF;
    
    return payload;
}

// ============================================================================
// HARDWARE INITIALIZATION
// ============================================================================

/**
 * @brief Initialize hardware components
 */
bool initializeHardware() {
    Logger::info("Initializing hardware...");
    
    // Initialize I2C
    Wire.begin(Hardware::PinConfig::I2C_SDA, Hardware::PinConfig::I2C_SCL);
    Wire.setClock(Hardware::PinConfig::I2C_FREQUENCY);
    
    // Initialize SPI for LoRa
    if constexpr (Features::LORAWAN) {
        SPI.begin(Hardware::PinConfig::LORA_SCK, 
                  Hardware::PinConfig::LORA_MISO, 
                  Hardware::PinConfig::LORA_MOSI, 
                  Hardware::PinConfig::LORA_CS);
    }
    
    // Initialize GPIO pins
    pinMode(Hardware::PinConfig::LED_BUILTIN, OUTPUT);
    pinMode(Hardware::PinConfig::BUTTON_BUILTIN, INPUT_PULLUP);
    
    // Power management
    if constexpr (Power::Battery::ADC_ENABLED) {
        pinMode(Hardware::PinConfig::BATTERY_ADC, INPUT);
    }
    
    // Display power control
    if constexpr (Features::DISPLAY) {
        pinMode(Hardware::PinConfig::OLED_POWER, OUTPUT);
        digitalWrite(Hardware::PinConfig::OLED_POWER, HIGH);
        delay(100); // Allow display to power up
    }
    
    Logger::info("Hardware initialized successfully");
    return true;
}

/**
 * @brief Print system information
 */
void printSystemInfo() {
    uint64_t chipId = ESP.getEfuseMac();
    
    Logger::info("=== AirMetrics System Information ===");
    Logger::info("Firmware Version: {}", Info::VERSION);
    Logger::info("Build Date: {}", Info::BUILD_DATE);
    Logger::info("Chip ID: {:04X}{:08X}", 
                 static_cast<uint16_t>(chipId >> 32), 
                 static_cast<uint32_t>(chipId));
    Logger::info("CPU Frequency: {} MHz", ESP.getCpuFreqMHz());
    Logger::info("Free Heap: {} bytes", ESP.getFreeHeap());
    Logger::info("Flash Size: {} bytes", ESP.getFlashChipSize());
    Logger::info("Board Type: {}", static_cast<int>(Hardware::BOARD_TYPE));
    
    // Feature status
    Logger::info("Features: LoRaWAN={}, GPS={}, Display={}", 
                 Features::LORAWAN, Features::GPS, Features::DISPLAY);
    
    Logger::info("=====================================");
}

// ============================================================================
// ARDUINO ENTRY POINTS
// ============================================================================

/**
 * @brief Arduino setup function - called once at startup
 */
void setup() {
    // Initialize serial communication first
    Serial.begin(System::Serial::BAUD_RATE);
    delay(1000); // Allow serial to stabilize
    
    // Record start time
    g_metrics.startTime = steady_clock::now();
    
    // Print startup banner
    Serial.println();
    Serial.println("========================================");
    Serial.printf("    %s v%s\n", Info::PROJECT_NAME, Info::VERSION);
    Serial.printf("    %s\n", Info::MANUFACTURER);
    Serial.printf("    Build: %s\n", Info::BUILD_DATE);
    Serial.println("========================================");
    Serial.println();
    
    // Initialize hardware
    if (!initializeHardware()) {
        Serial.println("FATAL: Hardware initialization failed!");
        g_appStateMachine.transition(AppState::Error);
        return;
    }
    
    // Initialize services
    if (!initializeServices()) {
        Serial.println("FATAL: Service initialization failed!");
        g_appStateMachine.transition(AppState::Error);
        return;
    }
    
    // Configure event handling
    configureEventHandlers();
    
    // Schedule recurring tasks
    scheduleRecurringTasks();
    
    // Print system information
    printSystemInfo();
    
    // Transition to running state
    g_appStateMachine.transition(AppState::Running);
    
    Logger::info("System initialization complete. Entering main loop...");
}

/**
 * @brief Arduino main loop - called continuously
 */
void loop() {
    // Process scheduled tasks
    g_taskScheduler.tick();
    
    // Process service loops
    for (auto& service : g_services.getAllServices()) {
        if (auto loopable = dynamic_cast<ILoopable*>(service.get())) {
            loopable->loop();
        }
    }
    
    // Handle application state
    switch (g_appStateMachine.getCurrentState()) {
        case AppState::Running:
            // Normal operation - tasks are handled by scheduler
            break;
            
        case AppState::Error:
            // Error state - minimal operation
            Logger::error("Application in error state");
            digitalWrite(Hardware::PinConfig::LED_BUILTIN, HIGH);
            delay(500);
            digitalWrite(Hardware::PinConfig::LED_BUILTIN, LOW);
            delay(500);
            
            // Try to recover after some time
            static auto errorStart = steady_clock::now();
            if (steady_clock::now() - errorStart > seconds{30}) {
                g_appStateMachine.transition(AppState::Recovery);
            }
            break;
            
        case AppState::Recovery:
            Logger::info("Attempting system recovery...");
            // Attempt to reinitialize failed services
            if (initializeServices()) {
                g_appStateMachine.transition(AppState::Running);
            } else {
                g_appStateMachine.transition(AppState::Error);
            }
            break;
            
        case AppState::Shutdown:
            Logger::info("System shutdown initiated");
            // Perform cleanup and restart
            ESP.restart();
            break;
            
        default:
            break;
    }
    
    // Brief delay to prevent watchdog issues
    delay(10);
}