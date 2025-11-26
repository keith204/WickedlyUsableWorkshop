/*
 * User-Aware Workbench Light Strip Controller
 * 
 * Controls a 16' SK6812 RGBW LED strip (12V, 50 chips, 150 LEDs total)
 * Provides subtle automatic lighting based on motion and overhead light status
 * 
 * Logic:
 * - Motion detected + Overhead lights OFF → Dark blue night light
 * - Motion detected + Overhead lights ON → Warm purple for workbench vibrance
 * 
 * Features:
 * - Smooth color transitions (no harsh flashes)
 * - Automatic fade-in when entering room
 * - Seamless transitions between states
 * 
 * Components:
 * - Arduino Uno R3
 * - SK6812 RGBW LED strip (12V, 50 addressable chips)
 * - PIR motion sensor
 * - Photoresistor (LDR) for overhead light detection
 * - Level shifter (74AHCT125) recommended for reliable data transmission
 * - 12V power supply for LED strip
 */

#include <FastLED.h>

// LED strip configuration
// Note: Requires FastLED library v3.4.0 or later for RGBW support
// Install via: Sketch > Include Library > Manage Libraries > Search "FastLED"
#define LED_PIN 6                    // Data pin for LED strip
#define NUM_LEDS 50                   // 50 addressable chips (150 LEDs total on 12V strip)
#define LED_TYPE SK6812RGBW          // SK6812 with RGBW
#define COLOR_ORDER RGBW              // Color order for SK6812
#define BRIGHTNESS 255                // Max brightness (will be adjusted per state)

// Sensor pins
#define MOTION_SENSOR_PIN 2           // PIR motion sensor (interrupt-capable pin)
#define PHOTORESISTOR_PIN A0          // Photoresistor analog input

// Timing and thresholds
#define MOTION_TIMEOUT 300000         // 5 minutes - how long to stay on after last motion (ms)
#define LIGHT_THRESHOLD 500           // Adjust based on your overhead lighting (0-1023)
#define FADE_SPEED 2                  // Steps per update (higher = faster, 1-10 recommended)
#define UPDATE_INTERVAL 20            // Milliseconds between updates (smooth animation)

// Color definitions (RGBW values)
// Dark blue night light (subtle, low brightness)
#define NIGHT_BLUE_R 5
#define NIGHT_BLUE_G 10
#define NIGHT_BLUE_B 30
#define NIGHT_BLUE_W 0
#define NIGHT_BLUE_BRIGHTNESS 30      // Low brightness for night light

// Warm purple for workbench vibrance (reds, blues, warm whites)
#define PURPLE_R 40
#define PURPLE_G 10
#define PURPLE_B 50
#define PURPLE_W 25                   // Warm white component
#define PURPLE_BRIGHTNESS 80          // Moderate brightness to add vibrance

// State machine
enum LightingState {
  STATE_OFF,
  STATE_FADING_TO_NIGHT,
  STATE_NIGHT_BLUE,
  STATE_TRANSITIONING_TO_PURPLE,
  STATE_PURPLE,
  STATE_FADING_OUT
};

LightingState currentState = STATE_OFF;
LightingState targetState = STATE_OFF;

// Motion detection
volatile bool motionDetected = false;
unsigned long lastMotionTime = 0;
bool motionActive = false;

// Current color values (for smooth transitions)
struct Color {
  uint8_t r;
  uint8_t g;
  uint8_t b;
  uint8_t w;
  uint8_t brightness;
};

Color currentColor = {0, 0, 0, 0, 0};
Color targetColor = {0, 0, 0, 0, 0};

// LED array
CRGBW leds[NUM_LEDS];

void setup() {
  Serial.begin(9600);
  
  // Initialize LED strip
  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS);
  FastLED.setBrightness(BRIGHTNESS);
  FastLED.clear();
  FastLED.show();
  
  // Initialize motion sensor
  pinMode(MOTION_SENSOR_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(MOTION_SENSOR_PIN), motionISR, RISING);
  
  // Initialize photoresistor pin (analog, no setup needed)
  
  Serial.println("Workbench Lighting Controller initialized");
  Serial.println("Waiting for motion...");
}

void loop() {
  // Update motion status
  updateMotionStatus();
  
  // Read overhead light status
  bool overheadLightsOn = areOverheadLightsOn();
  
  // Determine target state based on conditions
  determineTargetState(overheadLightsOn);
  
  // Update state machine
  updateStateMachine();
  
  // Smoothly transition colors
  updateColorTransition();
  
  // Apply color to LEDs
  applyColorToStrip();
  
  // Show LEDs
  FastLED.show();
  
  delay(UPDATE_INTERVAL);
}

/**
 * Interrupt service routine for motion sensor
 */
void motionISR() {
  motionDetected = true;
  lastMotionTime = millis();
}

/**
 * Update motion status (debounced and timeout handling)
 */
void updateMotionStatus() {
  unsigned long currentTime = millis();
  
  if (motionDetected) {
    motionDetected = false;
    motionActive = true;
    lastMotionTime = currentTime;
  }
  
  // Check if motion timeout has elapsed
  if (motionActive && (currentTime - lastMotionTime > MOTION_TIMEOUT)) {
    motionActive = false;
  }
}

/**
 * Detects if overhead room lights are on using photoresistor
 */
bool areOverheadLightsOn() {
  int lightLevel = analogRead(PHOTORESISTOR_PIN);
  return (lightLevel > LIGHT_THRESHOLD);
}

/**
 * Determines the target state based on motion and overhead lights
 */
void determineTargetState(bool overheadLightsOn) {
  if (!motionActive) {
    // No motion - fade out
    targetState = STATE_OFF;
  } else if (overheadLightsOn) {
    // Motion + overhead lights on → purple vibrance
    targetState = STATE_PURPLE;
  } else {
    // Motion + overhead lights off → night blue
    targetState = STATE_NIGHT_BLUE;
  }
}

/**
 * State machine to handle transitions
 */
void updateStateMachine() {
  // If target state changed, initiate transition
  if (targetState != currentState) {
    switch (targetState) {
      case STATE_OFF:
        if (currentState != STATE_FADING_OUT) {
          currentState = STATE_FADING_OUT;
          setTargetColor(0, 0, 0, 0, 0);
        }
        break;
        
      case STATE_NIGHT_BLUE:
        if (currentState == STATE_OFF || currentState == STATE_FADING_OUT) {
          currentState = STATE_FADING_TO_NIGHT;
          setTargetColor(NIGHT_BLUE_R, NIGHT_BLUE_G, NIGHT_BLUE_B, NIGHT_BLUE_W, NIGHT_BLUE_BRIGHTNESS);
        } else if (currentState == STATE_PURPLE || currentState == STATE_TRANSITIONING_TO_PURPLE) {
          // Transitioning from purple to night blue
          currentState = STATE_FADING_TO_NIGHT;
          setTargetColor(NIGHT_BLUE_R, NIGHT_BLUE_G, NIGHT_BLUE_B, NIGHT_BLUE_W, NIGHT_BLUE_BRIGHTNESS);
        }
        break;
        
      case STATE_PURPLE:
        if (currentState == STATE_NIGHT_BLUE || currentState == STATE_FADING_TO_NIGHT) {
          // Transitioning from night blue to purple
          currentState = STATE_TRANSITIONING_TO_PURPLE;
          setTargetColor(PURPLE_R, PURPLE_G, PURPLE_B, PURPLE_W, PURPLE_BRIGHTNESS);
        } else if (currentState == STATE_OFF || currentState == STATE_FADING_OUT) {
          // Coming from off, go through night blue first for smooth transition
          currentState = STATE_FADING_TO_NIGHT;
          setTargetColor(NIGHT_BLUE_R, NIGHT_BLUE_G, NIGHT_BLUE_B, NIGHT_BLUE_W, NIGHT_BLUE_BRIGHTNESS);
          // Will transition to purple on next loop if still needed
        }
        break;
    }
  }
  
  // Check if we've reached target state
  if (colorsMatch(currentColor, targetColor)) {
    switch (targetState) {
      case STATE_OFF:
        currentState = STATE_OFF;
        break;
      case STATE_NIGHT_BLUE:
        currentState = STATE_NIGHT_BLUE;
        break;
      case STATE_PURPLE:
        currentState = STATE_PURPLE;
        break;
    }
  }
  
  // Special case: if we're fading to night but target is purple, transition after a brief moment
  if (currentState == STATE_FADING_TO_NIGHT && targetState == STATE_PURPLE) {
    if (colorsMatch(currentColor, targetColor)) {
      // Reached night blue, now transition to purple
      currentState = STATE_TRANSITIONING_TO_PURPLE;
      setTargetColor(PURPLE_R, PURPLE_G, PURPLE_B, PURPLE_W, PURPLE_BRIGHTNESS);
    }
  }
}

/**
 * Set target color for smooth transition
 */
void setTargetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t w, uint8_t brightness) {
  targetColor.r = r;
  targetColor.g = g;
  targetColor.b = b;
  targetColor.w = w;
  targetColor.brightness = brightness;
}

/**
 * Smoothly transition current color toward target color
 */
void updateColorTransition() {
  // Transition each color component
  currentColor.r = transitionValue(currentColor.r, targetColor.r);
  currentColor.g = transitionValue(currentColor.g, targetColor.g);
  currentColor.b = transitionValue(currentColor.b, targetColor.b);
  currentColor.w = transitionValue(currentColor.w, targetColor.w);
  currentColor.brightness = transitionValue(currentColor.brightness, targetColor.brightness);
}

/**
 * Transition a single value toward target (smooth fade)
 */
uint8_t transitionValue(uint8_t current, uint8_t target) {
  if (current == target) {
    return current;
  }
  
  if (current < target) {
    uint8_t diff = target - current;
    uint8_t step = max(1, min(FADE_SPEED, diff));
    return min(255, current + step);
  } else {
    uint8_t diff = current - target;
    uint8_t step = max(1, min(FADE_SPEED, diff));
    return max(0, current - step);
  }
}

/**
 * Check if current color matches target color (within tolerance)
 */
bool colorsMatch(Color c1, Color c2) {
  const uint8_t tolerance = 2;
  return (abs(c1.r - c2.r) <= tolerance &&
          abs(c1.g - c2.g) <= tolerance &&
          abs(c1.b - c2.b) <= tolerance &&
          abs(c1.w - c2.w) <= tolerance &&
          abs(c1.brightness - c2.brightness) <= tolerance);
}

/**
 * Apply current color to entire LED strip with brightness scaling
 */
void applyColorToStrip() {
  // Scale RGBW values by brightness
  uint8_t scaledR = (currentColor.r * currentColor.brightness) / 255;
  uint8_t scaledG = (currentColor.g * currentColor.brightness) / 255;
  uint8_t scaledB = (currentColor.b * currentColor.brightness) / 255;
  uint8_t scaledW = (currentColor.w * currentColor.brightness) / 255;
  
  // Apply to all LEDs
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGBW(scaledR, scaledG, scaledB, scaledW);
  }
  
  // Set global brightness
  FastLED.setBrightness(BRIGHTNESS);
}

