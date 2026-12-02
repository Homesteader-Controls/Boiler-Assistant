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

#endif
