// Host tests for the front panel logic (PanelLogic.cpp) and the looping
// matrix marquee (MatrixText.cpp).
#include "TestFramework.h"

#include "MatrixText.h"
#include "PanelLogic.h"

#include <string.h>

static bool same(const char* a, const char* b) { return strcmp(a, b) == 0; }

TEST(key_wheel_starts_on_one_and_wraps_both_ways) {
    KeyWheel wheel;
    keywheel_reset(wheel);
    CHECK(keywheel_selected(wheel) == '1');
    keywheel_turn(wheel, -1);
    CHECK(keywheel_selected(wheel) == 'D');
    keywheel_turn(wheel, -3);
    CHECK(keywheel_selected(wheel) == 'A');
    keywheel_turn(wheel, 5);  // past 'D' and round to '1'
    CHECK(keywheel_selected(wheel) == '2');
    keywheel_turn(wheel, 16 * 3 + 8);
    CHECK(keywheel_selected(wheel) == '0');
    keywheel_turn(wheel, 1);
    CHECK(keywheel_selected(wheel) == '#');
}

TEST(key_wheel_sends_the_selected_key_when_a_short_press_is_released) {
    KeyWheel wheel;
    keywheel_reset(wheel);
    keywheel_turn(wheel, 2);
    CHECK(keywheel_button(wheel, false, 0) == 0);
    CHECK(keywheel_button(wheel, true, 100) == 0);
    CHECK(keywheel_button(wheel, true, 300) == 0);
    CHECK(keywheel_button(wheel, false, 350) == '3');
    CHECK(keywheel_button(wheel, false, 400) == 0);
}

TEST(key_wheel_sends_star_once_for_a_long_press) {
    KeyWheel wheel;
    keywheel_reset(wheel);
    CHECK(keywheel_button(wheel, true, 1000) == 0);
    CHECK(keywheel_button(wheel, true, 1000 + PANEL_LONG_PRESS_MS - 1) == 0);
    CHECK(keywheel_button(wheel, true, 1000 + PANEL_LONG_PRESS_MS) == '*');
    CHECK(keywheel_button(wheel, true, 5000) == 0);
    CHECK(keywheel_button(wheel, false, 5100) == 0);  // no key on release
    CHECK(keywheel_button(wheel, true, 6000) == 0);   // the next press is short again
    CHECK(keywheel_button(wheel, false, 6100) == '1');
}

TEST(key_wheel_reset_forgets_a_press) {
    KeyWheel wheel;
    keywheel_reset(wheel);
    keywheel_button(wheel, true, 0);
    keywheel_reset(wheel);
    CHECK(keywheel_button(wheel, false, 10) == 0);
}

TEST(panel_join_trims_lines_and_skips_blank_ones) {
    const char* lines[4] = {" SENSOR FAULT LOCK ", "", " SYSTEM STOPPED    ", " PRESS * TO RESET  "};
    char out[96];
    paneltext_join(lines, 0, 4, out, sizeof(out));
    CHECK(same(out, "SENSOR FAULT LOCK  SYSTEM STOPPED  PRESS * TO RESET"));
}

TEST(panel_join_starts_at_a_line_and_wraps_round) {
    const char* lines[4] = {"EXHAUST SETPOINT  ", "CURRENT: 350F", "NEW: 17", "*=BACK   #=SAVE    "};
    char out[96];
    paneltext_join(lines, 2, 4, out, sizeof(out));
    CHECK(same(out, "NEW: 17  *=BACK  #=SAVE  EXHAUST SETPOINT  CURRENT: 350F"));
    paneltext_join(lines, 3, 1, out, sizeof(out));
    CHECK(same(out, "*=BACK  #=SAVE"));
}

TEST(panel_join_reads_no_more_than_the_lcd_shows) {
    const char* lines[4] = {"12345678901234567890EXTRA", "", "", ""};
    char out[96];
    paneltext_join(lines, 0, 4, out, sizeof(out));
    CHECK(same(out, "12345678901234567890"));
}

TEST(panel_join_stops_at_the_buffer_size) {
    const char* lines[4] = {"ABCDEFGHIJ", "KLMNOPQRST", "", ""};
    char out[8];
    paneltext_join(lines, 0, 4, out, sizeof(out));
    CHECK(same(out, "ABCDEFG"));
}

TEST(panel_option_finds_menu_items_and_key_hints) {
    const char* menu[4] = {"1: EXHAUST SETPOINT", "2: CLAMP/DBAND/BOOST", "3: DEADZONE FAN    ", "4: EMBER GUARDIAN  "};
    const char* edit[4] = {"EXHAUST SETPOINT  ", "CURRENT: 350F", "NEW: 17", "*=BACK   #=SAVE    "};
    const char* ota[4] = {"NEW FIRMWARE", "", "BOILER WILL IDLE   ", "A:UPDATE  B:CANCEL "};
    char out[32];
    CHECK(paneltext_option(menu, '2', out, sizeof(out)) && same(out, "2: CLAMP/DBAND/BOOST"));
    CHECK(paneltext_option(menu, '3', out, sizeof(out)) && same(out, "3: DEADZONE FAN"));
    CHECK(!paneltext_option(menu, '5', out, sizeof(out)));
    CHECK(paneltext_option(edit, '#', out, sizeof(out)) && same(out, "#=SAVE"));
    CHECK(paneltext_option(edit, '*', out, sizeof(out)) && same(out, "*=BACK"));
    CHECK(paneltext_option(ota, 'B', out, sizeof(out)) && same(out, "B:CANCEL"));
    CHECK(paneltext_option(ota, 'A', out, sizeof(out)) && same(out, "A:UPDATE"));
}

TEST(panel_option_needs_the_key_at_the_start_of_a_word) {
    const char* lines[4] = {"PRESS * TO RESET", "SET:350F", "W/A:12", ""};
    char out[32];
    CHECK(!paneltext_option(lines, '*', out, sizeof(out)));
    CHECK(!paneltext_option(lines, 'A', out, sizeof(out)));
}

TEST(matrix_loop_repeats_the_text_after_the_gap) {
    uint8_t loop[24], plain[24];
    const uint8_t gap = 4;
    uint16_t period = matrixtext_width("12") + gap;  // 12 pixels
    matrixtext_renderLoop("12", 0, gap, loop, 24);
    matrixtext_render("12", 0, plain, 12);
    CHECK(memcmp(loop, plain, 12) == 0);
    CHECK(memcmp(loop + period, plain, 12) == 0);  // the next copy
    matrixtext_renderLoop("12", 5, gap, loop, 24);
    matrixtext_render("12", 5, plain, 7);
    CHECK(memcmp(loop, plain, 7) == 0);
    matrixtext_renderLoop("12", period + 5, gap, plain, 24);  // a whole period on looks the same
    CHECK(memcmp(loop, plain, 24) == 0);
}

TEST(matrix_loop_of_nothing_is_blank) {
    uint8_t columns[12];
    memset(columns, 0xFF, sizeof(columns));
    matrixtext_renderLoop("", 3, 0, columns, 12);
    for (uint8_t x = 0; x < 12; ++x) CHECK(columns[x] == 0);
}
