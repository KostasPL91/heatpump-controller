#pragma once
#include <cstdint>
#include <string>
#include <iostream>
#include <cmath>
#include <thread>
#include <chrono>
#include <iomanip>
#include <queue>
#include <iomanip>
#include <cstring>
#include <vector>



#ifndef F
#define F(str) str
#endif

// ---- Types ----
using uint8_t  = std::uint8_t;
using uint16_t = std::uint16_t;
using uint32_t = std::uint32_t;

// ---- Analog pin aliases (sim) ----
#define A0 0
#define A1 1
#define A2 2
#define A3 3
#define A4 4
#define A5 5

// ---- Logic levels 
#define LOW  0
#define HIGH 1

// ---- Pin modes (match Arduino) ----
#define INPUT        0x0
#define OUTPUT       0x1
#define INPUT_PULLUP 0x2

// ---------------- Serial emulation 
// Arduino-style base constants
#ifndef DEC
#define DEC 10
#endif
#ifndef HEX
#define HEX 16
#endif
#ifndef OCT
#define OCT 8
#endif
#ifndef BIN
#define BIN 2
#endif


inline int& scenarioIndex() {
    static int idx = 0;
    return idx;
}

class SerialEmu {
public:
    void begin(unsigned long) {}

    // 1-arg prints
    void print(const std::string& s){ std::cout << s; }
    void print(const char* s)       { std::cout << s; }
    void print(int v)               { std::cout << v; }
    void print(unsigned v)          { std::cout << v; }
    void print(long v)              { std::cout << v; }
    void print(unsigned long v)     { std::cout << v; }
    void print(float v)             { std::cout << v; }
    void print(double v)            { std::cout << v; }

    template<typename T>
    void println(const T& v)        { print(v); std::cout << "\n"; }
    void println()                  { std::cout << "\n"; }

    // 2-arg prints with base (Arduino-compatible)
    void print(unsigned long v, int base) { printNumber(v, base); }
    void print(long v, int base)          { 
        if (base == DEC && v < 0) { std::cout << '-'; printNumber((unsigned long)(-v), base); }
        else                       printNumber((unsigned long)v, base);
    }
    void print(unsigned int v, int base)  { printNumber((unsigned long)v, base); }
    void print(int v, int base)           { print((long)v, base); }
    void print(uint8_t v, int base)       { printNumber((unsigned long)v, base); }

    template<typename T>
    void println(const T& v, int base)    { print(v, base); std::cout << "\n"; }

private:
    void printNumber(unsigned long v, int base) {
        auto flags = std::cout.flags(); // save formatting
        if (base == DEC) {
            std::cout << v;
        } else if (base == HEX) {
            std::cout << std::uppercase << std::hex << v;
        } else if (base == OCT) {
            std::cout << std::oct << v;
        } else if (base == BIN) {
            if (v == 0) { std::cout << '0'; }
            else {
                std::string s;
                while (v) { s.insert(s.begin(), (v & 1) ? '1' : '0'); v >>= 1; }
                std::cout << s;
            }
        } else {
            std::cout << v; // default to DEC
        }
        std::cout.flags(flags); // restore formatting
    }
};

inline SerialEmu Serial;

// ---------------- SoftwareSerial stub ----------------
class SoftwareSerial {
public:
    SoftwareSerial(int Rx, int Tx) : rx_(Rx), tx_(Tx) {}

    void begin(unsigned long) {}

    // --- TX emulation ---
    size_t write(uint8_t b) {
        std::cout << "[SoftSer TX] 0x"
                  << std::hex << std::uppercase << std::setw(2) << std::setfill('0')
                  << (int)b << std::dec << " ";
        return 1;
    }
    size_t write(const uint8_t* buf, size_t n) {
        std::cout << "[SoftSer TX] ";
        for (size_t i = 0; i < n; i++) {
            std::cout << "0x"
                      << std::hex << std::uppercase << std::setw(2) << std::setfill('0')
                      << (int)buf[i] << " ";
        }
        std::cout << std::dec << "\n";
        return n;
    }

    // --- RX emulation ---
    int available() { return (int)rxBuffer.size(); }
    int read() {
        if (rxBuffer.empty()) return -1;
        int b = rxBuffer.front();
        rxBuffer.pop();
        return b;
    }

    // For testing: push fake bytes into RX buffer
    void injectRx(const uint8_t* buf, size_t n) {
        for (size_t i=0;i<n;i++) rxBuffer.push(buf[i]);
    }

private:
    int rx_, tx_;
    std::queue<uint8_t> rxBuffer;
};
// -------------- Core Arduino-style functions --------------
inline void delay(unsigned long ms){
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

inline void pinMode(uint8_t pin, uint8_t mode){
    const char* m = (mode==INPUT)?"INPUT":(mode==INPUT_PULLUP)?"INPUT_PULLUP":"OUTPUT";
    std::cout << "pinMode(" << (int)pin << ", " << m << ")\n";
}

inline void digitalWrite(uint8_t pin, uint8_t val){
    std::cout << "digitalWrite(" << (int)pin << ", " << (val==HIGH?"HIGH":"LOW") << ")\n";
}

inline int digitalRead(uint8_t pin){
    switch (pin){
        case 3:  return LOW;   // D3 = External Thermostat
        case 11: return HIGH;  // D11 = Flow Switch
        case 10: return LOW;   // D10 = External Error
        default: return LOW;
    }
}

inline void analogWrite(uint8_t pin, uint8_t value){
    std::cout << "analogWrite(" << (int)pin << ", " << (int)value << ")\n";
}

inline void analogWritePercent(uint8_t pin, float percent){
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    uint8_t v = static_cast<uint8_t>(std::lround(percent * 255.0f / 100.0f));
    analogWrite(pin, v);
}

inline int analogRead(uint8_t analogPin) {
    const float Vcc = 5.0f, R_fixed = 10000.0f, B = 1791.6f, T0 = 298.15f, R0 = 10000.0f;
    float TK   = getTemperatures().at(analogPin) + 273.15f;
    float R_ntc = R0 * std::exp(B * ((1.0f/TK) - (1.0f/T0)));
    float Vout  = (R_ntc / (R_ntc + R_fixed)) * Vcc;
    return (int)std::lround((Vout / Vcc) * 1023.0f);
}

unsigned long millis() {
    static auto start = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
}


template<typename T>
T constrain(T x, T a, T b) {
  if (x < a) return a;
  if (x > b) return b;
  return x;
}

void injectStatusFrame(bool opOn, bool err, bool def) {
    const uint8_t SOF  = 0xAA;
    const uint8_t LEN  = 0x02;   // CMD + FLAGS
    const uint8_t CMD  = 0x81;   // STATUS
    uint8_t flags = (opOn ? 1 : 0) | (err ? 2 : 0) | (def ? 4 : 0);

    // CRC = XOR of LEN ^ CMD ^ FLAGS
    uint8_t crc = LEN ^ CMD ^ flags;

    uint8_t frame[5] = {SOF, LEN, CMD, flags, crc};
    serial.injectRx(frame, sizeof(frame));
}

std::vector<float> getTemperatures() {
    static const std::vector<std::vector<float>> temperatures = {
        {25, 25, 25, 25, 20},  // case 0
        {30, 28, 26, 24, 22},  // case 1
        {35, 32, 28, 27, 24}   // case 2
    };
    return temperatures.at(scenarioIndex());
}