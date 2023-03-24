/**
 * @file lorawan_manager.cpp
 * @brief LoRaWAN communication manager implementation
 * 
 * @author DHBW Stuttgart IoT Team
 * @version 1.1.0
 * @date 2025-09-29
 */

#include "lorawan_manager.h"
#include <lmic.h>
#include <hal/hal.h>

// Global instance
LoRaWANManager g_lorawanManager;

// Static instance pointer for LMIC callbacks
LoRaWANManager* LoRaWANManager::s_instance = nullptr;

// Pin mapping for Heltec WiFi LoRa 32 V2
const lmic_pinmap lmic_pins = {
    .nss = 18,
    .rxtx = LMIC_UNUSED_PIN,
    .rst = 14,
    .dio = {26, 35, 34},
};

LoRaWANManager::LoRaWANManager()
    : m_status(LORAWAN_STATUS_UNKNOWN)
    , m_initialized(false)
    , m_joined(false)
    , m_startTime(0)
    , m_lastActivity(0)
    , m_eventCallback(nullptr)
    , m_downlinkCallback(nullptr)
    , m_transmissionPending(false)
    , m_transmissionStart(0)
    , m_transmissionTimeout(30000)
    , m_currentRetries(0)
    , m_maxRetries(3) {
    
    memset(&m_stats, 0, sizeof(m_stats));
    memset(m_lastError, 0, sizeof(m_lastError));
    s_instance = this;
}

LoRaWANManager::~LoRaWANManager() {
    s_instance = nullptr;
}

LoRaWANError LoRaWANManager::begin(const uint8_t* appeui, const uint8_t* deveui, const uint8_t* appkey) {
    if (!appeui || !deveui || !appkey) {
        setError("Invalid credentials provided");
        return LORAWAN_ERROR_INVALID_PARAMS;
    }
    
    // Store credentials
    memcpy(m_appeui, appeui, 8);
    memcpy(m_deveui, deveui, 8);
    memcpy(m_appkey, appkey, 16);
    
    // Initialize LMIC
    os_init();
    LMIC_reset();
    
    // Set static session parameters
    LMIC_setSession(0x1, 0x1, (uint8_t*)appeui, (uint8_t*)deveui, (uint8_t*)appkey);
    
    // Set up default channels for EU868
    LMIC_setupChannel(0, 868100000, DR_RANGE_MAP(DR_SF12, DR_SF7),  BAND_CENTI);
    LMIC_setupChannel(1, 868300000, DR_RANGE_MAP(DR_SF12, DR_SF7B), BAND_CENTI);
    LMIC_setupChannel(2, 868500000, DR_RANGE_MAP(DR_SF12, DR_SF7),  BAND_CENTI);
    
    // Disable link check validation
    LMIC_setLinkCheckMode(0);
    
    // Set data rate and TX power
    LMIC_setDrTxpow(DR_SF7, 14);
    
    m_status = LORAWAN_STATUS_INITIALIZING;
    m_initialized = true;
    m_startTime = millis();
    
    Serial.println("LoRaWAN initialized - starting join procedure");
    
    // Start joining
    LMIC_startJoining();
    m_status = LORAWAN_STATUS_JOINING;
    
    return LORAWAN_OK;
}

void LoRaWANManager::loop() {
    if (!m_initialized) return;
    
    // Run LMIC scheduler
    os_runloop_once();
    
    // Check for timeouts
    unsigned long currentTime = millis();
    
    // Transmission timeout
    if (m_transmissionPending && 
        (currentTime - m_transmissionStart) > m_transmissionTimeout) {
        
        setError("Transmission timeout");
        m_transmissionPending = false;
        m_status = LORAWAN_STATUS_TX_FAILED;
        m_stats.failed_transmissions++;
        
        if (m_eventCallback) {
            m_eventCallback(LORAWAN_STATUS_TX_FAILED, LORAWAN_ERROR_TIMEOUT);
        }
    }
}

LoRaWANError LoRaWANManager::transmit(const LoRaWANTxParams& params) {
    if (!m_initialized) {
        setError("LoRaWAN not initialized");
        return LORAWAN_ERROR_NOT_INITIALIZED;
    }
    
    if (!m_joined) {
        setError("Not joined to network");
        return LORAWAN_ERROR_NOT_JOINED;
    }
    
    if (m_transmissionPending) {
        setError("Transmission already pending");
        return LORAWAN_ERROR_TX_FAILED;
    }
    
    if (!validatePayload(params.payload, params.payload_size)) {
        setError("Invalid payload");
        return LORAWAN_ERROR_INVALID_PARAMS;
    }
    
    // Check if LMIC is ready
    if (LMIC.opmode & OP_TXRXPEND) {
        setError("LMIC busy - previous operation pending");
        return LORAWAN_ERROR_TX_FAILED;
    }
    
    // Prepare transmission
    LMIC_setTxData2(params.port, params.payload, params.payload_size, params.confirmed ? 1 : 0);
    
    m_transmissionPending = true;
    m_transmissionStart = millis();
    m_transmissionTimeout = params.timeout_ms;
    m_maxRetries = params.max_retries;
    m_currentRetries = 0;
    m_status = LORAWAN_STATUS_TRANSMITTING;
    
    m_stats.total_transmissions++;
    
    Serial.printf("LoRaWAN: Queued transmission on port %d (%d bytes)\n", 
                  params.port, params.payload_size);
    
    return LORAWAN_OK;
}

LoRaWANError LoRaWANManager::transmit(uint8_t port, const uint8_t* payload, uint8_t size, bool confirmed) {
    LoRaWANTxParams params = {
        .port = port,
        .payload = const_cast<uint8_t*>(payload),
        .payload_size = size,
        .confirmed = confirmed,
        .max_retries = 3,
        .timeout_ms = 30000
    };
    
    return transmit(params);
}

LoRaWANStatus LoRaWANManager::getStatus() const {
    return m_status;
}

bool LoRaWANManager::isJoined() const {
    return m_joined;
}

LoRaWANError LoRaWANManager::rejoin() {
    if (!m_initialized) {
        return LORAWAN_ERROR_NOT_INITIALIZED;
    }
    
    Serial.println("LoRaWAN: Attempting to rejoin network");
    LMIC_startJoining();
    m_status = LORAWAN_STATUS_JOINING;
    m_joined = false;
    m_stats.join_attempts++;
    
    return LORAWAN_OK;
}

LoRaWANStats LoRaWANManager::getStatistics() const {
    LoRaWANStats stats = m_stats;
    stats.uptime_seconds = (millis() - m_startTime) / 1000;
    return stats;
}

void LoRaWANManager::setEventCallback(LoRaWANEventCallback callback) {
    m_eventCallback = callback;
}

void LoRaWANManager::setDownlinkCallback(LoRaWANDownlinkCallback callback) {
    m_downlinkCallback = callback;
}

const char* LoRaWANManager::getLastError() const {
    return m_lastError;
}

void LoRaWANManager::setAdaptiveDataRate(bool enable) {
    LMIC_setAdrMode(enable ? 1 : 0);
}

void LoRaWANManager::setDataRate(uint8_t datarate) {
    LMIC_setDrTxpow(datarate, KEEP_TXPOWADJ);
}

void LoRaWANManager::setTxPower(uint8_t power) {
    LMIC_setDrTxpow(KEEP_DR, power);
}

void LoRaWANManager::reset() {
    LMIC_reset();
    m_status = LORAWAN_STATUS_INITIALIZING;
    m_joined = false;
    m_transmissionPending = false;
}

// Static callback for LMIC events
void LoRaWANManager::onEvent(ev_t event) {
    if (s_instance) {
        s_instance->handleEvent(event);
    }
}

void LoRaWANManager::handleEvent(ev_t event) {
    Serial.printf("LoRaWAN Event: %d\n", event);
    
    switch (event) {
        case EV_JOINING:
            Serial.println("LoRaWAN: Joining...");
            m_status = LORAWAN_STATUS_JOINING;
            break;
            
        case EV_JOINED:
            Serial.println("LoRaWAN: Joined successfully!");
            m_status = LORAWAN_STATUS_JOINED;
            m_joined = true;
            m_stats.successful_joins++;
            
            // Disable link check validation (not supported by TTN)
            LMIC_setLinkCheckMode(0);
            
            if (m_eventCallback) {
                m_eventCallback(LORAWAN_STATUS_JOINED, LORAWAN_OK);
            }
            break;
            
        case EV_JOIN_FAILED:
            Serial.println("LoRaWAN: Join failed");
            m_status = LORAWAN_STATUS_JOIN_FAILED;
            setError("Join failed");
            
            if (m_eventCallback) {
                m_eventCallback(LORAWAN_STATUS_JOIN_FAILED, LORAWAN_ERROR_JOIN_FAILED);
            }
            break;
            
        case EV_TXCOMPLETE:
            Serial.println("LoRaWAN: Transmission complete");
            m_transmissionPending = false;
            m_status = LORAWAN_STATUS_TX_SUCCESS;
            m_stats.successful_transmissions++;
            
            // Check for downlink
            if (LMIC.dataLen) {
                Serial.printf("LoRaWAN: Received %d bytes on port %d\n", 
                             LMIC.dataLen, LMIC.frame[LMIC.dataBeg-1]);
                
                if (m_downlinkCallback) {
                    m_downlinkCallback(LMIC.frame[LMIC.dataBeg-1], 
                                     &LMIC.frame[LMIC.dataBeg], 
                                     LMIC.dataLen);
                }
            }
            
            if (m_eventCallback) {
                m_eventCallback(LORAWAN_STATUS_TX_SUCCESS, LORAWAN_OK);
            }
            break;
            
        case EV_TXSTART:
            Serial.println("LoRaWAN: Transmission started");
            break;
            
        case EV_LOST_TSYNC:
            Serial.println("LoRaWAN: Lost time sync");
            break;
            
        case EV_RESET:
            Serial.println("LoRaWAN: Reset");
            m_status = LORAWAN_STATUS_INITIALIZING;
            m_joined = false;
            break;
            
        default:
            Serial.printf("LoRaWAN: Unknown event %d\n", event);
            break;
    }
    
    updateStatistics();
}

void LoRaWANManager::updateStatistics() {
    m_stats.last_rssi = LMIC.rssi;
    m_stats.last_snr = LMIC.snr;
}

void LoRaWANManager::setError(const char* error) {
    strncpy(m_lastError, error, sizeof(m_lastError) - 1);
    m_lastError[sizeof(m_lastError) - 1] = '\0';
    Serial.printf("LoRaWAN Error: %s\n", error);
}

bool LoRaWANManager::validatePayload(const uint8_t* payload, uint8_t size) {
    return (payload != nullptr && size > 0 && size <= 51);
}

// Compatibility functions
void lorawan_setup() {
    // Implementation moved to LoRaWANManager::begin()
}

void lorawan_loop() {
    g_lorawanManager.loop();
}

LoRaWANError lorawan_send(uint8_t port, const uint8_t* payload, uint8_t size, bool confirmed) {
    return g_lorawanManager.transmit(port, payload, size, confirmed);
}