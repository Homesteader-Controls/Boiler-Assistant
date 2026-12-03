/*
 * Boiler Assistant - front panel accessories, found automatically:
 *
 *   - LED matrices: up to four Modulino LED Matrices (blue), in a row to the
 *     right of the UNO R4 WiFi's own (red), scroll what the LCD shows as one
 *     strip. The Modulinos go left to right by address: 0x39 (as they come),
 *     0x40, 0x41, 0x42. With an LCD, the board's matrix only flashes alarms;
 *     with none, it joins the strip. During an alarm the leftmost matrix
 *     flashes a warning (if there are two or more) and the text moves along.
 *     Key 0 on the home screen hides the board's matrix, for builds that
 *     cover it with a shield (saved).
 *   - Modulino Knob: a key wheel in place of, or as well as, the keypad
 *     (see PanelLogic.h). While turning, the matrices show what the selected
 *     key does and the LCD marks it at the end of its last line.
 *   - Modulino Buzzer: beeps while an alarm waits to be reset with '*'.
 *
 * Accessories can be plugged in or out while running. The UI sends every
 * screen through panel_show(), so the matrices follow the LCD.
 */
#ifndef PANEL_H
#define PANEL_H

#include <Arduino.h>

// The Arduino IDE builds the UNO R4 WiFi with the core's crash backtrace
// printer (BACKTRACE_SUPPORT), which leaves no flash for the accessories.
// The firmware records crashes itself (Watchdog.cpp), so release builds
// leave the printer out; see the README. IDE builds get the LCD and keypad.
#if defined(ARDUINO_UNOR4_WIFI) && defined(BACKTRACE_SUPPORT)
#define PANEL_ACCESSORIES 0
#else
#define PANEL_ACCESSORIES 1
#endif

#if PANEL_ACCESSORIES
void panel_init();
// The screen the LCD is showing; called for every screen, every loop.
void panel_show(const char* l1, const char* l2, const char* l3, const char* l4);
// A key from the knob, or 0.
char panel_readKey();
// Call after the UI handles any key, so the matrices show the result at once.
void panel_keyHandled();
// The key the knob has selected, to mark on the LCD, or 0.
char panel_lcdMarker();
// Hides or shows the board's own LED matrix (home screen, key 0), and saves it.
void panel_toggleBoardMatrix();
#else
inline void panel_init() {}
inline void panel_show(const char*, const char*, const char*, const char*) {}
inline char panel_readKey() { return 0; }
inline void panel_keyHandled() {}
inline char panel_lcdMarker() { return 0; }
inline void panel_toggleBoardMatrix() {}
#endif

#endif
