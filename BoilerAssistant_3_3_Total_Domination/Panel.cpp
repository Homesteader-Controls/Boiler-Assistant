/*
 * Boiler Assistant - front panel accessories. See Panel.h.
 */
#include "Panel.h"

#if !PANEL_ACCESSORIES
#pragma message "Boiler Assistant: built without LED matrix and Modulino support (see Panel.h)"
#else

#include "BoardMatrix.h"
#include "MatrixText.h"
#include "ModulinoLite.h"
#include "PanelLogic.h"
#include "SystemData.h"
#include "SystemState.h"
#include "UI.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

extern UIState uiState;

static const uint8_t STRIP = 24;                 // board matrix, Modulino to its right
static const uint8_t HALF = 12;
static const unsigned long STEP_MS = 150;        // scroll one pixel
static const unsigned long HOLD_MS = 1000;       // pause on the start of the text
static const uint8_t GAP = 12;                   // blank pixels before the text repeats
static const unsigned long SELECTION_MS = 3000;  // how long a turn of the knob shows its key
static const unsigned long KNOB_POLL_MS = 20;
static const unsigned long DETECT_MS = 5000;     // look for accessories plugged in
static const unsigned long FLASH_MS = 500;
static const uint32_t ALARM_HZ = 2000;
static const uint32_t ALARM_BEEP_MS = 150;
static const unsigned long ALARM_BEEP_GAP_MS = 300;
static const unsigned long ALARM_REPEAT_MS = 30000;
static const uint8_t ALARM_BEEPS = 3;
static const size_t TEXT_SIZE = 96;              // four joined LCD lines fit

// A warning triangle with "!" for the red board matrix.
static const uint8_t WARNING_ICON[HALF] = {
    0x00, 0xC0, 0xB0, 0x8C, 0x82, 0xDD, 0xDD, 0x82, 0x8C, 0xB0, 0xC0, 0x00};

static bool started;
static bool knobPresent, buzzerPresent, matrixPresent, boardStarted;
static unsigned long lastDetectMs, lastKnobPollMs;
static int16_t knobPosition;
static bool knobPositionKnown;

static KeyWheel wheel;
static bool selecting;          // the knob was turned: show the selected key
static bool selectionChanged;
static unsigned long lastTurnMs;
static bool keyHandled;

static char shown[TEXT_SIZE];   // on the matrices now
static char pending[TEXT_SIZE]; // newer text for the same screen, shown from the next pass
static char previous[4][21];    // the last screen, to see which line a key changed
static UIState lastState;
static bool lastAlert;
static uint8_t joinFirst;       // the line the joined text starts at
static uint16_t offset;
static bool holding;
static unsigned long stepMs;
static bool redraw;
static bool flashOn;
static uint8_t lastLayout;

static bool alarmWasActive;
static uint8_t beepsLeft;
static unsigned long nextBeepMs;

static void detect() {
    if (!knobPresent && modulino_knobBegin()) {
        knobPresent = true;
        knobPositionKnown = false;
        keywheel_reset(wheel);
    }
    if (!buzzerPresent) buzzerPresent = modulino_buzzerBegin();
    if (!matrixPresent && modulino_matrixBegin()) {
        matrixPresent = true;
        redraw = true;
    }
}

void panel_init() {
    modulino_beginBus();
    keywheel_reset(wheel);
    lastState = uiState;
    detect();
    lastDetectMs = millis();
    started = true;
}

void panel_keyHandled() { keyHandled = true; }

char panel_lcdMarker() { return selecting ? keywheel_selected(wheel) : 0; }

char panel_readKey() {
    unsigned long now = millis();
    if (!started || !knobPresent || now - lastKnobPollMs < KNOB_POLL_MS) return 0;
    lastKnobPollMs = now;
    int16_t position;
    bool pressed;
    if (!modulino_knobRead(position, pressed)) {
        knobPresent = false;  // looked for again by detect()
        return 0;
    }
    if (knobPositionKnown && position != knobPosition) {
        keywheel_turn(wheel, (int16_t)(position - knobPosition));
        selecting = true;
        selectionChanged = true;
        lastTurnMs = now;
        ui_wake();
    }
    knobPosition = position;
    knobPositionKnown = true;
    char key = keywheel_button(wheel, pressed, now);
    if (key && selecting) {
        selecting = false;
        selectionChanged = true;
    }
    return key;
}

static void alarmBeeps(bool alert, unsigned long now) {
    if (!alert) {
        alarmWasActive = false;
        return;
    }
    if (!alarmWasActive) {
        alarmWasActive = true;
        beepsLeft = ALARM_BEEPS;
        nextBeepMs = now;
    }
    if ((long)(now - nextBeepMs) < 0) return;
    if (buzzerPresent && !modulino_buzzerTone(ALARM_HZ, ALARM_BEEP_MS)) buzzerPresent = false;
    if (--beepsLeft) {
        nextBeepMs = now + ALARM_BEEP_GAP_MS;
    } else {
        beepsLeft = ALARM_BEEPS;
        nextBeepMs = now + ALARM_REPEAT_MS;
    }
}

// Home: the readings people look for, then the burn state from the LCD.
static void homeText(const char* const lines[4], char* out, size_t size) {
    uint8_t tank = sys.probeRoleMap[PROBE_TANK] < sys.waterProbeCount ? sys.probeRoleMap[PROBE_TANK] : 0;
    int water = (int)(sys.waterTempF[tank] + 0.5f);
    int fan = (sys.burnState == BURN_IDLE || sys.fanFinal <= 0) ? 0 : sys.fanFinal;
    char exhaust[8] = "---";
    if (!isnan(sys.exhaustSmoothF)) snprintf(exhaust, sizeof(exhaust), "%dF", (int)(sys.exhaustSmoothF + 0.5f));
    char status[24];
    paneltext_join(lines, 3, 1, status, sizeof(status));
    snprintf(out, size, "WATER %dF  EXHAUST %s  FAN %d%%  %s", water, exhaust, fan, status);
}

static void copyText(char* to, const char* from) {
    strncpy(to, from, TEXT_SIZE - 1);
    to[TEXT_SIZE - 1] = '\0';
}

// What the selected key does here. `out` holds TEXT_SIZE characters.
static void selectionText(const char* const lines[4], bool home, char* out) {
    char key = keywheel_selected(wheel);
    if (home) {
        static const char* const MENUS[] = {"A: COMBUSTION", "B: BOILER", "C: SEASONAL", "D: SENSORS/NET"};
        if (key >= 'A' && key <= 'D') {
            copyText(out, MENUS[key - 'A']);
            return;
        }
    } else if (paneltext_option(lines, key, out, TEXT_SIZE)) {
        return;
    }
    copyText(out, "KEY ?");
    out[4] = key;
}

static void restart(const char* text) {
    copyText(shown, text);
    copyText(pending, text);
    offset = 0;
    holding = true;
    stepMs = millis();
    redraw = true;
}

static void showFrames(bool alert, bool lcd) {
    uint8_t columns[STRIP];
    uint8_t board[HALF];
    bool textOnBoard = matrixPresent ? !alert : !lcd;
    uint8_t width = matrixPresent ? (alert ? HALF : STRIP) : (lcd ? 0 : HALF);
    // Text that fits stands still: a gap as wide as the matrices hides the repeat.
    if (width) matrixtext_renderLoop(shown, offset, matrixtext_width(shown) <= width ? width : GAP, columns, width);
    if (textOnBoard) memcpy(board, columns, HALF);
    else if (alert && flashOn) memcpy(board, WARNING_ICON, HALF);
    else memset(board, 0, HALF);
    bool boardNeeded = textOnBoard || alert;
    if (!boardStarted && boardNeeded) boardStarted = boardmatrix_begin();
    if (boardStarted) boardmatrix_show(board);
    if (matrixPresent && !modulino_matrixShow(alert ? columns : columns + HALF)) matrixPresent = false;
}

void panel_show(const char* l1, const char* l2, const char* l3, const char* l4) {
    if (!started) return;
    const char* const lines[4] = {l1, l2, l3, l4};
    unsigned long now = millis();
    if (now - lastDetectMs >= DETECT_MS) {
        lastDetectMs = now;
        detect();
    }
    bool alert = ui_alertActive();
    bool lcd = ui_lcdOnline();
    bool home = uiState == UI_HOME && !alert;
    alarmBeeps(alert, now);
    uint8_t layout = (matrixPresent ? 1 : 0) | (lcd ? 2 : 0) | (alert ? 4 : 0);
    if (layout != lastLayout) {
        lastLayout = layout;
        redraw = true;  // e.g. blank the board matrix when the Modulino is unplugged
    }

    bool newScreen = uiState != lastState || alert != lastAlert;
    if (uiState != lastState) keywheel_reset(wheel);
    if (newScreen) selecting = false;
    if (selecting && now - lastTurnMs >= SELECTION_MS) {
        selecting = false;
        selectionChanged = true;
    }
    uint8_t changed = 0;
    while (changed < 4 && strncmp(lines[changed], previous[changed], 20) == 0) ++changed;
    bool restartText = newScreen || selectionChanged || (keyHandled && changed < 4);
    if (restartText) joinFirst = (newScreen || selectionChanged) ? 0 : changed;

    char text[TEXT_SIZE];
    if (selecting) selectionText(lines, home, text);
    else if (home) homeText(lines, text, sizeof(text));
    else paneltext_join(lines, joinFirst, 4, text, sizeof(text));

    if (restartText) restart(text);
    else copyText(pending, text);

    lastState = uiState;
    lastAlert = alert;
    keyHandled = false;
    selectionChanged = false;
    for (uint8_t i = 0; i < 4; ++i) {
        strncpy(previous[i], lines[i], 20);
        previous[i][20] = '\0';
    }

    // Nothing to show: an LCD, no Modulino matrix, no alarm.
    if (!matrixPresent && lcd && !alert) {
        if (boardStarted && redraw) showFrames(alert, lcd);
        redraw = false;
        return;
    }

    bool flash = (now / FLASH_MS) % 2 == 0;
    if (alert && flash != flashOn) {
        flashOn = flash;
        redraw = true;
    }
    uint8_t width = matrixPresent ? (alert ? HALF : STRIP) : HALF;
    if (matrixtext_width(shown) <= width) {
        // Fits without scrolling: show changes at once.
        offset = 0;
        if (strcmp(shown, pending) != 0) {
            copyText(shown, pending);
            redraw = true;
        }
    } else if (holding) {
        if (now - stepMs >= HOLD_MS) {
            holding = false;
            stepMs = now;
        }
    } else if (now - stepMs >= STEP_MS) {
        stepMs = now;
        redraw = true;
        if (++offset >= matrixtext_width(shown) + GAP) {
            // Round to the start: pause there and take up any newer text.
            offset = 0;
            holding = true;
            copyText(shown, pending);
        }
    }
    if (redraw) showFrames(alert, lcd);
    redraw = false;
}

#endif
