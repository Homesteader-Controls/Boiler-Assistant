// Host tests for text on the LED matrices (MatrixText.cpp).
#include "TestFramework.h"

#include "MatrixText.h"

#include <string.h>

static const uint8_t STRIP = 24;  // the board's matrix and a Modulino side by side

static bool lit(const uint8_t* columns, uint8_t x, uint8_t y) {
    return columns[x] & (1 << y);
}

// The glyph's pixel from the font table, at the row the text is drawn on.
static bool fontPixel(char c, uint8_t x, uint8_t y) {
    return (MATRIX_FONT[(uint8_t)c - MATRIX_FONT_FIRST][x] << MATRIX_TEXT_TOP_ROW) & (1 << y);
}

static bool blank(const uint8_t* columns, uint8_t width) {
    for (uint8_t x = 0; x < width; ++x) if (columns[x]) return false;
    return true;
}

TEST(matrix_text_columns_hold_the_top_row_in_bit_zero) {
    uint8_t columns[STRIP];
    matrixtext_render("", 0, columns, STRIP);
    CHECK(blank(columns, STRIP));
    // "-" is the middle row of the 5-row font, drawn from row 1: row 3.
    matrixtext_render("-", 0, columns, STRIP);
    CHECK(columns[0] == 0x08 && columns[1] == 0x08 && columns[2] == 0x08 && columns[3] == 0);
}

TEST(matrix_text_matches_the_font) {
    uint8_t columns[STRIP];
    matrixtext_render("B7%", 0, columns, STRIP);
    for (uint8_t y = 0; y < 8; ++y) {
        for (uint8_t x = 0; x < MATRIX_FONT_WIDTH; ++x) {
            CHECK(lit(columns, x, y) == fontPixel('B', x, y));
            CHECK(lit(columns, x + MATRIX_CHAR_WIDTH, y) == fontPixel('7', x, y));
            CHECK(lit(columns, x + 2 * MATRIX_CHAR_WIDTH, y) == fontPixel('%', x, y));
        }
    }
    CHECK(columns[3] == 0 && columns[7] == 0 && columns[11] == 0);  // gaps between characters
    for (uint8_t x = 0; x < STRIP; ++x) CHECK(!lit(columns, x, 0) && !lit(columns, x, 6) && !lit(columns, x, 7));
}

TEST(matrix_text_scrolls_by_offset) {
    uint8_t columns[STRIP];
    matrixtext_render("1", -5, columns, STRIP);   // five pixels in from the left edge
    CHECK(blank(columns, 5));
    for (uint8_t y = 0; y < 8; ++y)
        for (uint8_t x = 0; x < MATRIX_FONT_WIDTH; ++x) CHECK(lit(columns, x + 5, y) == fontPixel('1', x, y));
    matrixtext_render("12", MATRIX_CHAR_WIDTH, columns, STRIP);  // second character at the left edge
    for (uint8_t y = 0; y < 8; ++y)
        for (uint8_t x = 0; x < MATRIX_FONT_WIDTH; ++x) CHECK(lit(columns, x, y) == fontPixel('2', x, y));
    matrixtext_render("12", 2 * MATRIX_CHAR_WIDTH, columns, STRIP);  // scrolled past the end
    CHECK(blank(columns, STRIP));
}

TEST(matrix_text_fills_only_the_requested_width) {
    uint8_t columns[STRIP + 1];
    columns[12] = 0xA5;
    matrixtext_render("88888888", 0, columns, 12);
    CHECK(columns[12] == 0xA5);
}

TEST(matrix_text_shows_lower_case_as_upper_case) {
    uint8_t lower[STRIP], upper[STRIP];
    matrixtext_render("ok", 0, lower, STRIP);
    matrixtext_render("OK", 0, upper, STRIP);
    CHECK(memcmp(lower, upper, STRIP) == 0);
}

TEST(matrix_text_shows_unknown_characters_as_question_marks) {
    uint8_t unknown[STRIP], question[STRIP];
    matrixtext_render("~\xB0", 0, unknown, STRIP);
    matrixtext_render("??", 0, question, STRIP);
    CHECK(memcmp(unknown, question, STRIP) == 0);
}

TEST(matrix_text_width_is_four_pixels_per_character) {
    CHECK(matrixtext_width("") == 0);
    CHECK(matrixtext_width("TANK 172F") == 36);
}
