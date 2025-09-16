#include <iostream>
#include <string>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <math.h>
#include <cstring>
#include <cstdint>

//For Heat Pump control
#include "Configuration.h"
#include "OperationParameters.h"

//For Thermistor Readings
#include "NTC.h"

//For PC Simulation
#include "Arduino.h"

using namespace std;

//Define for Easy Usage
#define IDLE 0
#define HEATING 1
#define COOLING 2
#define DHW 3

//Arduino Pins
// 
// Analog Inputs
// A0 = Temperature Inlet
// A1 = Temperature Outlet
// A2 = Outdoor Temperature
// A3 = DHW Temperature
// A4 = Ambient Temperature
const int analogPins[] = { A0, A1, A2, A3, A4 };
//
// Digital Outputs
// D2 = IO DHW 3-Way Valve
// D4 = IO Circulator
// D5 = PWM Circulator Output
// D6 = IO Electric Back Up
// D9 = IO Cooling Indicator
// D12 = IO DHW Electric Back Up 
// D13 = IO Operation LED
// 
// Digital Inputs
// D3 = External Thermostat
// D10 = External Error;
// D11 = Flow Switch
// 
// Software Serial
// D7 = Rx
// D8 = Tx
//

//////////////////////
// Basic Parameters //
//////////////////////

Operation* o;
OperationParams* op;
SoftwareSerial serial(7,8);
NTC* ntc;
static unsigned long step = 0;
static unsigned long commStep = 0;

//////////////////////
//      Errors      //
//////////////////////

void checkTemperatureSensors(NTC* ntc){
    if(!ACTIVATE_DHW) ntc->tdhw = 127.00;//If the dhw is deactivate and the sensor is not connected we should hide the error
    if(isnan(ntc->tamb)) {
        o->error = true;
        o->errorNumber = 01;
        o->errorDescription = "Ambient Temperature Error";
        o->errorWeight = WARNING;
    } 
    else if(isnan(ntc->tdhw)) {
        o->error = true;
        o->errorNumber = 02;
        o->errorDescription = "Domestic Hot Water Temperature Error";
        o->errorWeight = CRITICAL;
    }
    else if(isnan(ntc->twout)){
        o->error = true;
        o->errorNumber = 03;
        o->errorDescription = "Water out Temperature Error";
        o->errorWeight = CRITICAL;
    } 
    else if(isnan(ntc->twin)){
        o->error = true;
        o->errorNumber = 04;
        o->errorDescription = "Water in Temperature Error";
        o->errorWeight = CRITICAL;
    }
    else if(isnan(ntc->tout)){
        o->error = true;
        o->errorNumber = 05;
        o->errorDescription = "Outdoor Temperature Error";
        o->errorWeight = WARNING;
    }
}

void checkFlowSwitch(){
    if (o->circulator == 1 && !o->flowSwitch || o->circulator == 0 && o->flowSwitch) {
        o->error = true;
        o->errorNumber = 06;
        o->errorDescription = "Water Flow Error";
        o->errorWeight = CRITICAL;
    }
}

void checkExternalError(){
    if(o->externalError){
        o->error = true;
        o->errorNumber = 9;
        o->errorDescription = "External Error";
        o->errorWeight = CRITICAL;
    }
}

void errorCheck(){

    checkTemperatureSensors(ntc);
    checkFlowSwitch();
    checkExternalError();

}

//////////////////////
//Adjust Components///
//////////////////////

//Check if the values is within the acceptable Limits
void changeCompressorsHZ(int offset){
    int temp = o->pwmCompressor;
    temp += offset;
    if(temp > HIGHEST_COMPRESSOR_FREQUENCY) o->pwmCompressor = HIGHEST_COMPRESSOR_FREQUENCY;
    else if(temp < LOWEST_COMPRESSOR_FREQUENCY) o->pwmCompressor = LOWEST_COMPRESSOR_FREQUENCY;
    else o->pwmCompressor = temp;
}

void changeCirculatorsPWM(int offset) {
    int temp = o->pwmCirculator;
    temp += offset;
    if(temp > HIGHEST_COMPRESSOR_FREQUENCY) o->pwmCirculator = HIGHEST_COMPRESSOR_FREQUENCY;
    else if(temp < LOWEST_COMPRESSOR_FREQUENCY) o->pwmCirculator = LOWEST_COMPRESSOR_FREQUENCY;
    else o->pwmCirculator = temp;
}

//////////////////////
//   Climate Curve  //
//////////////////////

//Siemens Curve
float getWaterSetPoint(float slope, float outdoorTemperature, int offset, int operatingMode) {
    if(o->error) return op->waterSetPoint;
    if(operatingMode == 0) return 20 + slope * (20 - outdoorTemperature) + offset;
    else return 20 - (outdoorTemperature - 20 + offset)/slope;
}


//////////////////////
//   Cooldown Mode  //
//////////////////////

void cooldown(){
    if(o->cooldown){
        if(o->cooldown_cyrcle >= 2){
            o->pwmCirculator = 0;
            o->pwmCompressor = 0;
            o->circulator = false;
            o->electicBackUP = false;
            o->dhw_degreeMinutes = 0;
            o->dhw_kick_active = false;
            o->dhw_kick_cycles = 0;
            o->cooldown_cyrcle = 0;
            o->cooldown = false;
        }
        else{
            o->cooldown_cyrcle++;
            o->threeWayValve = false;
        }
    }
    else{
        o->pwmCirculator = 100;
        o->pwmCompressor = 0;
        o->circulator = true;
        o->electicBackUP = false;
        o->dhw_degreeMinutes = 0;
        o->dhw_kick_active = false;
        o->dhw_kick_cycles = 0;
        o->cooldown_cyrcle = 0;
        o->cooldown = true;
        
    }

    
}

//////////////////////
//Heat Pump Control///
//////////////////////

//Check if there is need for heating or cooling
bool heatingOrCoolingRequirements( int operatingMode , OperationParams* op){
  if(o->errorNumber == 01) THERMOSTAT_MODE = 0;
  
  if(operatingMode == HEATING){
    if( (THERMOSTAT_MODE == 0 && ntc->twout < op->waterSetPoint - WATER_TEMPERATURE_RESTART_DT_HEATING) ||
    (THERMOSTAT_MODE == 1 && ntc->tamb < op->ambientSetPoint - AMBIENT_TEMPERATURE_RESTART_DT_HEATING) ||
    (THERMOSTAT_MODE == 2 && o->thermostat) )
    {
        return true;
    }

    return false;
  }
  else if(operatingMode == COOLING){
    if((THERMOSTAT_MODE == 0 && ntc->twout < op->waterSetPoint + WATER_TEMPERATURE_RESTART_DT_COOLING) ||
     (THERMOSTAT_MODE == 1 && ntc->tamb < op->ambientSetPoint + AMBIENT_TEMPERATURE_RESTART_DT_COOLING) ||
      (THERMOSTAT_MODE == 2  && o->thermostat)){
      return true;
    }
    return false;

  }

  
}

//Stop Thermodynamics Operation except DHW backup
void stopOperation(){
    o->pwmCirculator = 0;
    o->pwmCompressor = 0;
    o->circulator = false;
    o->electicBackUP = false;
    o->workingMode = IDLE;
}
//Modulation of the Circulator
void adjustCirculator(NTC* ntc) {
    if (ntc->twout - ntc->twin > 12) changeCirculatorsPWM(-6);
    else if (ntc->twout - ntc->twin > 7) changeCirculatorsPWM(-3);
    else if (ntc->twout - ntc->twin < 1) changeCirculatorsPWM(6);
    else if (ntc->twout - ntc->twin < 3) changeCirculatorsPWM(3);

}

void logger(std::string& msg) {
    Serial.println(msg);
}

void startDHW(){
  if(o->workingMode == IDLE && !o->cooldown){
    if (ntc->tout >= LOWEST_OUTDOOR_TEMPERATURE_DHW &&
        ntc->tout <= HIGHEST_OUTDOOR_TEMPERATURE_DHW) {

        // Enter DHW mode and reset state
        o->workingMode = 3;
        o->cooldown = false;
        o->cooldown_cyrcle = -1;
        o->pc_cyrcle_dhw = 0;
        o->dhw_degreeMinutes = 0;
        o->dhw_complete_working_cyrcles = 0;
        o->reach_ok = 0;
        o->cap_minutes = 0;
        o->dm_step_hold = 0;
        o->dhw_kick_active = false;
        o->dhw_kick_cycles = 0;
        o->threeWayValve = true;

        // Pre-pump to stabilize flow / condenser ΔT
        o->circulator = true;
        o->pwmCirculator = 100;

        // Compressor starts at 0 — kick/DM will set it on first minute
        o->pwmCompressor = 0;

        o->dhwElectricBackUp = false; // explicitly prefer heat pump now

        // Reset DHW-specific states
      o->dhw_degreeMinutes = 0;
      o->dhw_complete_working_cyrcles = 0;
      o->reach_ok = 0;
      o->cap_minutes = 0;
      o->dm_step_hold = 0;
      o->dhw_kick_active = false;
      o->dhw_kick_cycles = 0;
    }
    else {
        // Outdoor out of allowed range → electric backup
        o->dhwElectricBackUp = true;
    }
  }
  else{
    o->workingMode = DHW;
    o->cooldown = true;
  }

}

void controlDHW(OperationParams* op){
  if (o->pwmCompressor == 0) {
    o->pc_cyrcle_dhw = millis();
    // Compute setpoint first to judge deficit
    o->waterSetPoint = min(DHW_SUPPLY_MAX, ntc->tdhw + DHW_WATER_INCREASE);
    int d0 = (int)std::lround(ntc->twout - o->waterSetPoint);

    // Need a kick when HX/tank are cold or deficit is large
    bool needKick = (ntc->twout <= 40) || (ntc->tdhw <= 40) || (d0 <= -5) || (o->dhw_degreeMinutes <= -18);

    // Stabilize condenser flow
    o->pwmCirculator = 60; // (use 100 if you prefer stronger pre-pump)

    if (needKick) {
        o->pwmCompressor = 50;    // kick-start power
        o->dhw_kick_cycles = 1;   // ~1 minute kick (tune 1–2)
        o->dhw_kick_active = true;
    }
    else {
        o->pwmCompressor = 35;    // soft start; DM will ramp it if needed
        o->dhw_kick_cycles = 0;
        o->dhw_kick_active = false;
    }
  }else{
    if (ntc->tdhw >= op->dhwTemperature) { o->reach_ok++; }
    else { o->reach_ok = 0; }

    if (o->reach_ok >= 2 && o->dhw_degreeMinutes >= 0) {
      // Reached target stably → cooldown with post-pump
      cooldown();
    }
    else {
      // 3) DHW setpoint each minute: min(DHW cap, tank + increase)
      o->waterSetPoint = std::min(DHW_SUPPLY_MAX, ntc->tdhw + DHW_WATER_INCREASE);

      // --- Kick early-exit & countdown (evaluate with current setpoint) ---
      if (o->dhw_kick_active) {
        bool nearTarget = ((int)std::lround(ntc->twout)) >= (o->waterSetPoint - 2);
        bool atCapSoon = ((int)std::lround(ntc->twout)) >= (DHW_SUPPLY_MAX - 1);
        // If you have return sensor, you can guard condenser ΔT too:
        // bool condTooHot = (ntc->twout - ntc->tret) > 8;

        if (nearTarget || atCapSoon /* || condTooHot */) {
            o->dhw_kick_cycles = 0;   // end kick early
        }
        else if (o->dhw_kick_cycles > 0) {
            o->dhw_kick_cycles--;     // count down minute(s)
        }
        if (o->dhw_kick_cycles == 0) {
            o->dhw_kick_active = false; // hand over fully to DM control
        }
      }

      // 4) Degree-minutes sample (int): d = Tw_out − T_set with deadband & clamp
      int d = (int)std::lround(ntc->twout - o->waterSetPoint);
      if (std::abs(d) <= 2) d = 0;                 // deadband ±2 K
      d = std::max(-6, std::min(6, d));            // clamp to ±6 K

      // 5) Accumulate DM with saturation to keep bounded
      o->dhw_degreeMinutes += d;
      const int I_MIN = -6 * o->N_DM;              // e.g., -72 for N_DM=12
      const int I_MAX = 6 * o->N_DM;              // e.g., +72
      if (o->dhw_degreeMinutes < I_MIN) o->dhw_degreeMinutes = I_MIN;
      if (o->dhw_degreeMinutes > I_MAX) o->dhw_degreeMinutes = I_MAX;

      // 6) Map DM → compressor steps (gate while kick is active)
      if (o->dm_step_hold) o->dm_step_hold--;
      int I = o->dhw_degreeMinutes;
      if (!o->dhw_kick_active && !o->dm_step_hold) {  // gate DM while kick active
          if (I <= -36) { changeCompressorsHZ(+9); o->dm_step_hold = 1; } // big deficit
          else if (I <= -24) { changeCompressorsHZ(+6); o->dm_step_hold = 1; }
          else if (I <= -12) { changeCompressorsHZ(+3); o->dm_step_hold = 1; }
          else if (I >= +24) { changeCompressorsHZ(-6); o->dm_step_hold = 1; } // surplus (solar, etc.)
          else if (I >= +12) { changeCompressorsHZ(-3); o->dm_step_hold = 1; }
      }
      // While kick is active, we hold ~50% and rely on early-exit.

      // 7) Detect "stuck at cap": supply near cap for consecutive minutes AND still deficit
      if ((int)std::lround(ntc->twout) >= (DHW_SUPPLY_MAX - 1)) o->cap_minutes++;
      else o->cap_minutes = 0;

      if (o->cap_minutes >= 5 && I <= -30) {
        // 5 minutes pegged at cap and still a big negative DM → electric backup
        o->workingMode = 0;
        o->cooldown = true;
        DHW_ELECTIC_BACKUP? o->dhwElectricBackUp = true : o->dhwElectricBackUp = false;
        o->threeWayValve = false;
      }

      // 8) Time-based safety: bail out if DHW took too long
      if (o->pc_cyrcle_dhw - millis() > DHW_MAX_CYRCLES) {
        o->workingMode = 0;
        o->cooldown = true;
        DHW_ELECTIC_BACKUP? o->dhwElectricBackUp = true : o->dhwElectricBackUp = false;
        o->threeWayValve = false;
      }
    }  
        
  }

  // 9) Pump control: keep condenser ΔT ~5–7 K (implemented inside adjustCirculator)
  adjustCirculator(ntc);

}

void startHeating(){
  
  o->workingMode = HEATING;
  o->circulator = true;
  o->pwmCirculator = 60;
  o->pwmCompressor = 50;
  o->degreeMinutes = 0;

}

void startCooling(){
  o->workingMode = COOLING;
  o->circulator = true;
  o->pwmCirculator = 60;
  o->pwmCompressor = 50;
  o->degreeMinutes = 0;
}

void controlHeating(OperationParams* op){
  if (o->pwmCompressor == 0) o->pwmCompressor = 20;
  if ((THERMOSTAT_MODE == 0 && ntc->twout < op->waterSetPoint )|| (THERMOSTAT_MODE == 1 && ntc->tamb < op->ambientSetPoint )|| (THERMOSTAT_MODE == 2 && o->thermostat)) {
  float waterSetPoint;
  if (op->activateCurve) {
      waterSetPoint = getWaterSetPoint(op->slope_Heating, ntc->tout, op->offset_Heating, 0);
  }
  else waterSetPoint = op->waterSetPoint;
  int d = ntc->twout - waterSetPoint;

  if (d <= 2 && d >= -2) d = 0;
  if (d > 6) d = 6;
  if (d < -6) d = -6;

  o->degreeMinutes += d;

  if (o->degreeMinutes > 12) {
      changeCompressorsHZ(-6);
      if (o->electicBackUP) {
          o->electicBackUP = false;
      }
  }
  else if (o->degreeMinutes <= 12 && o->degreeMinutes > 6) changeCompressorsHZ(-3);
  else if (o->degreeMinutes <= 6 && o->degreeMinutes > -6) changeCompressorsHZ(0);
  else if (o->degreeMinutes <= -6 && o->degreeMinutes > -12) changeCompressorsHZ(3);
  else if (o->degreeMinutes <= -12 && o->degreeMinutes > -24) changeCompressorsHZ(6);
  else if (o->degreeMinutes <= -24 && o->degreeMinutes > -36) changeCompressorsHZ(9);
  else if (o->degreeMinutes <= 36) {
      if (ELECTRIC_BACKUP_OUTDOOR_TEMPERATURE_UPPER_LIMIT < ntc->tout && ELECTIC_BACKUP) {
          o->electicBackUP = true;
      }
  }
  }
  else {
    o->cooldown = true;
  } 

}

void controlCooling(OperationParams* op){

  if (o->pwmCompressor == 0) o->pwmCompressor = 20;
  if ((THERMOSTAT_MODE == 0 && ntc->twout > op->waterSetPoint) || (THERMOSTAT_MODE == 1 && ntc->tamb > op->ambientSetPoint) || (THERMOSTAT_MODE == 2 && o->thermostat)) {
      float waterSetPoint;
      if (op->activateCurve) {
          waterSetPoint = getWaterSetPoint(op->slope_Cooling, ntc->tout, op->offset_Cooling, 1);
      }
      else waterSetPoint = op->waterSetPoint;
      int d =  waterSetPoint - ntc->twout;

      if (d <= 2 && d >= -2) d = 0;
      if (d > 6) d = 6;
      if (d < -6) d = -6;

      o->degreeMinutes += d;

      if (o->degreeMinutes > 12) changeCompressorsHZ(-6);
      else if (o->degreeMinutes <= 12 && o->degreeMinutes > 6) changeCompressorsHZ(-3);
      else if (o->degreeMinutes <= 6 && o->degreeMinutes > -6) changeCompressorsHZ(0);
      else if (o->degreeMinutes <= -6 && o->degreeMinutes > -12) changeCompressorsHZ(3);
      else if (o->degreeMinutes <= -12 && o->degreeMinutes > -24) changeCompressorsHZ(6);
      else if (o->degreeMinutes <= -24 && o->degreeMinutes > -36) changeCompressorsHZ(9);
  }
  else {
      o->cooldown = true;
  } 

}

void deactivateEverything(OperationParams* op){

  o->circulator = false;
  o->pwmCirculator = 0;
  o->pwmCompressor = 0;
  o->electicBackUP = false;
  op->operation = false;
  o->workingMode = IDLE;
  o->dhwElectricBackUp = false;

}

bool needHeatingBackup(const OperationParams* op){
  if (!ELECTIC_BACKUP) return false;
  if (ntc->tout > ELECTRIC_BACKUP_OUTDOOR_TEMPERATURE_UPPER_LIMIT) return false;

  bool need =
    (THERMOSTAT_MODE == 0 && ntc->twout <  op->waterSetPoint - 1) ||
    (THERMOSTAT_MODE == 1 && ntc->tamb  <  op->ambientSetPoint - 0.5) ||
    (THERMOSTAT_MODE == 2 && o->thermostat);

  return need;
}

void activateHeatingBackup(OperationParams* op){
  if (needHeatingBackup(op)) {
    o->circulator    = true;
    o->pwmCirculator = 100;
    o->electicBackUP = true;
  } else {
    o->electicBackUP = false;
  }
}

//////////////////////
// Arduino Controls //
//////////////////////

inline uint8_t percentToPwm(float percent) {
  if (percent < 0)   percent = 0;
  if (percent > 100) percent = 100;
  return (uint8_t)roundf(percent * 255.0f / 100.0f);
}
//Handle Arduino Pins
void readAndWritePins() {

    digitalWrite(2, o->threeWayValve ? HIGH : LOW);
    digitalWrite(4, o->circulator ? HIGH : LOW);
    digitalWrite(6, o->electicBackUP ? HIGH : LOW);
    digitalWrite(9, o->coolingIndicator ? HIGH : LOW);
    digitalWrite(12, o->dhwElectricBackUp ? HIGH : LOW);
    digitalWrite(13, o->activateCompressor ? HIGH : LOW);
    if(o->circulator) analogWrite(5,percentToPwm(o->pwmCirculator));
    else analogWrite(5,percentToPwm(0.0f));
    digitalRead(3) == LOW ? o->thermostat = true : o->thermostat = false;
    digitalRead(10) == LOW ? o->externalError = true : o->externalError = false;
    digitalRead(11) == LOW ? o->flowSwitch = true : o->flowSwitch = false;
}

//////////////////////
//  Communication   //
//////////////////////

// CMD values
enum : uint8_t { CMD_SET_OP = 0x01, CMD_STATUS = 0x81 };
// Map working mode to byte
uint8_t modeByte() {
  switch (o->workingMode) {
    case HEATING: return 0x01;
    case COOLING: return 0x02;
    case DHW:     return 0x03;
    default:      return 0x00; // IDLE / OFF
  }
}
// --- simple XOR checksum over LEN..last payload ---
static inline uint8_t checksumXOR(const uint8_t* p, uint8_t n) {
  uint8_t c = 0; for (uint8_t i=0;i<n;i++) c ^= p[i]; return c;
}
// --- try to read ONE frame from 'outdoor'; non-blocking with small timeout ---
bool readFrameOutdoor(uint8_t& cmd, uint8_t* payload, uint8_t& plen, uint16_t timeoutMs = 50) {
  const uint8_t SOF = 0xAA;
  uint32_t t0 = millis();

  // 1) find SOF
  while (millis() - t0 < timeoutMs) {
    if (serial.available()) {
      if ((uint8_t)serial.read() == SOF) break;
    }
  }
  if (millis() - t0 >= timeoutMs) return false;

  // 2) read LEN
  while (!serial.available()) { if (millis() - t0 >= timeoutMs) return false; }
  uint8_t len = (uint8_t)serial.read();      // bytes: CMD + payload

  // 3) read CMD+payload+CRC
  const uint8_t need = len + 1;               // (CMD+payload) + CRC
  uint8_t buf[1 + 255];                       // enough for small frames
  uint8_t got = 0;
  while (got < need) {
    if (serial.available()) {
      buf[got++] = (uint8_t)serial.read();
    } else if (millis() - t0 >= timeoutMs) {
      return false;
    }
  }

  // 4) verify checksum
  uint8_t crcCalc = checksumXOR(&len, 1) ^ checksumXOR(buf, need - 1);
  uint8_t crcRx   = buf[need - 1];
  if (crcCalc != crcRx) {
    // optional: debug
    Serial.println(F("RX CRC error"));
    return false;
  }

  cmd  = buf[0];
  plen = len - 1;
  if (plen && payload) memcpy(payload, &buf[1], plen);
  return true;
}

void handleCommunication(OperationParams* op){
  // bytes: [SOF=0xAA][LEN][CMD=0x01][MODE][FREQ][CRC]
  uint8_t sof = 0xAA;
  uint8_t len = 3;          // CMD + MODE + FREQ
  uint8_t cmd = 0x01;       // SET_OP

  uint8_t mode = modeByte();
  uint8_t freq = (uint8_t)constrain(o->pwmCompressor, 0, 100); // or map Hz→byte

  uint8_t body[3] = { cmd, mode, freq };
  uint8_t crc     = checksumXOR(&len, 1) ^ checksumXOR(body, sizeof(body));

  uint8_t frame[1 + 1 + 3 + 1];
  frame[0] = sof;
  frame[1] = len;
  frame[2] = cmd;
  frame[3] = mode;
  frame[4] = freq;
  frame[5] = crc;

  // Send to "outdoor" UART (SoftwareSerial or HardwareSerial as you named it)
  serial.write(frame, sizeof(frame));

  // Optional: human-readable log on USB
  Serial.print(F("TX: AA "));
  auto hx2=[&](uint8_t b){ if(b<16) Serial.print('0'); Serial.print(b, HEX); Serial.print(' '); };
  hx2(len); hx2(cmd); hx2(mode); hx2(freq); hx2(crc); Serial.println();
  pollOutdoorOnce();
  
}

void applyOutdoorStatusFlags(uint8_t flags) {
  bool operationOn = flags & 0x01;
  bool error       = flags & 0x02;
  bool defrost     = flags & 0x04;

  // map to your variables
  o->operationSignal = operationOn;
  o->error           = error;
  o->defrost         = defrost;
}

void pollOutdoorOnce() {
  uint8_t cmd=0, pl[8], plen=0;
  if (!readFrameOutdoor(cmd, pl, plen, 50)) return;

  if (cmd == CMD_STATUS && plen >= 1) {
    applyOutdoorStatusFlags(pl[0]);

    // optional: debug print in hex
    Serial.print(F("RX: AA "));
    Serial.print((uint8_t)(1/*CMD*/+1/*FLAGS*/), HEX); Serial.print(' ');
    Serial.print(CMD_STATUS, HEX); Serial.print(' ');
    Serial.print(pl[0], HEX); Serial.println();
  }
  // else: ignore unknown frames for now
}


//////////////////////
// Arduino Functions//
//////////////////////

void setup() {

    //INITIALIZE OUTPUT PINS
    pinMode(2, OUTPUT);
    pinMode(4, OUTPUT);
    pinMode(5, OUTPUT);
    pinMode(6, OUTPUT);
    pinMode(9, OUTPUT);
    pinMode(12, OUTPUT);
    pinMode(13, OUTPUT);

    pinMode(3, INPUT_PULLUP);
    pinMode(11, INPUT_PULLUP);
    pinMode(10, INPUT_PULLUP);

    digitalWrite(2, LOW);
    digitalWrite(4, LOW);
    digitalWrite(6, LOW);
    digitalWrite(9, LOW);
    digitalWrite(12, LOW);
    digitalWrite(13, LOW);
    analogWrite(5, 0);

    Serial.begin(115200);
    serial.begin(115200);


    //Reset Variables

    o->dm_step_hold = 0;   
    o->cap_minutes = 0;   
    o-> reach_ok = 0;   
    o->dhw_kick_cycles = 0;   
    o->dhw_kick_active = false; 
    o->workingMode = 0;
    o->operationPcCycles= 0;
    o->cooldown_mode= false;
    o->cooldown= false;
    o->pwmCompressor= 0;
    o->pc_cyrcle_dhw= 0;
    o->cooldown_cyrcle= 0;
    o->dhw_degreeMinutes= 0;
    o->dhw_complete_working_cyrcles= 0;
    o->waterSetPoint = 0;
    o->degreeMinutes= 0;
    o->testRun= false;
    o->error= false;
    o->defrost= false;
    o->errorDescription= "";
    o->errorNumber= 0;
    o->checkedWater= 0;
    o->checkedWaterCyrcles= 0;
    o->operationSignal = false;
    o->index = 0;


    
    /*
    for ARDUINO
        op->operation = false; 
        op->dhw = false;    //
        op->emergency = false;
        op->mode = 0;
        // OFF = 0;
        // Heating = 1;
        // Cooling = 2;
        op->dhwTemperature = 50;
        op->waterSetPoint = 40.0;
        op->ambientSetPoint = 22.0;
        //Curvature Activation
        op->activateCurve = true;
        op->slope_Heating = 1.1;
        op->offset_Heating = 0;
        op->slope_Cooling = 1.1;
        op->offset_Cooling = 0;
        
        */
        
    //Activate Timers
    step = millis(); 
    commStep = millis();   
}

void loop() {
  
  ntc->sample_all();
  errorCheck();

  // 0) Emergency or hard error: centralize decision
  if (o->error && o->errorWeight == CRITICAL) {
    // Tell outdoor, stop HP motion safely
    deactivateEverything(op);          // sets compressor 0, valves safe, etc.
  }

  // 1) Main control cadence
  if (millis() - step >= CYCLE_STEPS) {
    step = millis();

    // ---------- DHW block ----------
    if (ACTIVATE_DHW && op->dhw) {

      // Clear electric backup if we overshot target with hysteresis
      if (o->dhwElectricBackUp && ntc->tdhw > (op->dhwTemperature + 5)) {
        o->dhwElectricBackUp = false;
      }

      if (o->workingMode == DHW) {
        if (o->cooldown) {
          cooldown();           // finishes cooldown after N cycles
        } else {
          controlDHW(op);         // your DHW minute controller
        }
      } else {  // not currently in DHW
        if (op->emergency) {
          // No compressor: use electric DHW if below restart
          if (ntc->tdhw < op->dhwTemperature - DHW_DT_RESTART) {
            o->dhwElectricBackUp = true;
          }
        } else {
          // Need DHW?
          if (ntc->tdhw < op->dhwTemperature - DHW_DT_RESTART) {
            if (o->workingMode == IDLE) {
              startDHW();       // sets valves, primes pump, etc.
            } else {
              cooldown();       // finish current mode → then DHW
              startDHW();
            }
          }
        }
      }
    }

    // ---------- Space heating/cooling ----------
    if (op->operation && o->workingMode != DHW) {
      if (o->cooldown) {
        cooldown();
      } else {
        if (op->mode == HEATING) {
          if (op->emergency) {
            checkFlowSwitch();
            
            if(o->error){
                activateHeatingBackup(op);
            }
          } else {
            if (o->workingMode == IDLE) {
              if (heatingOrCoolingRequirements(HEATING, op)) {
                startHeating();
              }
            } else if (o->workingMode == HEATING) {
              controlHeating(op);
            } else { // was COOLING, user wants HEATING
              cooldown();
              startHeating();
            }
          }
        } else if (op->mode == COOLING) {
          if (op->emergency) {
            // usually: do nothing (no electric cooling)
            
          } else {
            if (o->workingMode == IDLE) {
              if (heatingOrCoolingRequirements(COOLING, op)) {
                startCooling();
              }
            } else if (o->workingMode == COOLING) {
              controlCooling(op);
            } else { // was HEATING, user wants COOLING
              cooldown();
              startCooling();
            }
          }
        }
      }
    }
  }

  if(!op->operation && op->dhw && ntc->tout < 4){
    o->circulator = true;
    o->pwmCirculator = 30;
  }

  // 2) Communications cadence
  if (millis() - commStep >= COMMUNICATION_STEPS) {
    commStep = millis();
    handleCommunication(op);   // serial/modbus parse + telemetry push
  }
  // small yield for USB/ESP stacks; harmless on AVR
  delay(1);
}

//////////////////////
//       MAIN       //
//////////////////////

int main() {
    std::cout << "Starting Simulation\n";

    o  = new Operation();
    op = new OperationParams();
    ntc = new NTC();

    // now safe to set defaults
    op->operation = false;
    op->dhw = false;
    op->emergency = false;
    op->mode = IDLE;
    op->dhwTemperature = 50;
    op->waterSetPoint = 40.0;
    op->ambientSetPoint = 22.0;
    op->activateCurve = true;
    op->slope_Heating = 1.1;
    op->offset_Heating = 0;
    op->slope_Cooling = 1.1;
    op->offset_Cooling = 0;

    setup();
    int i = 0;
    while(true){
        scenarioIndex() = i;
        injectStatusFrame(true, false, false);
        loop();
        delay(2);
        i++;
    }
}