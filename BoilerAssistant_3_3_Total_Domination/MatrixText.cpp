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
