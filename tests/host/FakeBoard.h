// Fake board for host tests: a controllable clock, pin states, and recorders
// for the outputs and services the control logic talks to.
#pragma once
#include <Arduino.h>

namespace fake {
extern unsigned long nowMs;          // value returned by millis()
extern uint8_t pins[HOST_PIN_COUNT]; // last digitalWrite() per pin
extern bool otaActive;               // ota_isActive()
extern bool sdReady;                 // datalogger_ready()
extern int fanPercent;               // last fan_dimmer_setPercent() request
extern int burnsRecorded;            // datalogger_recordHistoryBurn() calls
}
