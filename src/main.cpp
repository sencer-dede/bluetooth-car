#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

#define SERVICE_UUID "12345678-1234-1234-1234-1234567890ab"
#define CHARACTERISTIC_UUID "abcdefab-1234-5678-1234-abcdefabcdef"

// DRV8833 Pinout - We now attach PWM channels directly to these
#define M1_IN1 26
#define M1_IN2 27
#define M2_IN3 14
#define M2_IN4 13

// PWM Settings
#define pwm_freq 1000
#define pwm_res 8

unsigned long lastPacketTime = 0;

/**
 * DRV8833 Logic:
 * Forward: PWM on IN1, LOW on IN2
 * Reverse: LOW on IN1, PWM on IN2
 * Stop:    LOW on both
 */
void setmotor(int chA, int chB, int speed) {
  speed = constrain(speed, -255, 255);

  if (speed > 0) {
    ledcWrite(chA, speed);
    ledcWrite(chB, 0);
  } 
  else if (speed < 0) {
    ledcWrite(chA, 0);
    ledcWrite(chB, -speed); // Send absolute value to the reverse pin
  } 
  else {
    ledcWrite(chA, 0);
    ledcWrite(chB, 0);
  }
}

void stopmotors() {
  setmotor(M1_IN1, M1_IN2, 0);
  setmotor(M2_IN3, M2_IN4, 0);
}

class controlCallback: public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    // Use c->getData() to get a pointer to the raw bytes directly
    uint8_t* data = c->getData();
    size_t len = c->getLength();

    if (len < 2) return;

    // Read the bytes directly from the buffer
    int8_t throttle = (int8_t)data[0];
    int8_t steering = (int8_t)data[1];

    // Arcade Drive Logic
    int left = throttle + steering;
    int right = throttle - steering;

    // Use the 100-range mapping to match your Flutter app
    left = map(left, -100, 100, -255, 255);
    right = map(right, -100, 100, -255, 255);

    setmotor(M1_IN1, M1_IN2, left);
    setmotor(M2_IN3, M2_IN4, right);

    lastPacketTime = millis();
    
    Serial.printf("T:%d S:%d L:%d R:%d\n", throttle, steering, left, right);
  }
};

void setup() {
  Serial.begin(115200);

  // Attach PWM channels to the pins directly
  ledcAttach(M1_IN1, pwm_freq, pwm_res);
  ledcAttach(M1_IN2, pwm_freq, pwm_res);
  ledcAttach(M2_IN3, pwm_freq, pwm_res);
  ledcAttach(M2_IN4, pwm_freq, pwm_res);

 // Initialize BLE
  BLEDevice::init("bluetooth_car");
  BLEServer *pServer = BLEDevice::createServer();
  BLEService *pService = pServer->createService(SERVICE_UUID);

  BLECharacteristic *pCharacteristic = pService->createCharacteristic(
     CHARACTERISTIC_UUID,
     BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR );

  pCharacteristic->setCallbacks(new controlCallback());
  pService->start();

  // ENHANCED ADVERTISING
  
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID); // Critical for mobile app discovery
  pAdvertising->setScanResponse(true);
  
  BLEDevice::startAdvertising();
  Serial.println("Advertising started...");
  }

  
  void loop() {
   if (millis() - lastPacketTime > 500) { // Slightly tighter safety timeout
    stopmotors();
  }
}