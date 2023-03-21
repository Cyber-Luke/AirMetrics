/**
 * @file sensor_manager.h
 * @brief Unified sensor management for AirMetrics
 * 
 * This module provides a unified interface for all environmental sensors
 * including BME280, BME680, DHT sensors and gas sensors.
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include <Arduino.h>

/**
 * @brief Sensor reading structure
 */
struct SensorReading {
    float temperature;      ///< Temperature in Celsius
    float humidity;         ///< Relative humidity in %
    float pressure;         ///< Atmospheric pressure in hPa
    float gas_resistance;   ///< Gas resistance in Ohms (BME680 only)
    float air_quality;      ///< Air quality index (calculated)
    bool valid;             ///< Reading validity flag
    unsigned long timestamp; ///< Reading timestamp
};

/**
 * @brief Supported sensor types
 */
enum SensorType {
    SENSOR_NONE = 0,
    SENSOR_BME280 = 280,
    SENSOR_BME680 = 680,
    SENSOR_DHT11 = 11,
    SENSOR_DHT22 = 22
};

/**
 * @brief Sensor error codes
 */
enum SensorError {
    SENSOR_OK = 0,
    SENSOR_NOT_FOUND = -1,
    SENSOR_READ_ERROR = -2,
    SENSOR_CALIBRATION_ERROR = -3,
    SENSOR_TIMEOUT = -4
};

class SensorManager {
public:
    /**
     * @brief Constructor
     */
    SensorManager();
    
    /**
     * @brief Destructor
     */
    ~SensorManager();
    
    /**
     * @brief Initialize all sensors
     * @return SensorError code
     */
    SensorError begin();
    
    /**
     * @brief Read all sensor values
     * @param reading Pointer to SensorReading structure
     * @return SensorError code
     */
    SensorError readSensors(SensorReading* reading);
    
    /**
     * @brief Get detected sensor type
     * @return SensorType
     */
    SensorType getSensorType() const;
    
    /**
     * @brief Check if sensors are available
     * @return true if at least one sensor is working
     */
    bool isAvailable() const;
    
    /**
     * @brief Get last error message
     * @return Error message string
     */
    const char* getLastError() const;
    
    /**
     * @brief Set temperature offset for calibration
     * @param offset Temperature offset in Celsius
     */
    void setTemperatureOffset(float offset);
    
    /**
     * @brief Set humidity offset for calibration
     * @param offset Humidity offset in %
     */
    void setHumidityOffset(float offset);
    
    /**
     * @brief Perform sensor calibration
     * @return SensorError code
     */
    SensorError calibrate();

private:
    SensorType m_sensorType;
    float m_tempOffset;
    float m_humidityOffset;
    char m_lastError[128];
    unsigned long m_lastReadTime;
    bool m_initialized;
    
    // Private methods
    SensorError initBME280();
    SensorError initBME680();
    SensorError initDHT();
    
    SensorError readBME280(SensorReading* reading);
    SensorError readBME680(SensorReading* reading);
    SensorError readDHT(SensorReading* reading);
    
    float calculateAirQuality(float gas_resistance, float humidity);
    bool validateReading(const SensorReading* reading);
    void setError(const char* error);
};

#endif // SENSOR_MANAGER_H