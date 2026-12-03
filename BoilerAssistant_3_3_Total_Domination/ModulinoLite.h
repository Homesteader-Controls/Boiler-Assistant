/*
 * Boiler Assistant - minimal drivers for Arduino Modulino nodes on the Qwiic
 * connector: Knob, Buzzer and LED Matrix.
 *
 * The official Arduino_Modulino library is larger than the UNO R4 has room
 * for, so these talk to the nodes directly, following Arduino_Modulino 0.10.0:
 * a read returns the node's address byte first, then the data.
 *
 * The Qwiic connector is its own I2C bus (Wire1 on the UNO R4 WiFi, UNO Q and
 * VENTUNO Q), separate from the LCD, keypad and BME280 on Wire.
 */
#ifndef MODULINO_LITE_H
#define MODULINO_LITE_H

#include <Arduino.h>

static const uint8_t MATRIX_WIDTH = 12;
static const uint8_t MATRIX_HEIGHT = 8;
static const uint8_t MATRIX_FRAME_BYTES = 12;

// Starts the Qwiic bus. Call once before the begin functions below.
void modulino_beginBus();

// Knob: a rotary encoder with a push button. begin() returns true when a
// Knob answers. read() returns false if the Knob did not answer.
bool modulino_knobBegin();
bool modulino_knobRead(int16_t& position, bool& pressed);

// Buzzer: plays hz for ms milliseconds; hz 0 silences it. tone() returns
// false if the Buzzer did not answer.
bool modulino_buzzerBegin();
bool modulino_buzzerTone(uint32_t hz, uint32_t ms);

// LED Matrix (blue LEDs), landscape: show() takes 12 columns from the left,
// one byte each, bit 0 the top row (as MatrixText.h draws them). It runs in
// the node's on/off mode, at full brightness: the closest match to the red
// board matrix on the bench. (The node can also dim; see
// matrixtext_toGrayscale().) New matrices answer at 0x39; Arduino's
// AddressChanger sketch gives more matrices addresses of their own.
// Both return false if the matrix did not answer.
static const uint8_t MODULINO_MATRIX_ADDRESS = 0x39;
bool modulino_matrixBegin(uint8_t address);
bool modulino_matrixShow(uint8_t address, const uint8_t frame[MATRIX_FRAME_BYTES]);

#endif
