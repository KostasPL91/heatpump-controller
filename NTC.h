#pragma once
#include <cstdint>
#include <string>
#include <cmath>      // std::log, std::isfinite

#include "Arduino.h" 

class NTC {
public:
    // Simple logger type: any callable taking a std::string
    using Logger = void(*)(const std::string&);

    // Construct with a logger callback (can be nullptr = no logs)
    explicit NTC(Logger log = nullptr) : log_(log) {
        sample_all();
    }

    // Grab all five sensors at once
    void sample_all() {
        twout = readTemperature(analogRead(0), "Outlet Water Temperature");
        twin  = readTemperature(analogRead(1), "Inlet Water Temperature");
        tout  = readTemperature(analogRead(2), "Outdoor Temperature");
        tdhw  = readTemperature(analogRead(3), "DHW Water Temperature");
        tamb  = readTemperature(analogRead(4), "Indoor Ambient Temperature");
    }

    // Last sampled values (NaN on error)
    float twout = NAN;
    float twin  = NAN;
    float tout  = NAN;
    float tdhw  = NAN;
    float tamb  = NAN;

    // Detailed, non-throwing read if you want status info inline
    struct TempReading {
        float celsius = NAN;     // valid only if status == OK
        float r_ntc_ohm = NAN;   // for telemetry
        int   adc = 0;           // 0..1023
        enum Status : uint8_t { OK=0, SHORT_TO_GND, OPEN_CIRCUIT, OUT_OF_RANGE, MATH_ERROR } status = MATH_ERROR;
    };

    TempReading readNTC(int analogValue) const {
        TempReading out{};
        out.adc = analogValue;

        if (analogValue <= ADC_MIN_OK) { out.status = TempReading::SHORT_TO_GND; return out; }
        if (analogValue >= ADC_MAX_OK) { out.status = TempReading::OPEN_CIRCUIT; return out; }

        const float Vout  = (analogValue * Vcc) / 1023.0f;
        const float denom = (Vcc - Vout);
        if (denom <= 0.0f || Vout <= 0.0f) { out.status = TempReading::MATH_ERROR; return out; }

        const float Rntc = R_fixed * (Vout / denom);
        out.r_ntc_ohm = Rntc;

        if (Rntc < R_MIN_OHM)  { out.status = TempReading::SHORT_TO_GND; return out; }
        if (Rntc > R_MAX_OHM)  { out.status = TempReading::OPEN_CIRCUIT;  return out; }

        const float invT = (1.0f / T0) + (1.0f / B) * std::log(Rntc / R0);
        if (!std::isfinite(invT) || invT <= 0.0f) { out.status = TempReading::MATH_ERROR; return out; }

        const float TK = 1.0f / invT;
        const float TC = TK - 273.15f;

        if (TC < T_MIN_C || TC > T_MAX_C) {
            out.celsius = TC;
            out.status = TempReading::OUT_OF_RANGE;
            return out;
        }
        out.celsius = TC;
        out.status  = TempReading::OK;
        return out;
    }

private:
    // Logger callback
    Logger log_ = nullptr;

    // Tunables for your divider: Vcc -> R_fixed -> node -> NTC -> GND
    static constexpr float Vcc     = 5.0f;
    static constexpr float R_fixed = 10000.0f;
    static constexpr float B       = 1791.6f;
    static constexpr float T0      = 298.15f;       // 25°C
    static constexpr float R0      = 10000.0f;      // 10k@25°C

    static constexpr int   ADC_MIN_OK = 5;
    static constexpr int   ADC_MAX_OK = 1018;
    static constexpr float R_MIN_OHM  = 200.0f;
    static constexpr float R_MAX_OHM  = 1'000'000.0f;
    static constexpr float T_MIN_C    = -40.0f;
    static constexpr float T_MAX_C    = 130.0f;

    // Helper that reads + logs (no exceptions)
    float readTemperature(int analogValue, const std::string& name) {
        TempReading r = readNTC(analogValue);
        if (r.status == TempReading::OK) return r.celsius;

        if (log_) {
            std::string msg = "ERR " + name + " ";
            switch (r.status) {
                case TempReading::SHORT_TO_GND:  msg += "short to GND"; break;
                case TempReading::OPEN_CIRCUIT:  msg += "open circuit"; break;
                case TempReading::OUT_OF_RANGE:  msg += "temp out of range"; break;
                case TempReading::MATH_ERROR:    msg += "math error"; break;
                default:                         msg += "unknown";
            }
            msg += " (adc=" + std::to_string(r.adc) + ")";
            if (std::isfinite(r.r_ntc_ohm)) msg += " Rntc=" + std::to_string((int)r.r_ntc_ohm) + "Ω";
            log_(msg);
        }
        return NAN;
    }
};

