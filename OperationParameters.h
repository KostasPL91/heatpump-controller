#pragma once
#include <cstdint>
#include <string>

class Operation {
public:

    Operation(){

    }

    //OUTPUTS
    bool threeWayValve; //D2
    bool circulator; //D4
    bool electicBackUP; //D6
    bool dhwElectricBackUp; //D12
    int  pwmCirculator; //D5
    bool activateCompressor; //D13
    bool coolingIndicator; //D9

    //INPUTS
    bool flowSwitch; //D11
    bool thermostat; //D3
    bool externalError; //D10
    
    //INTERNAL VARIABLES

    // Working  Mode;
    // OFF = 0;
    // HEATING = 1;
    // COOLING = 2;
    // DHW = 3;
    int  workingMode;

    //Variables During Operation
    int operationPcCycles;
    bool cooldown_mode;
    bool cooldown;
    int  pwmCompressor;
    int  pc_cyrcle_dhw;
    int  cooldown_cyrcle;
    int  dhw_degreeMinutes;
    int  dhw_complete_working_cyrcles;
    float waterSetPoint;
    uint8_t dm_step_hold;   
    uint8_t cap_minutes;  
    uint8_t reach_ok;   
    const  int N_DM = 12;  
    uint8_t dhw_kick_cycles;  
    bool dhw_kick_active; 
    int degreeMinutes;
    bool operationSignal;
    bool testRun;
    bool error;
    bool defrost;
    std::string errorDescription;
    int errorNumber;
    int checkedWater;
    int checkedWaterCyrcles;
    int index;
    int errorWeight;


    

};