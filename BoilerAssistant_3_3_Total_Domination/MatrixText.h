/*
 * Boiler Assistant - text on the 12x8 LED matrices.
 *
 * Text is drawn into a strip of columns, one byte per column with bit 0 the
 * top row, so one strip can span the UNO R4 WiFi's own matrix and a Modulino
 * LED Matrix side by side. The 3x5 font has one blank column between
 * characters: 4 pixels per character, 3 per matrix. Rows 1-5 hold the text.
 */
#ifndef MATRIX_TEXT_H
#define MATRIX_TEXT_H

#include <Arduino.h>
#include "MatrixFont.h"

static const uint8_t MATRIX_CHAR_WIDTH = MATRIX_FONT_WIDTH + 1;
static const uint8_t MATRIX_TEXT_TOP_ROW = 1;

// Width of text in pixels.
uint16_t matrixtext_width(const char* text);

// Draws the `width` columns of text that start `offset` pixels in. A negative
// offset starts the text further right, so it can scroll in from the edge.
void matrixtext_render(const char* text, int16_t offset, uint8_t* columns, uint8_t width);

// The same, but the text repeats with `gap` blank pixels after each copy, so
// it can scroll round continuously. Offset 0 is the start of the text.
void matrixtext_renderLoop(const char* text, uint16_t offset, uint8_t gap, uint8_t* columns, uint8_t width);

// Grayscale frames for the Modulino LED Matrix: 8 rows of 12 pixels from the
// top left, two pixels per byte with the left one in the high nibble, 0 off
// to 15 brightest.
static const uint8_t MATRIX_GRAYSCALE_BYTES = 48;
static const uint8_t MATRIX_LEVEL_MAX = 15;

// Converts 12 columns (as above) to a grayscale frame with every lit pixel at
// `level`. Levels above MATRIX_LEVEL_MAX are treated as MATRIX_LEVEL_MAX.
void matrixtext_toGrayscale(const uint8_t columns[12], uint8_t level, uint8_t frame[MATRIX_GRAYSCALE_BYTES]);

#endif
