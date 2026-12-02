/*
 * Boiler Assistant - the LED matrix built into the UNO R4 WiFi. See BoardMatrix.h.
 *
 * The same scheme as the core's Arduino_LED_Matrix library, in less flash:
 * the 96 LEDs are charlieplexed on pins D28-D38, and a 10 kHz timer lights
 * one LED per tick, so each is refreshed about 104 times a second.
 */
#include "BoardMatrix.h"

#ifdef ARDUINO_UNOR4_WIFI
#include "FspTimer.h"

// For each LED, from the top left along each row: the pin driven high in the
// top four bits and the pin driven low in the bottom four, counted from D28.
// From Arduino_LED_Matrix.h (renesas_uno 1.6.0).
static const uint8_t LED_PINS[96] = {
    0x73, 0x37, 0x74, 0x47, 0x34, 0x43, 0x78, 0x87, 0x38, 0x83, 0x48, 0x84,
    0x70, 0x07, 0x30, 0x03, 0x40, 0x04, 0x80, 0x08, 0x76, 0x67, 0x36, 0x63,
    0x46, 0x64, 0x86, 0x68, 0x06, 0x60, 0x75, 0x57, 0x35, 0x53, 0x45, 0x54,
    0x85, 0x58, 0x05, 0x50, 0x65, 0x56, 0x71, 0x17, 0x31, 0x13, 0x41, 0x14,
    0x81, 0x18, 0x01, 0x10, 0x61, 0x16, 0x51, 0x15, 0x72, 0x27, 0x32, 0x23,
    0x42, 0x24, 0x82, 0x28, 0x02, 0x20, 0x62, 0x26, 0x52, 0x25, 0x12, 0x21,
    0x7A, 0xA7, 0x3A, 0xA3, 0x4A, 0xA4, 0x8A, 0xA8, 0x0A, 0xA0, 0x6A, 0xA6,
    0x5A, 0xA5, 0x1A, 0xA1, 0x2A, 0xA2, 0x79, 0x97, 0x39, 0x93, 0x49, 0x94,
};
static const uint8_t FIRST_PIN = 28;
// The matrix pins' direction bits in their ports.
static const uint32_t PORT0_MASK = (1 << 3) | (1 << 4) | (1 << 11) | (1 << 12) | (1 << 13) | (1 << 15);
static const uint32_t PORT2_MASK = (1 << 4) | (1 << 5) | (1 << 6) | (1 << 12) | (1 << 13);

static bool running = false;
static volatile uint8_t shown[12];  // the frame on show, in columns
static uint8_t ledIndex = 0;

static void drivePin(uint8_t pin, uint32_t level) {
    bsp_io_port_pin_t port = g_pin_cfg[FIRST_PIN + pin].pin;
    R_PFS->PORT[port >> 8].PIN[port & 0xFF].PmnPFS = IOPORT_CFG_PORT_DIRECTION_OUTPUT | level;
}

static void ledTick(timer_callback_args_t*) {
    R_PORT0->PCNTR1 &= ~PORT0_MASK;  // every matrix pin to input: all LEDs off
    R_PORT2->PCNTR1 &= ~PORT2_MASK;
    uint8_t led = ledIndex;
    ledIndex = led + 1 < 96 ? led + 1 : 0;
    if (shown[led % 12] & (1 << (led / 12))) {
        drivePin(LED_PINS[led] >> 4, IOPORT_CFG_PORT_OUTPUT_HIGH);
        drivePin(LED_PINS[led] & 0x0F, IOPORT_CFG_PORT_OUTPUT_LOW);
    }
}

bool boardmatrix_begin() {
    if (running) return true;
    // Constructed here, not at file scope, so builds that never use the
    // matrix do not carry it.
    static FspTimer ledTimer;
    uint8_t type;
    int8_t channel = FspTimer::get_available_timer(type);
    if (channel < 0) return false;
    running = ledTimer.begin(TIMER_MODE_PERIODIC, type, channel, 10000.0f, 50.0f, ledTick, nullptr) &&
              ledTimer.setup_overflow_irq() && ledTimer.open() && ledTimer.start();
    return running;
}

void boardmatrix_show(const uint8_t columns[12]) {
    for (uint8_t x = 0; x < 12; ++x) shown[x] = columns[x];
}

#else

bool boardmatrix_begin() { return false; }
void boardmatrix_show(const uint8_t[12]) {}

#endif
