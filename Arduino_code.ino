#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Arduino.h>



#define signal_carre 1
// Configuration pour 250 Hz et 20% de Duty Cycle
const unsigned long timeHigh = 5000;  // 20% de 4000 µs
const unsigned long timeLow = 5000;  // 800 µs + 3200 µs = 4000 µs (250 Hz)
unsigned long previousMicros = 0;
bool pinState = LOW;

#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

BLECharacteristic *pCharacteristic;
bool deviceConnected = false;

#define ADC_PIN 4
#define SAMPLE_RATE_HZ 1000
#define SAMPLES_PER_PACKET 10

uint16_t buffer[SAMPLES_PER_PACKET];
int bufIndex = 0;



class MyServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) { deviceConnected = true; }
  void onDisconnect(BLEServer* pServer) { deviceConnected = false; BLEDevice::startAdvertising(); }
};

// --- Variables pour les 2 tâches indépendantes ---
unsigned long lastSample = 0;
unsigned long lastLedUpdate = 0;
const unsigned long LED_STEP_US = 78;  // intervalle visé entre 2 points du waveTable
int ledIndex = 0;

void setup() {

  pinMode(signal_carre, OUTPUT);
  Serial.begin(115200);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  pinMode(ADC_PIN, INPUT);

  BLEDevice::init("ESP32_PPG");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  BLEService *pService = pServer->createService(SERVICE_UUID);
  pCharacteristic = pService->createCharacteristic(
    CHARACTERISTIC_UUID, BLECharacteristic::PROPERTY_NOTIFY
  );
  pCharacteristic->addDescriptor(new BLE2902());
  pService->start();
  pServer->getAdvertising()->start();

  Serial.println("ESP32 prêt.");
}

void loop() {
  unsigned long currentMicros = micros();

  if (pinState == HIGH && (currentMicros - previousMicros >= timeHigh)) {
    pinState = LOW;
    digitalWrite(signal_carre, pinState);
    previousMicros = currentMicros;
  } 
  else if (pinState == LOW && (currentMicros - previousMicros >= timeLow)) {
    pinState = HIGH;
    digitalWrite(signal_carre, pinState);
    previousMicros = currentMicros;
  }
  unsigned long now = micros();


  // --- TÂCHE 2 : échantillonnage ADC, indépendant du reste ---
  if (now - lastSample >= (1000000 / SAMPLE_RATE_HZ)) {
    lastSample = now;

    uint32_t somme = 0;
    for (int i = 0; i < 8; i++) {
      somme += analogRead(ADC_PIN);
    }
    uint16_t val_lissee = somme / 8;

    buffer[bufIndex++] = val_lissee;

    if (bufIndex >= SAMPLES_PER_PACKET) {
      if (deviceConnected) {
        pCharacteristic->setValue((uint8_t*)buffer, sizeof(buffer));
        pCharacteristic->notify();
      }
      bufIndex = 0;
    }
  }
}