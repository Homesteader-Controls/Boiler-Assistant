// Fake board for host tests. See FakeBoard.h.
#include "FakeBoard.h"

#include "DataLogger.h"
#include "EEPROMStorage.h"
#include "FanDimmer.h"
#include "OTAUpdater.h"
#include "WiFiProvisioning.h"

HostSerial Serial;

namespace fake {
unsigned long nowMs = 5000;  // boards reach loop() a few seconds after reset
uint8_t pins[HOST_PIN_COUNT] = {};
bool otaActive = false;
bool sdReady = false;
int fanPercent = 0;
int burnsRecorded = 0;
}

unsigned long millis() { return fake::nowMs; }
unsigned long micros() { return fake::nowMs * 1000UL; }
void delay(unsigned long ms) { fake::nowMs += ms; }
void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t pin, uint8_t value) { if (pin < HOST_PIN_COUNT) fake::pins[pin] = value; }
int digitalRead(uint8_t pin) { return pin < HOST_PIN_COUNT ? fake::pins[pin] : LOW; }

long map(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// Fan output: the real driver clamps to 0-100 and reports what it applied.
int fan_dimmer_setPercent(int percent) {
    fake::fanPercent = constrain(percent, 0, 100);
    return fake::fanPercent;
}

// Adaptive-learning storage: factory defaults, nothing persisted.
float eeprom_loadAdaptiveSlope() { return 1.0f; }
void eeprom_saveAdaptiveSlope(float) {}
bool eeprom_loadAdaptiveLearning() { return false; }
void eeprom_saveAdaptiveLearning(bool) {}
uint8_t eeprom_loadPredictLookahead() { return PREDICT_LOOKAHEAD_DEFAULT_SEC; }
void eeprom_savePredictLookahead(uint8_t) {}

bool ota_isActive() { return fake::otaActive; }
unsigned long wifi_prov_cachedUTC() { return 0; }  // no network time
bool datalogger_ready() { return fake::sdReady; }
void datalogger_recordHistoryBurn(uint32_t, uint32_t) { ++fake::burnsRecorded; }
