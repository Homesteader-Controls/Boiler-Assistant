/*
 * Boiler Assistant - front panel logic. See PanelLogic.h.
 */
#include "PanelLogic.h"
#include <string.h>

const char PANEL_WHEEL_KEYS[] = "1234567890#*ABCD";

static const uint8_t LINE_WIDTH = 20;  // the LCD shows no more of a line

void keywheel_reset(KeyWheel& wheel) {
    wheel.index = 0;
    wheel.held = false;
    wheel.longSent = false;
    wheel.pressedMs = 0;
}

void keywheel_turn(KeyWheel& wheel, int16_t clicks) {
    int16_t index = (int16_t)((wheel.index + clicks) % PANEL_WHEEL_SIZE);
    if (index < 0) index += PANEL_WHEEL_SIZE;
    wheel.index = (uint8_t)index;
}

char keywheel_selected(const KeyWheel& wheel) {
    return PANEL_WHEEL_KEYS[wheel.index];
}

char keywheel_button(KeyWheel& wheel, bool pressed, unsigned long now) {
    if (pressed) {
        if (!wheel.held) {
            wheel.held = true;
            wheel.longSent = false;
            wheel.pressedMs = now;
        } else if (!wheel.longSent && now - wheel.pressedMs >= PANEL_LONG_PRESS_MS) {
            wheel.longSent = true;
            return '*';
        }
        return 0;
    }
    if (!wheel.held) return 0;
    wheel.held = false;
    return wheel.longSent ? 0 : keywheel_selected(wheel);
}

static size_t lineLength(const char* line) {
    size_t length = 0;
    while (length < LINE_WIDTH && line[length]) ++length;
    return length;
}

void paneltext_join(const char* const lines[4], uint8_t first, uint8_t count, char* out, size_t size) {
    size_t used = 0;
    for (uint8_t n = 0; n < count && n < 4; ++n) {
        const char* line = lines[(first + n) % 4];
        size_t start = 0, end = lineLength(line);
        while (start < end && line[start] == ' ') ++start;
        while (end > start && line[end - 1] == ' ') --end;
        if (start == end) continue;
        for (uint8_t gap = used ? 2 : 0; gap && used + 1 < size; --gap) out[used++] = ' ';
        for (size_t i = start; i < end && used + 1 < size; ++i) {
            bool thirdSpace = line[i] == ' ' && used >= 2 && out[used - 1] == ' ' && out[used - 2] == ' ';
            if (!thirdSpace) out[used++] = line[i];
        }
    }
    if (size) out[used] = '\0';
}

bool paneltext_option(const char* const lines[4], char key, char* out, size_t size) {
    for (uint8_t n = 0; n < 4; ++n) {
        const char* line = lines[n];
        size_t length = lineLength(line);
        for (size_t p = 0; p + 1 < length; ++p) {
            bool option = line[p] == key && (line[p + 1] == ':' || line[p + 1] == '=') &&
                          (p == 0 || line[p - 1] == ' ');
            if (!option) continue;
            size_t end = p;
            while (end < length && !(line[end] == ' ' && end + 1 < length && line[end + 1] == ' ')) ++end;
            while (end > p && line[end - 1] == ' ') --end;
            size_t copied = 0;
            for (size_t i = p; i < end && copied + 1 < size; ++i) out[copied++] = line[i];
            if (size) out[copied] = '\0';
            return true;
        }
    }
    return false;
}
