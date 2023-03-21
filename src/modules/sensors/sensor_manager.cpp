/**
 * @file sensor_manager.cpp
 * @brief Unified sensor management implementation
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#include "sensor_manager.h"
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <Adafruit_BME680.h>
#include <DHT.h>
#include <Wire.h>

// Hardware configuration
#define DHT_PIN 12
#define DHT_TYPE DHT11

// Static instances
static Adafruit_BME280 bme280;
static Adafruit_BME680 bme680;
static DHT dht(DHT_PIN, DHT_TYPE);

// Constants
const unsigned long SENSOR_READ_INTERVAL = 2000; // 2 seconds minimum between reads
const float TEMP_MIN = -40.0;
const float TEMP_MAX = 85.0;
const float HUMIDITY_MIN = 0.0;
const float HUMIDITY_MAX = 100.0;
const float PRESSURE_MIN = 300.0;
const float PRESSURE_MAX = 1100.0;

SensorManager::SensorManager() 
    : m_sensorType(SENSOR_NONE)
    , m_tempOffset(0.0)
    , m_humidityOffset(0.0)
    , m_lastReadTime(0)
    , m_initialized(false) {
    memset(m_lastError, 0, sizeof(m_lastError));
}

SensorManager::~SensorManager() {
    // Cleanup if needed
}

SensorError SensorManager::begin() {
    Serial.println("Initializing sensors...");
    
    // Try BME680 first (most advanced)
    if (initBME680() == SENSOR_OK) {
        m_sensorType = SENSOR_BME680;
        m_initialized = true;
        Serial.println("BME680 sensor initialized successfully");
        return SENSOR_OK;
    }
    
    // Try BME280
    if (initBME280() == SENSOR_OK) {
        m_sensorType = SENSOR_BME280;
        m_initialized = true;
        Serial.println("BME280 sensor initialized successfully");
        return SENSOR_OK;
    }
    
    // Try DHT as fallback
    if (initDHT() == SENSOR_OK) {
        m_sensorType = SENSOR_DHT11;
        m_initialized = true;
        Serial.println("DHT11 sensor initialized successfully");
        return SENSOR_OK;
    }
    
    setError("No compatible sensors found");
    return SENSOR_NOT_FOUND;
}

SensorError SensorManager::readSensors(SensorReading* reading) {
    if (!m_initialized || !reading) {
        setError("Sensor not initialized or invalid reading pointer");
        return SENSOR_NOT_FOUND;
    }
    
    // Rate limiting
    unsigned long currentTime = millis();
    if (currentTime - m_lastReadTime < SENSOR_READ_INTERVAL) {
        setError("Reading too frequent");
        return SENSOR_READ_ERROR;
    }
    
    // Clear reading
    memset(reading, 0, sizeof(SensorReading));
    reading->timestamp = currentTime;
    
    SensorError result = SENSOR_READ_ERROR;
    
    switch (m_sensorType) {
        case SENSOR_BME680:
            result = readBME680(reading);
            break;
        case SENSOR_BME280:
            result = readBME280(reading);
            break;
        case SENSOR_DHT11:
        case SENSOR_DHT22:
            result = readDHT(reading);
            break;
        default:
            setError("Unknown sensor type");
            return SENSOR_READ_ERROR;
    }
    
    if (result == SENSOR_OK) {
        // Apply calibration offsets
        reading->temperature += m_tempOffset;
        reading->humidity += m_humidityOffset;
        
        // Validate reading
        if (validateReading(reading)) {
            reading->valid = true;
            m_lastReadTime = currentTime;
        } else {
            reading->valid = false;
            setError("Sensor reading validation failed");
            result = SENSOR_READ_ERROR;
        }
    }
    
    return result;
}

SensorType SensorManager::getSensorType() const {
    return m_sensorType;
}

bool SensorManager::isAvailable() const {
    return m_initialized && m_sensorType != SENSOR_NONE;
}

const char* SensorManager::getLastError() const {
    return m_lastError;
}

void SensorManager::setTemperatureOffset(float offset) {
    m_tempOffset = offset;
    Serial.printf("Temperature offset set to %.2f°C\n", offset);
}

void SensorManager::setHumidityOffset(float offset) {
    m_humidityOffset = offset;
    Serial.printf("Humidity offset set to %.2f%%\n", offset);
}

SensorError SensorManager::calibrate() {
    // Basic calibration routine
    // In a production system, this would involve reference measurements
    Serial.println("Performing sensor calibration...");
    
    const int numSamples = 10;
    float tempSum = 0, humSum = 0;
    int validSamples = 0;
    
    for (int i = 0; i < numSamples; i++) {
        SensorReading reading;
        if (readSensors(&reading) == SENSOR_OK && reading.valid) {
            tempSum += reading.temperature;
            humSum += reading.humidity;
            validSamples++;
        }
        delay(1000);
    }
    
    if (validSamples < numSamples / 2) {
        setError("Calibration failed - insufficient valid readings");
        return SENSOR_CALIBRATION_ERROR;
    }
    
    Serial.printf("Calibration complete - %d valid samples\n", validSamples);
    Serial.printf("Average temperature: %.2f°C\n", tempSum / validSamples);
    Serial.printf("Average humidity: %.2f%%\n", humSum / validSamples);
    
    return SENSOR_OK;
}

// Private methods

SensorError SensorManager::initBME680() {
    if (bme680.begin(BME68X_I2C_ADDR_LOW) || bme680.begin(BME68X_I2C_ADDR_HIGH)) {
        // Configure BME680
        bme680.setTemperatureOversampling(BME680_OS_8X);
        bme680.setHumidityOversampling(BME680_OS_2X);
        bme680.setPressureOversampling(BME680_OS_4X);
        bme680.setIIRFilterSize(BME680_FILTER_SIZE_3);
        bme680.setGasHeater(300, 150); // 300°C for 150ms
        
        return SENSOR_OK;
    }
    return SENSOR_NOT_FOUND;
}

SensorError SensorManager::initBME280() {
    if (bme280.begin(BME280_ADDRESS) || bme280.begin(BME280_ADDRESS_ALTERNATE)) {
        return SENSOR_OK;
    }
    return SENSOR_NOT_FOUND;
}

SensorError SensorManager::initDHT() {
    dht.begin();
    delay(2000); // DHT needs time to stabilize
    
    // Test read
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();
    
    if (isnan(temp) || isnan(hum)) {
        return SENSOR_NOT_FOUND;
    }
    
    return SENSOR_OK;
}

SensorError SensorManager::readBME680(SensorReading* reading) {
    if (!bme680.performReading()) {
        setError("BME680 reading failed");
        return SENSOR_READ_ERROR;
    }
    
    reading->temperature = bme680.temperature;
    reading->humidity = bme680.humidity;
    reading->pressure = bme680.pressure / 100.0; // Convert to hPa
    reading->gas_resistance = bme680.gas_resistance;
    reading->air_quality = calculateAirQuality(reading->gas_resistance, reading->humidity);
    
    return SENSOR_OK;
}

SensorError SensorManager::readBME280(SensorReading* reading) {
    reading->temperature = bme280.readTemperature();
    reading->humidity = bme280.readHumidity();
    reading->pressure = bme280.readPressure() / 100.0; // Convert to hPa
    reading->gas_resistance = 0; // Not available on BME280
    reading->air_quality = 0; // Cannot calculate without gas sensor
    
    return SENSOR_OK;
}

SensorError SensorManager::readDHT(SensorReading* reading) {
    reading->temperature = dht.readTemperature();
    reading->humidity = dht.readHumidity();
    reading->pressure = 0; // Not available on DHT
    reading->gas_resistance = 0; // Not available on DHT
    reading->air_quality = 0; // Cannot calculate without gas sensor
    
    if (isnan(reading->temperature) || isnan(reading->humidity)) {
        setError("DHT reading failed");
        return SENSOR_READ_ERROR;
    }
    
    return SENSOR_OK;
}

float SensorManager::calculateAirQuality(float gas_resistance, float humidity) {
    // Simplified air quality calculation based on BME680 gas resistance
    // This is a basic algorithm - for production use, proper calibration needed
    
    if (gas_resistance == 0) return 0;
    
    // Baseline resistance for clean air (this should be calibrated)
    const float baseline_resistance = 50000.0;
    
    // Calculate relative change
    float ratio = gas_resistance / baseline_resistance;
    
    // Simple air quality index (0-500 scale similar to AQI)
    float aqi = 0;
    if (ratio > 1.0) {
        aqi = 50 - (ratio - 1.0) * 50; // Good air quality
    } else {
        aqi = 50 + (1.0 - ratio) * 200; // Poor air quality
    }
    
    // Clamp to valid range
    aqi = constrain(aqi, 0, 500);
    
    return aqi;
}

bool SensorManager::validateReading(const SensorReading* reading) {
    // Validate temperature
    if (reading->temperature < TEMP_MIN || reading->temperature > TEMP_MAX) {
        return false;
    }
    
    // Validate humidity
    if (reading->humidity < HUMIDITY_MIN || reading->humidity > HUMIDITY_MAX) {
        return false;
    }
    
    // Validate pressure (if available)
    if (reading->pressure != 0 && 
        (reading->pressure < PRESSURE_MIN || reading->pressure > PRESSURE_MAX)) {
        return false;
    }
    
    return true;
}

void SensorManager::setError(const char* error) {
    strncpy(m_lastError, error, sizeof(m_lastError) - 1);
    m_lastError[sizeof(m_lastError) - 1] = '\0';
    Serial.printf("Sensor Error: %s\n", error);
}