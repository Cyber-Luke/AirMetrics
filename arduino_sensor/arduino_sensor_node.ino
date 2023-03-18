/*
 * AirMetrics Arduino Sensor Node
 * 
 * This script runs on an Arduino Mega 2560 and collects sensor data
 * from DHT11 (temperature/humidity) and MQ135 (air quality).
 * 
 * The data is transmitted via serial interface to the ESP32.
 * 
 * Hardware connections:
 * - DHT11 Data Pin: Digital Pin 12
 * - MQ135 Analog Pin: A0
 * - LCD Display: I2C (SDA=20, SCL=21)
 * - Red LED: Pin 8
 * - Yellow LED: Pin 9  
 * - Green LED: Pin 10
 * - Buzzer: Pin 11
 * 
 * Authors: DHBW Stuttgart IoT Team
 * Version: 1.0.0
 * Date: April 27, 2023
 */

#include <DHT.h>
#include <LiquidCrystal.h>

// === Hardware Configuration ===
#define DHT_PIN         12    // DHT11 Data Pin
#define DHT_TYPE        DHT11 // DHT11 Sensor Type
#define MQ135_PIN       A0    // MQ135 Analog Pin

// LED Traffic Light System
#define LED_RED         8     // Red LED Pin
#define LED_YELLOW      9     // Yellow LED Pin  
#define LED_GREEN       10    // Green LED Pin

// Buzzer
#define BUZZER_PIN      11    // Buzzer Pin

// LCD Display (16x2)
#define LCD_RS          7
#define LCD_EN          6
#define LCD_D4          5
#define LCD_D5          4
#define LCD_D6          3
#define LCD_D7          2

// === Sensor Initialization ===
DHT dht(DHT_PIN, DHT_TYPE);
LiquidCrystal lcd(LCD_RS, LCD_EN, LCD_D4, LCD_D5, LCD_D6, LCD_D7);

// === Constants ===
const unsigned long MEASUREMENT_INTERVAL = 2000;  // 2 seconds between measurements
const unsigned long TRANSMISSION_INTERVAL = 30000; // 30 seconds between transmissions

// AQI Thresholds (ppm)
const int AQI_GOOD = 50;
const int AQI_MODERATE = 100;
const int AQI_UNHEALTHY_SENSITIVE = 150;

// === Global Variables ===
unsigned long lastMeasurement = 0;
unsigned long lastTransmission = 0;

// Current readings
float currentTemperature = 0.0;
float currentHumidity = 0.0;
int currentAQI = 0;

// Air quality status
enum AirQualityLevel {
  AQ_GOOD,
  AQ_MODERATE, 
  AQ_UNHEALTHY_SENSITIVE,
  AQ_UNHEALTHY
};

void setup() {
  // === Initialize serial communication ===
  Serial.begin(115200);
  
  // === Initialize sensors ===
  dht.begin();
  
  // === Initialize LCD ===
  lcd.begin(16, 2);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("AirMetrics v1.0");
  lcd.setCursor(0, 1);
  lcd.print("Initializing...");
  
  // === Configure GPIO pins ===
  pinMode(MQ135_PIN, INPUT);
  
  // LED pins as output
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  
  // Buzzer pin as output
  pinMode(BUZZER_PIN, OUTPUT);
  
  // === Alle LEDs initial ausschalten ===
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  
  // === Startup-Sequenz ===
  delay(2000);
  startupSequence();
  
  Serial.println("AirMetrics Arduino Sensor Node - Ready!");
  Serial.println("Temperature,Humidity,AQI");
}

void loop() {
  unsigned long currentTime = millis();
  
  // === Read sensor data every MEASUREMENT_INTERVAL ms ===
  if (currentTime - lastMeasurement >= MEASUREMENT_INTERVAL) {
    readSensors();
    updateDisplay();
    updateLEDs();
    lastMeasurement = currentTime;
  }
  
  // === Transmit data every TRANSMISSION_INTERVAL ms ===
  if (currentTime - lastTransmission >= TRANSMISSION_INTERVAL) {
    transmitData();
    lastTransmission = currentTime;
  }
  
  // === Short delay to reduce CPU load ===
  delay(100);
}

/**
 * Reads all sensor data
 */
void readSensors() {
  // === Read DHT11 sensor ===
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  
  // === Validate DHT11 data ===
  if (!isnan(temp) && !isnan(hum)) {
    currentTemperature = temp;
    currentHumidity = hum;
  } else {
    Serial.println("Error reading DHT11 sensor!");
  }
  
  // === Read MQ135 sensor ===
  int analogValue = analogRead(MQ135_PIN);
  
  // === Convert analog value to ppm ===
  // Simplified calibration - for production environment,
  // precise calibration with known gas values should be performed
  currentAQI = map(analogValue, 0, 1023, 0, 500);
  
  // === Debug-Ausgabe ===
  Serial.print("Debug - Analog: ");
  Serial.print(analogValue);
  Serial.print(", AQI: ");
  Serial.println(currentAQI);
}

/**
 * Aktualisiert das LCD-Display
 */
void updateDisplay() {
  lcd.clear();
  
  // === Erste Zeile: Temperatur und Luftfeuchtigkeit ===
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(currentTemperature, 1);
  lcd.print("C H:");
  lcd.print(currentHumidity, 0);
  lcd.print("%");
  
  // === Zweite Zeile: AQI und Bewertung ===
  lcd.setCursor(0, 1);
  lcd.print("AQI:");
  lcd.print(currentAQI);
  lcd.print(" ");
  
  AirQualityLevel level = getAirQualityLevel(currentAQI);
  switch (level) {
    case AQ_GOOD:
      lcd.print("Gut");
      break;
    case AQ_MODERATE:
      lcd.print("Mittel");
      break;
    case AQ_UNHEALTHY_SENSITIVE:
      lcd.print("Ungesund*");
      break;
    case AQ_UNHEALTHY:
      lcd.print("Ungesund");
      break;
  }
}

/**
 * Aktualisiert das LED-Ampelsystem
 */
void updateLEDs() {
  // === Alle LEDs ausschalten ===
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  
  AirQualityLevel level = getAirQualityLevel(currentAQI);
  
  switch (level) {
    case AQ_GOOD:
      digitalWrite(LED_GREEN, HIGH);
      break;
      
    case AQ_MODERATE:
      digitalWrite(LED_YELLOW, HIGH);
      break;
      
    case AQ_UNHEALTHY_SENSITIVE:
      digitalWrite(LED_RED, HIGH);
      break;
      
    case AQ_UNHEALTHY:
      digitalWrite(LED_RED, HIGH);
      // === Buzzer alarm for very poor air quality ===
      activateBuzzerAlarm();
      break;
  }
}

/**
 * Determines air quality level based on AQI
 */
AirQualityLevel getAirQualityLevel(int aqi) {
  if (aqi <= AQI_GOOD) {
    return AQ_GOOD;
  } else if (aqi <= AQI_MODERATE) {
    return AQ_MODERATE;
  } else if (aqi <= AQI_UNHEALTHY_SENSITIVE) {
    return AQ_UNHEALTHY_SENSITIVE;
  } else {
    return AQ_UNHEALTHY;
  }
}

/**
 * Activates buzzer alarm for critical air quality
 */
void activateBuzzerAlarm() {
  // === Short, shrill alarm tone ===
  tone(BUZZER_PIN, 1000, 200);  // 1000 Hz for 200ms
  delay(200);
  noTone(BUZZER_PIN);
  delay(300);
  tone(BUZZER_PIN, 1000, 200);  // Repeat
}

/**
 * Transmits data to ESP32 via serial interface
 */
void transmitData() {
  // === Data validation before transmission ===
  if (!isnan(currentTemperature) && !isnan(currentHumidity) && currentAQI >= 0) {
    // === Comma-separated format for ESP32 ===
    Serial.print(currentTemperature, 2);
    Serial.print(",");
    Serial.print(currentHumidity, 2);
    Serial.print(",");
    Serial.println(currentAQI);
    
    // === Debug information ===
    Serial.print("Transmission - T: ");
    Serial.print(currentTemperature);
    Serial.print("°C, H: ");
    Serial.print(currentHumidity);
    Serial.print("%, AQI: ");
    Serial.print(currentAQI);
    Serial.println(" ppm");
  } else {
    Serial.println("Error: Invalid sensor data - transmission skipped");
  }
}

/**
 * Startup LED sequence for function testing
 */
void startupSequence() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("LED Test...");
  
  // === Test all LEDs sequentially ===
  digitalWrite(LED_GREEN, HIGH);
  delay(500);
  digitalWrite(LED_GREEN, LOW);
  
  digitalWrite(LED_YELLOW, HIGH);
  delay(500);
  digitalWrite(LED_YELLOW, LOW);
  
  digitalWrite(LED_RED, HIGH);
  delay(500);
  digitalWrite(LED_RED, LOW);
  
  // === Short buzzer test ===
  lcd.setCursor(0, 1);
  lcd.print("Buzzer Test...");
  tone(BUZZER_PIN, 800, 200);
  delay(500);
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("System Ready!");
  delay(1000);
}