/*
 * Boiler Assistant - minimal Modulino drivers. See ModulinoLite.h.
 */
#include "ModulinoLite.h"
#include <Wire.h>
#include <string.h>

#if defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_UNO_Q) || defined(ARDUINO_VENTUNO_Q)
#define QWIIC Wire1
#else
#define QWIIC Wire
#endif

// 7-bit addresses. Arduino_Modulino lists them doubled (Knob 0x74/0x76,
// Buzzer 0x3C) and halves them when it scans; matrices use theirs as is.
static const uint8_t KNOB_ADDRESSES[] = { 0x3A, 0x3B };
static const uint8_t BUZZER_ADDRESS = 0x1E;
static const uint8_t MATRIX_GRAYSCALE_FRAME_BYTES = 48;

static uint8_t knobAddress = 0;
static bool buzzerReady = false;

static bool present(uint8_t address) {
    QWIIC.beginTransmission(address);
    return QWIIC.endTransmission() == 0;
}

// Reads `length` data bytes, skipping the node's leading address byte.
static bool readNode(uint8_t address, uint8_t* data, uint8_t length) {
    uint8_t total = length + 1;
    if (QWIIC.requestFrom(address, total) != total) {
        while (QWIIC.available()) QWIIC.read();
        return false;
    }
    QWIIC.read();
    for (uint8_t i = 0; i < length; ++i) data[i] = QWIIC.read();
    return true;
}

static bool writeNode(uint8_t address, const uint8_t* data, uint8_t length) {
    QWIIC.beginTransmission(address);
    QWIIC.write(data, length);
    return QWIIC.endTransmission() == 0;
}

void modulino_beginBus() {
#ifdef ARDUINO_UNOR4_WIFI
    // Clock out any transfer a node was left in, as Arduino_Modulino does.
    pinMode(WIRE1_SCL_PIN, OUTPUT);
    for (uint8_t i = 0; i < 20; ++i) {
        digitalWrite(WIRE1_SCL_PIN, HIGH);
        digitalWrite(WIRE1_SCL_PIN, LOW);
    }
#endif
    QWIIC.begin();
    QWIIC.setClock(100000);
#ifdef ARDUINO_ARCH_RENESAS
    QWIIC.setWireTimeout(25000, true);  // a stuck node must not stall the burn loop
#endif
}

bool modulino_knobBegin() {
    for (uint8_t address : KNOB_ADDRESSES) {
        if (present(address)) {
            knobAddress = address;
            return true;
        }
    }
    return false;
}

bool modulino_knobRead(int16_t& position, bool& pressed) {
    uint8_t data[3];
    if (!knobAddress || !readNode(knobAddress, data, sizeof(data))) return false;
    position = (int16_t)(data[0] | (data[1] << 8));
    pressed = data[2] != 0;
    return true;
}

bool modulino_buzzerBegin() {
    buzzerReady = present(BUZZER_ADDRESS);
    return buzzerReady;
}

bool modulino_buzzerTone(uint32_t hz, uint32_t ms) {
    if (!buzzerReady) return false;
    uint8_t data[8];
    if (!hz) ms = 0;
    memcpy(data, &hz, 4);  // little-endian, as Arduino_Modulino sends it
    memcpy(data + 4, &ms, 4);
    return writeNode(BUZZER_ADDRESS, data, sizeof(data));
}

bool modulino_matrixBegin(uint8_t address) {
    uint8_t mode[3];
    if (!readNode(address, mode, sizeof(mode))) return false;
    // A matrix reports its mode. Anything else at the address is left alone.
    bool grayscale = memcmp(mode, "GS4", 3) == 0;
    if (!grayscale && memcmp(mode, "MON", 3) != 0) return false;
    // Select on/off ("MON"). The node expects a message the size of a frame
    // in the mode it is in now: 48 bytes in grayscale, otherwise 12.
    uint8_t message[MATRIX_GRAYSCALE_FRAME_BYTES] = { 'M', 'O', 'N' };
    if (!writeNode(address, message, grayscale ? MATRIX_GRAYSCALE_FRAME_BYTES : MATRIX_FRAME_BYTES)) return false;
    delay(1);  // Arduino_Modulino waits this long for the switch
    return true;
}

bool modulino_matrixShow(uint8_t address, const uint8_t frame[MATRIX_FRAME_BYTES]) {
    return writeNode(address, frame, MATRIX_FRAME_BYTES);
}
