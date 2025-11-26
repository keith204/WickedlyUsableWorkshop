/*
 * Garage Door Underlights Controller
 * 
 * Controls 12V LED strips mounted on garage door based on:
 * 1. Garage door position (open/closed)
 * 2. Overhead room lighting status
 * 
 * LED strips turn ON only when:
 * - Garage door is OPEN (detected via orientation sensor)
 * - AND overhead lights are ON (detected via photoresistor)
 * 
 * Components:
 * - Arduino Uno R3
 * - MPU6050 accelerometer/gyro (for door position)
 * - Photoresistor (LDR) for overhead light detection
 * - MOSFET (IRF520 or similar) for 12V LED strip control
 * - 10kΩ resistor for LDR voltage divider
 */

#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// Pin definitions
const int PHOTORESISTOR_PIN = A0;      // Photoresistor analog input
const int LED_CONTROL_PIN = 9;         // PWM pin for MOSFET gate (LED control)

// MPU6050 sensor
Adafruit_MPU6050 mpu;

// Thresholds and calibration
const int LIGHT_THRESHOLD = 500;       // Adjust based on your lighting (0-1023)
const float TILT_THRESHOLD = 0.7;      // Threshold for detecting door open (g-force)
const int DEBOUNCE_DELAY = 100;        // Debounce delay in milliseconds

// State tracking
bool garageDoorOpen = false;
bool overheadLightsOn = false;
bool ledStripsOn = false;
unsigned long lastCheckTime = 0;

void setup() {
  Serial.begin(9600);
  
  // Initialize pins
  pinMode(LED_CONTROL_PIN, OUTPUT);
  digitalWrite(LED_CONTROL_PIN, LOW);
  
  // Initialize MPU6050
  if (!mpu.begin()) {
    Serial.println("MPU6050 not found! Check connections.");
    while (1) {
      delay(10);
    }
  }
  
  // Configure MPU6050
  mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  
  Serial.println("Garage Door Underlights Controller initialized");
  Serial.println("Waiting for calibration...");
  delay(2000); // Allow sensor to stabilize
}

void loop() {
  unsigned long currentTime = millis();
  
  // Check conditions at regular intervals
  if (currentTime - lastCheckTime >= DEBOUNCE_DELAY) {
    lastCheckTime = currentTime;
    
    // Read garage door position
    garageDoorOpen = isGarageDoorOpen();
    
    // Read overhead light status
    overheadLightsOn = areOverheadLightsOn();
    
    // Determine LED strip state
    bool shouldBeOn = garageDoorOpen && overheadLightsOn;
    
    // Update LED strips if state changed
    if (shouldBeOn != ledStripsOn) {
      ledStripsOn = shouldBeOn;
      setLEDStrips(ledStripsOn);
      
      // Debug output
      Serial.print("State changed - Door: ");
      Serial.print(garageDoorOpen ? "OPEN" : "CLOSED");
      Serial.print(", Lights: ");
      Serial.print(overheadLightsOn ? "ON" : "OFF");
      Serial.print(", LEDs: ");
      Serial.println(ledStripsOn ? "ON" : "OFF");
    }
  }
  
  delay(10); // Small delay to prevent excessive sensor reads
}

/**
 * Detects if garage door is open using MPU6050 orientation
 * When door is open, the Arduino (mounted on door) will be tilted
 * Returns true if door appears to be open
 */
bool isGarageDoorOpen() {
  // Read accelerometer data
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  
  // Get acceleration values in m/s^2, convert to g-forces
  float gx = a.acceleration.x / 9.81;
  float gy = a.acceleration.y / 9.81;
  float gz = a.acceleration.z / 9.81;
  
  // Calculate magnitude of tilt (how much gravity vector deviates from vertical)
  // When door is closed, one axis should be near ±1g (vertical)
  // When door is open, the orientation changes
  float tiltMagnitude = sqrt(gx*gx + gy*gy + gz*gz);
  
  // Check if orientation suggests door is open
  // Adjust this logic based on your mounting orientation
  // This assumes when closed, Z-axis is vertical (±1g), when open it tilts
  float verticalComponent = abs(gz);
  
  // If vertical component is significantly less than 1g, door is likely open/tilted
  bool doorOpen = (verticalComponent < TILT_THRESHOLD);
  
  return doorOpen;
}

/**
 * Detects if overhead room lights are on using photoresistor
 * Returns true if light level exceeds threshold
 */
bool areOverheadLightsOn() {
  int lightLevel = analogRead(PHOTORESISTOR_PIN);
  
  // Higher value = more light (assuming LDR connected to 5V through voltage divider)
  // Adjust threshold based on your lighting conditions
  bool lightsOn = (lightLevel > LIGHT_THRESHOLD);
  
  return lightsOn;
}

/**
 * Controls the 12V LED strips via MOSFET
 * @param on - true to turn on, false to turn off
 */
void setLEDStrips(bool on) {
  if (on) {
    // Turn on LED strips (full brightness via PWM)
    analogWrite(LED_CONTROL_PIN, 255);
  } else {
    // Turn off LED strips
    analogWrite(LED_CONTROL_PIN, 0);
  }
}

