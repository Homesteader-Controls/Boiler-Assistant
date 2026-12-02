/*
 * Boiler Assistant - text on the 12x8 LED matrices. See MatrixText.h.
 */
#include "MatrixText.h"
#include <string.h>

static uint8_t glyphColumn(char c, uint8_t column) {
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    if ((uint8_t)c < MATRIX_FONT_FIRST || (uint8_t)c > MATRIX_FONT_LAST) c = '?';
    return MATRIX_FONT[(uint8_t)c - MATRIX_FONT_FIRST][column];
}

uint16_t matrixtext_width(const char* text) {
    return (uint16_t)(strlen(text) * MATRIX_CHAR_WIDTH);
}

void matrixtext_render(const char* text, int16_t offset, uint8_t* columns, uint8_t width) {
    size_t length = strlen(text);
    for (uint8_t x = 0; x < width; ++x) {
        int16_t column = offset + x;
        size_t index = (size_t)column / MATRIX_CHAR_WIDTH;
        uint8_t part = (uint8_t)(column % MATRIX_CHAR_WIDTH);
        bool drawn = column >= 0 && index < length && part < MATRIX_FONT_WIDTH;
        columns[x] = drawn ? (uint8_t)(glyphColumn(text[index], part) << MATRIX_TEXT_TOP_ROW) : 0;
    }
}

void matrixtext_toGrayscale(const uint8_t columns[12], uint8_t level, uint8_t frame[MATRIX_GRAYSCALE_BYTES]) {
    if (level > MATRIX_LEVEL_MAX) level = MATRIX_LEVEL_MAX;
    memset(frame, 0, MATRIX_GRAYSCALE_BYTES);
    for (uint8_t y = 0; y < 8; ++y) {
        for (uint8_t x = 0; x < 12; ++x) {
            if (columns[x] & (1 << y)) {
                uint8_t pixel = y * 12 + x;
                frame[pixel / 2] |= (pixel % 2) ? level : (uint8_t)(level << 4);
            }
        }
    }
}
