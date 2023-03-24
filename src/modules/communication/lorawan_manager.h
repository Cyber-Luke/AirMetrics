/**
 * @file lorawan_manager.h
 * @brief Enhanced LoRaWAN communication manager for AirMetrics
 * 
 * This module provides a robust LoRaWAN communication interface with
 * automatic reconnection, payload management, and error handling.
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#ifndef LORAWAN_MANAGER_H
#define LORAWAN_MANAGER_H

#include <Arduino.h>
#include <lmic.h>
#include <hal/hal.h>

/**
 * @brief LoRaWAN transmission status
 */
enum LoRaWANStatus {
    LORAWAN_STATUS_UNKNOWN = 0,
    LORAWAN_STATUS_INITIALIZING,
    LORAWAN_STATUS_JOINING,
    LORAWAN_STATUS_JOINED,
    LORAWAN_STATUS_IDLE,
    LORAWAN_STATUS_TRANSMITTING,
    LORAWAN_STATUS_TX_SUCCESS,
    LORAWAN_STATUS_TX_FAILED,
    LORAWAN_STATUS_JOIN_FAILED,
    LORAWAN_STATUS_ERROR
};

/**
 * @brief LoRaWAN error codes
 */
enum LoRaWANError {
    LORAWAN_OK = 0,
    LORAWAN_ERROR_NOT_INITIALIZED = -1,
    LORAWAN_ERROR_JOIN_FAILED = -2,
    LORAWAN_ERROR_TX_FAILED = -3,
    LORAWAN_ERROR_TIMEOUT = -4,
    LORAWAN_ERROR_INVALID_PARAMS = -5,
    LORAWAN_ERROR_PAYLOAD_TOO_LARGE = -6,
    LORAWAN_ERROR_NOT_JOINED = -7
};

/**
 * @brief LoRaWAN transmission parameters
 */
struct LoRaWANTxParams {
    uint8_t port;           ///< LoRaWAN port (1-223)
    uint8_t* payload;       ///< Payload data
    uint8_t payload_size;   ///< Payload size in bytes
    bool confirmed;         ///< Request confirmation from network
    uint8_t max_retries;    ///< Maximum number of retries
    uint32_t timeout_ms;    ///< Transmission timeout in milliseconds
};

/**
 * @brief LoRaWAN statistics
 */
struct LoRaWANStats {
    uint32_t total_transmissions;
    uint32_t successful_transmissions;
    uint32_t failed_transmissions;
    uint32_t join_attempts;
    uint32_t successful_joins;
    int16_t last_rssi;
    int8_t last_snr;
    uint32_t uptime_seconds;
};

/**
 * @brief Callback function types
 */
typedef void (*LoRaWANEventCallback)(LoRaWANStatus status, int error_code);
typedef void (*LoRaWANDownlinkCallback)(uint8_t port, uint8_t* payload, uint8_t size);

class LoRaWANManager {
public:
    /**
     * @brief Constructor
     */
    LoRaWANManager();
    
    /**
     * @brief Destructor
     */
    ~LoRaWANManager();
    
    /**
     * @brief Initialize LoRaWAN with OTAA credentials
     * @param appeui Application EUI (8 bytes)
     * @param deveui Device EUI (8 bytes)
     * @param appkey Application Key (16 bytes)
     * @return LoRaWANError code
     */
    LoRaWANError begin(const uint8_t* appeui, const uint8_t* deveui, const uint8_t* appkey);
    
    /**
     * @brief Process LoRaWAN events (call in main loop)
     */
    void loop();
    
    /**
     * @brief Send data via LoRaWAN
     * @param params Transmission parameters
     * @return LoRaWANError code
     */
    LoRaWANError transmit(const LoRaWANTxParams& params);
    
    /**
     * @brief Send data with default parameters
     * @param port LoRaWAN port
     * @param payload Payload data
     * @param size Payload size
     * @param confirmed Request confirmation
     * @return LoRaWANError code
     */
    LoRaWANError transmit(uint8_t port, const uint8_t* payload, uint8_t size, bool confirmed = false);
    
    /**
     * @brief Get current LoRaWAN status
     * @return LoRaWANStatus
     */
    LoRaWANStatus getStatus() const;
    
    /**
     * @brief Check if device is joined to network
     * @return true if joined
     */
    bool isJoined() const;
    
    /**
     * @brief Force rejoin to network
     * @return LoRaWANError code
     */
    LoRaWANError rejoin();
    
    /**
     * @brief Get transmission statistics
     * @return LoRaWANStats structure
     */
    LoRaWANStats getStatistics() const;
    
    /**
     * @brief Set event callback
     * @param callback Callback function
     */
    void setEventCallback(LoRaWANEventCallback callback);
    
    /**
     * @brief Set downlink callback
     * @param callback Callback function
     */
    void setDownlinkCallback(LoRaWANDownlinkCallback callback);
    
    /**
     * @brief Get last error message
     * @return Error message string
     */
    const char* getLastError() const;
    
    /**
     * @brief Enable/disable adaptive data rate
     * @param enable Enable ADR
     */
    void setAdaptiveDataRate(bool enable);
    
    /**
     * @brief Set data rate
     * @param datarate Data rate (0-5 for EU868)
     */
    void setDataRate(uint8_t datarate);
    
    /**
     * @brief Set transmission power
     * @param power TX power index
     */
    void setTxPower(uint8_t power);
    
    /**
     * @brief Reset LoRaWAN stack
     */
    void reset();

private:
    LoRaWANStatus m_status;
    LoRaWANStats m_stats;
    char m_lastError[128];
    bool m_initialized;
    bool m_joined;
    unsigned long m_startTime;
    unsigned long m_lastActivity;
    
    // Callbacks
    LoRaWANEventCallback m_eventCallback;
    LoRaWANDownlinkCallback m_downlinkCallback;
    
    // Transmission state
    bool m_transmissionPending;
    unsigned long m_transmissionStart;
    uint32_t m_transmissionTimeout;
    uint8_t m_currentRetries;
    uint8_t m_maxRetries;
    
    // Credentials (stored securely)
    uint8_t m_appeui[8];
    uint8_t m_deveui[8];
    uint8_t m_appkey[16];
    
    // Private methods
    void handleEvent(ev_t event);
    void updateStatistics();
    void setError(const char* error);
    bool validatePayload(const uint8_t* payload, uint8_t size);
    
    // Static callback for LMIC
    static void onEvent(ev_t event);
    static LoRaWANManager* s_instance;
};

// Global instance for easier access
extern LoRaWANManager g_lorawanManager;

// Helper functions for backward compatibility
void lorawan_setup();
void lorawan_loop();
LoRaWANError lorawan_send(uint8_t port, const uint8_t* payload, uint8_t size, bool confirmed = false);

#endif // LORAWAN_MANAGER_H