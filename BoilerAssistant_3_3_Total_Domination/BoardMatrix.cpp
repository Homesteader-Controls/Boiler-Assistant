/*
 * Boiler Assistant - the LED matrix built into the UNO R4 WiFi. See BoardMatrix.h.
 */
#include "BoardMatrix.h"

#ifdef ARDUINO_UNOR4_WIFI
#include <Arduino_LED_Matrix.h>

static ArduinoLEDMatrix* boardMatrix = nullptr;

bool boardmatrix_begin() {
    // Constructed here, not at file scope, so builds that never show
    // anything on the matrix do not carry it.
    static ArduinoLEDMatrix matrix;
    if (!boardMatrix && matrix.begin()) boardMatrix = &matrix;
    return boardMatrix != nullptr;
}

void boardmatrix_show(const uint8_t columns[12]) {
    if (!boardMatrix) return;
    // ArduinoLEDMatrix frames run row by row from the top left, most
    // significant bit first.
    uint32_t frame[3] = {0, 0, 0};
    for (uint8_t y = 0; y < 8; ++y) {
        for (uint8_t x = 0; x < 12; ++x) {
            if (columns[x] & (1 << y)) {
                uint8_t pixel = y * 12 + x;
                frame[pixel / 32] |= 0x80000000UL >> (pixel % 32);
            }
        }
    }
    boardMatrix->loadFrame(frame);
}

#else

bool boardmatrix_begin() { return false; }
void boardmatrix_show(const uint8_t[12]) {}

#endif
