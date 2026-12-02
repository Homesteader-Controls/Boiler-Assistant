/*
 * Boiler Assistant - front panel logic with no hardware: the knob's key
 * wheel and the screen text for the LED matrices. Used by Panel.cpp and the
 * host tests.
 */
#ifndef PANEL_LOGIC_H
#define PANEL_LOGIC_H

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------
 * Key wheel: the Modulino Knob in place of the keypad. Turning steps
 * through the keypad's keys in this order, a short press sends the selected
 * key, and a long press sends '*' (back, and reset an alarm). From '1',
 * steps back reach the menu keys D, C, B and A; '#' (save) follows '0'.
 * ------------------------------------------------------------ */
extern const char PANEL_WHEEL_KEYS[];  // "1234567890#*ABCD"
static const uint8_t PANEL_WHEEL_SIZE = 16;
static const unsigned long PANEL_LONG_PRESS_MS = 800;

struct KeyWheel {
    uint8_t index;              // selected key in PANEL_WHEEL_KEYS
    bool held;                  // button down
    bool longSent;              // '*' already sent for this press
    unsigned long pressedMs;
};

// Selects '1' and forgets any press in progress.
void keywheel_reset(KeyWheel& wheel);
void keywheel_turn(KeyWheel& wheel, int16_t clicks);
char keywheel_selected(const KeyWheel& wheel);
// Call with the button state on every poll. Returns the key to send, or 0:
// the selected key when a short press is released, or '*' once a press has
// lasted PANEL_LONG_PRESS_MS.
char keywheel_button(KeyWheel& wheel, bool pressed, unsigned long now);

/* ------------------------------------------------------------
 * Screen text. A screen is the four 20-character lines the LCD shows.
 * ------------------------------------------------------------ */

// Joins `count` lines starting at line `first` (wrapping round after the
// fourth) into one line for scrolling: each trimmed, blank lines skipped, two
// spaces between lines and at most two spaces in a row.
void paneltext_join(const char* const lines[4], uint8_t first, uint8_t count, char* out, size_t size);

// Finds what `key` does on the screen: an option such as "2: CLAMP/DBAND/BOOST",
// "*=BACK" or "A:UPDATE", copied up to two spaces or the end of its line.
// Returns false if the screen shows no option for the key.
bool paneltext_option(const char* const lines[4], char key, char* out, size_t size);

#endif
