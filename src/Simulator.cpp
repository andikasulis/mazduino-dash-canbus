#include "Simulator.h"
#include "DataTypes.h"
#include "Config.h"
#include "Arduino.h"

static uint8_t simulatorMode = SIMULATOR_MODE_OFF;
static uint32_t lastSimUpdate = 0;
static uint32_t simulatorStep = 0;
static bool rpmIncreasing = true;
static constexpr uint16_t SIM_IDLE_MIN_RPM = 800;
static constexpr uint16_t SIM_IDLE_MAX_RPM = 900;
static constexpr uint16_t SIM_DRIVING_MIN_RPM = 1500;
static constexpr uint16_t SIM_DRIVING_MAX_RPM = 4000;
static constexpr uint16_t SIM_REDLINE_MIN_RPM = DEFAULT_MAX_RPM - 1000;
static constexpr uint16_t SIM_REDLINE_MAX_RPM = DEFAULT_MAX_RPM;
static constexpr uint16_t SIM_SWEEP_STEP_RPM = 50;

void initializeSimulator() {
  simulatorMode = SIMULATOR_MODE_OFF;
  lastSimUpdate = millis();
  simulatorStep = 0;
  rpmIncreasing = true;
  
  Serial.println("=== MAZDUINO SIMULATOR INITIALIZED ===");
  Serial.println("Simulator starts in OFF mode by default");
  Serial.println("Available modes:");
  Serial.println("0 = OFF (use real data)");
  Serial.printf("1 = RPM SWEEP (0-%d RPM)\n", DEFAULT_MAX_RPM);
  Serial.println("2 = ENGINE IDLE (800-900 RPM)");
  Serial.println("3 = DRIVING (1500-4000 RPM)");
  Serial.printf("4 = REDLINE (%d-%d RPM)\n", SIM_REDLINE_MIN_RPM, SIM_REDLINE_MAX_RPM);
  Serial.println("Send '1', '2', '3', '4' via Serial to change mode");
  Serial.println("Send '0' to turn off simulator");
  Serial.println("Send 'h' for help");
  Serial.println("======================================");
  
  // Keep simulator OFF by default - user must manually enable
  Serial.println("[SIM] Simulator OFF - Using real data from CAN/Serial");
}

void setSimulatorMode(uint8_t mode) {
  simulatorMode = mode;
  simulatorStep = 0;
  rpmIncreasing = true;
  
  // Reset RPM to appropriate starting value for each mode
  switch(mode) {
    case SIMULATOR_MODE_OFF:
      Serial.println("[SIM] Simulator OFF - Using real data");
      rpm = 0; // Reset to 0 when turning off
      break;
    case SIMULATOR_MODE_RPM_SWEEP:
      Serial.printf("[SIM] RPM SWEEP Mode - 0 to %d RPM\n", DEFAULT_MAX_RPM);
      rpm = 0; // Start from 0
      break;
    case SIMULATOR_MODE_ENGINE_IDLE:
      Serial.printf("[SIM] ENGINE IDLE Mode - %d-%d RPM\n", SIM_IDLE_MIN_RPM, SIM_IDLE_MAX_RPM);
      rpm = (SIM_IDLE_MIN_RPM + SIM_IDLE_MAX_RPM) / 2;
      break;
    case SIMULATOR_MODE_DRIVING:
      Serial.printf("[SIM] DRIVING Mode - %d-%d RPM\n", SIM_DRIVING_MIN_RPM, SIM_DRIVING_MAX_RPM);
      rpm = (SIM_DRIVING_MIN_RPM + SIM_DRIVING_MAX_RPM) / 2;
      break;
    case SIMULATOR_MODE_REDLINE:
      Serial.printf("[SIM] REDLINE Mode - %d-%d RPM\n", SIM_REDLINE_MIN_RPM, SIM_REDLINE_MAX_RPM);
      rpm = (SIM_REDLINE_MIN_RPM + SIM_REDLINE_MAX_RPM) / 2;
      break;
    default:
      Serial.println("[SIM] Unknown mode, turning off");
      simulatorMode = SIMULATOR_MODE_OFF;
      rpm = 0;
      break;
  }
}

uint8_t getSimulatorMode() {
  return simulatorMode;
}

void updateSimulatorData() {
  if (simulatorMode == SIMULATOR_MODE_OFF) {
    return; // Don't override real data
  }
  
  uint32_t currentTime = millis();
  if (currentTime - lastSimUpdate < 100) { // Update every 100ms
    return;
  }
  lastSimUpdate = currentTime;
  
  // Generate realistic sensor data based on RPM
  switch(simulatorMode) {
    case SIMULATOR_MODE_RPM_SWEEP:
      // Sweep from 0 to max RPM and back
      if (rpmIncreasing) {
        rpm = simulatorStep * SIM_SWEEP_STEP_RPM;
        if (rpm >= DEFAULT_MAX_RPM) {
          rpmIncreasing = false;
          simulatorStep = DEFAULT_MAX_RPM / SIM_SWEEP_STEP_RPM;
        } else {
          simulatorStep++;
        }
      } else {
        rpm = simulatorStep * SIM_SWEEP_STEP_RPM;
        if (rpm <= 0) {
          rpmIncreasing = true;
          simulatorStep = 0;
        } else {
          simulatorStep--;
        }
      }
      break;
      
    case SIMULATOR_MODE_ENGINE_IDLE:
      // Realistic idle with small variations
      rpm = 850 + (simulatorStep % 10) * 5;
      simulatorStep++;
      break;
      
    case SIMULATOR_MODE_DRIVING:
      // Simulate driving RPM patterns
      rpm = ((SIM_DRIVING_MIN_RPM + SIM_DRIVING_MAX_RPM) / 2) +
            sin(simulatorStep * 0.1) * ((SIM_DRIVING_MAX_RPM - SIM_DRIVING_MIN_RPM) / 2);
      simulatorStep++;
      break;
      
    case SIMULATOR_MODE_REDLINE:
      // High RPM simulation
      rpm = SIM_REDLINE_MIN_RPM + (simulatorStep % 40) * 25;
      simulatorStep++;
      break;
  }
  
  // Generate correlated sensor data based on RPM
  if (rpm == 0) {
    // Engine off
    mapData = 101;  // Atmospheric pressure (101 kPa)
    tps = 0;       // Throttle closed
    adv = 0;       // No advance
    afrConv = 14.7; // Stoichiometric
    fp = 0;        // No fuel pressure
    triggerError = 0;
    vss = 0;       // Not moving
    
    // Temperature sensors (engine off values)
    clt = 25;      // Ambient temp
    iat = 25;      // Ambient temp
    oilTemp = 25;  // Ambient oil temp
    oilPressure = 0; // No oil pressure when engine off
    bat = 12.8;    // Resting battery voltage
    
    // All indicators off
    syncStatus = false;
    fan = false;
    ase = false;
    wue = false;
    rev = false;
    launch = false;
    airCon = false;
    dfco = false;
  } else {
    // Engine running - generate realistic values
    tps = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 5, 85);
    
    // Calculate MAP based on RPM and throttle (simulating turbo)
    // Turbo starts spooling at ~2000 RPM
    if (rpm < 2000) {
      // Naturally aspirated range - vacuum to atmospheric
      mapData = map(rpm, SIM_IDLE_MIN_RPM, 2000, 35, 101);
    } else {
      // Turbo active - boost builds with RPM and throttle
      int rawBoost = map(rpm, 2000, DEFAULT_MAX_RPM, 0, 120);
      // Throttle affects boost response
      int boost = (rawBoost * tps) / 100;  // Scale by throttle position
      boost = constrain(boost, 0, 120);  // Max 120 kPa (~17.5 PSI) gauge
      
      // MAP is atmospheric (101 kPa) + boost
      mapData = 101 + boost;
    }
    adv = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 10, 35);
    
    // AFR varies with load
    if (rpm < 1000) {
      afrConv = 14.7; // Idle stoich
    } else if (rpm > 4000) {
      afrConv = 12.5; // Rich at high RPM
    } else {
      afrConv = 14.2; // Slightly lean cruise
    }
    
    fp = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 250, 350);
    triggerError = 0;                        // No errors in sim
    vss = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 0, 160);
    
    // Temperature sensors (engine running)
    clt = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 85, 105);
    iat = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 30, 55);
    oilTemp = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 80, 115);
    oilPressure = map(rpm, SIM_IDLE_MIN_RPM, DEFAULT_MAX_RPM, 150, 450);
    bat = 14.2;                            // Charging voltage
    
    // Engine indicators based on RPM
    syncStatus = true;                      // Engine synced
    fan = (clt > 90);                      // Fan on when hot
    ase = (clt < 60);                      // After start enrichment when cold
    wue = (clt < 80);                      // Warm up enrichment
    rev = (rpm > 5500);                    // Rev limiter warning
    launch = false;                        // Launch control off
    airCon = false;                        // AC off
    dfco = (rpm > 2000 && tps < 10);      // DFCO at high RPM, low throttle
  }
  
  // Add some realistic noise/variation
  if (rpm > 0) {
    rpm += random(-10, 10);
    mapData += random(-2, 2);               // ±2 kPa MAP variation (includes boost)
    afrConv += (random(-20, 20) / 100.0);   // ±0.2 AFR variation
    bat += (random(-5, 5) / 100.0);         // ±0.05V variation
    tps += random(-2, 2);                   // ±2% TPS variation
    adv += random(-1, 1);                   // ±1° advance variation
    oilTemp += (random(-10, 10) / 10.0);    // ±1°C oil temp variation
    oilPressure += random(-5, 5);           // ±5 kPa oil pressure variation
    
    // Ensure values stay within realistic bounds
    // Don't constrain RPM too tightly in sweep mode to allow proper cycling
    if (simulatorMode == SIMULATOR_MODE_RPM_SWEEP) {
      rpm = constrain(rpm, 0, DEFAULT_MAX_RPM);
    } else {
      rpm = constrain(rpm, 0, DEFAULT_MAX_RPM);
    }
    mapData = constrain(mapData, 20, 250);  // Allow turbo MAP values (20-250 kPa)
    afrConv = constrain(afrConv, 10.0, 18.0);
    bat = constrain(bat, 11.0, 15.0);
    tps = constrain(tps, 0, 100);
    adv = constrain(adv, -5, 40);
    oilTemp = constrain(oilTemp, 40, 140);     // 40-140°C oil temp range
    oilPressure = constrain(oilPressure, 50, 600); // 50-600 kPa oil pressure range
  }
  
  // Print current values every 2 seconds
  static uint32_t lastPrint = 0;
  if (currentTime - lastPrint > 2000) {
    float boost = (mapData - 101) / 100.0;  // Calculate boost in bar for display
    Serial.printf("[SIM] RPM:%d MAP:%d BOOST:%.2fbar TPS:%d OilT:%.1f OilP:%.0f AFR:%.1f BAT:%.1f VSS:%d\n", 
                  rpm, mapData, boost, tps, oilTemp, oilPressure, afrConv, bat, vss);
    
    // Extra debug for RPM sweep mode
    if (simulatorMode == SIMULATOR_MODE_RPM_SWEEP) {
      Serial.printf("[SIM] Sweep Debug - Step:%d Direction:%s Target RPM:%d\n", 
                    simulatorStep, rpmIncreasing ? "UP" : "DOWN", simulatorStep * SIM_SWEEP_STEP_RPM);
    }
    
    lastPrint = currentTime;
  }
}
