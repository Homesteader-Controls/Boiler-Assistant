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

// LED Matrix (blue LEDs), landscape: show() takes 12 columns from the left,
// one byte each, bit 0 the top row (as MatrixText.h draws them). The node
// runs in its grayscale mode so the blue can be dimmed: setLevel() takes 1
// (dimmest) to 15 (full, the default) for lit pixels. On the bench, full
// brightness was the closest match to the red board matrix.
bool modulino_matrixBegin();
void modulino_matrixSetLevel(uint8_t level);
bool modulino_matrixShow(const uint8_t frame[MATRIX_FRAME_BYTES]);

#endif
