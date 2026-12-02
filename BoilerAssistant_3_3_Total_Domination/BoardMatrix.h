/*
 * Boiler Assistant - the LED matrix built into the UNO R4 WiFi (red LEDs,
 * on or off; the Modulino LED Matrix is blue).
 *
 * Takes the same frames as the Modulino LED Matrix (MatrixText.h): 12
 * columns, one byte each, bit 0 the top row. On boards without a built-in
 * matrix, begin() returns false and show() does nothing.
 */
#ifndef BOARD_MATRIX_H
#define BOARD_MATRIX_H

#include <Arduino.h>

bool boardmatrix_begin();
void boardmatrix_show(const uint8_t columns[12]);

#endif
