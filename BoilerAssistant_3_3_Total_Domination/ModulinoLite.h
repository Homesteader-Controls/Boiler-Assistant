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

// Buzzer: plays hz for ms milliseconds; hz 0 silences it.
bool modulino_buzzerBegin();
void modulino_buzzerTone(uint32_t hz, uint32_t ms);

// LED Matrix (blue LEDs), landscape: 12 columns from the left, one byte each,
// bit 0 the top row. That is the node's native order; Arduino_Modulino's
// "horizontal" mode converts to it, and its default "vertical" mode turns the
// picture 90 degrees. The node also has a 16-level grayscale mode (48-byte
// frames), not used here.
bool modulino_matrixBegin();
bool modulino_matrixShow(const uint8_t frame[MATRIX_FRAME_BYTES]);

#endif
