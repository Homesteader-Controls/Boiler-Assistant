// Minimal Arduino API so firmware control logic compiles and runs on a PC.
// Test builds only. Helpers copy the UNO R4 core (ArduinoCore-API Common.h)
// exactly, because burn math depends on their integer/float behaviour.
#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HIGH 1
#define LOW 0
#define INPUT 0x0
#define OUTPUT 0x1
#define INPUT_PULLUP 0x2
#define PROGMEM

enum : uint8_t { D0, D1, D2, D3, D4, D5, D6, D7, D8, D9, D10, D11, D12, D13,
                 A0, A1, A2, A3, A4, A5, HOST_PIN_COUNT };

unsigned long millis();
unsigned long micros();
void delay(unsigned long ms);
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);

#define constrain(amt,low,high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))

template<class T, class L>
auto min(const T& a, const L& b) -> decltype((b < a) ? b : a) { return (b < a) ? b : a; }

template<class T, class L>
auto max(const T& a, const L& b) -> decltype((b < a) ? b : a) { return (a < b) ? b : a; }

long map(long x, long in_min, long in_max, long out_min, long out_max);

// Declarations in firmware headers mention String; tests never build one.
class String {
public:
    String() {}
    String(const char*) {}
    const char* c_str() const { return ""; }
};

// Serial output is discarded.
struct HostSerial {
    template <typename... T> void print(T...) {}
    template <typename... T> void println(T...) {}
};
extern HostSerial Serial;
