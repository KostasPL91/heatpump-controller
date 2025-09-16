#pragma once
#include <string>
//Define For Easy Usage
#define WATER_TEMPERATURE 0
#define AMBIENT_TEMPERATURE 1
#define EXTERNAL_THERMOSTAT 2

#define DISABLED 0
#define COOLING 2
#define HEATING 1
#define DHW 3

#define CRITICAL 0
#define WARNING 1
//Water Temperature Limits
inline float LOWEST_WATER_TEMPERATURE = 4.0;
inline float HIGHEST_WATER_TEMPERATURE = 60.0;

//Compressor
inline float LOWEST_COMPRESSOR_FREQUENCY = 20.0;
inline float HIGHEST_COMPRESSOR_FREQUENCY = 100.0;

//Circulator
inline bool PWM_CIRCULATOR = true;
inline float LOWEST_CIRCULATOR_PERCENTAGE = 30.0;
inline float HIGHEST_CIRCULATOR_PERCENTAGE = 100.0;

//Water DT limits
inline float HIGHEST_WATER_DT = 15.0;
inline float LOWEST_WATER_DT = 0;

//Operation Limits
inline float LOWEST_OUTDOOR_TEMPERATURE_HEATING = -15.0;
inline float HIGHEST_OUTDOOR_TEMPERATURE_HEATING = 25.0;
inline float LOWEST_OUTDOOR_TEMPERATURE_COOLING = 17.0;
inline float HIGHEST_OUTDOOR_TEMPERATURE_COOLING = 50.0;
inline float LOWEST_OUTDOOR_TEMPERATURE_DHW = -15.0;
inline float HIGHEST_OUTDOOR_TEMPERATURE_DHW = 45.0;

//COOLING
inline float WATER_TEMPERATURE_RESTART_DT_COOLING = 3.0;
inline float AMBIENT_TEMPERATURE_RESTART_DT_COOLING = 0.5;

//HEATING
inline float WATER_TEMPERATURE_RESTART_DT_HEATING = 5.0;
inline float AMBIENT_TEMPERATURE_RESTART_DT_HEATING = 0.5;

//ELECTRIC BACKUP
inline bool ELECTIC_BACKUP = true;
inline float ELECTRIC_BACKUP_OUTDOOR_TEMPERATURE_UPPER_LIMIT = 2.0;
inline int ELECTRIC_BACKUP_DEGREEMINUTES = 100;

//DHW OPERATION
inline bool ACTIVATE_DHW = true;
inline float DHW_MAX_TEMPERATURE = 65.0;
inline float DHW_LEGIONELA_TARGET_TEMPERATURE = 62.0;
inline float DHW_TEMPERATURE_ABORT = 40.0;
inline float DHW_WATER_INCREASE = 10.0;
inline float DHW_DT_RESTART = 7.0;
inline int DHW_MAX_CYRCLES = 5400;
inline int DHW_LOCK_CYRCLES = 1800;
inline float DHW_SUPPLY_MAX = 55;

//DHW ELECTRIC BACKUP
inline bool DHW_ELECTIC_BACKUP = true;
inline int DHW_ELECTRIC_BACKUP_DELAY_TIME = 30;

//WORKING TYPE
inline int THERMOSTAT_MODE = AMBIENT_TEMPERATURE;

//TIMING VARIABLES
inline unsigned long CYCLE_STEPS = 6000;
inline unsigned long COMMUNICATION_STEPS = 2000;

//CHECK WATER TEMPERATURE IF THE THERMOSTAT MODE IS IN WATER TEMPERATURE
inline int WATER_CHECKED_CYCLES = 5;

//CLASS WITH OPERATION PARAMETERS SET BY THE USER
class OperationParams {
public:
	OperationParams(){
        
        
        operation = false; 
        dhw = false;    //
        emergency = false;
        mode = DISABLED;
        dhwTemperature = 50;
        waterSetPoint = 40.0;
        ambientSetPoint = 22.0;
        //Curvature Activation
        activateCurve = true;
        slope_Heating = 1.1;
        offset_Heating = 0;
        slope_Cooling = 1.1;
        offset_Cooling = 0;

	}
    
    static bool operation; 
    static bool dhw;   
    static bool activateCurve;
    static bool emergency;
    static int mode;
    static int offset_Heating;
    static int offset_Cooling;
    static int dhwTemperature;
    static float ambientSetPoint;
    static float slope_Heating;
    static float waterSetPoint;
    static float slope_Cooling;


};

