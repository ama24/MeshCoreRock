#pragma once

#include <MeshCore.h>
#include <Arduino.h>
#include <helpers/NRF52Board.h>
#include "RockPowerMonitor.h"
#include "RockAHT.h"

// mV per ADC count: 12-bit, internal 0.6 V reference with gain 1/6 (3.6 V full scale),
// times the divider ratio (1 MOhm / 1 MOhm = 2). Refined at boot against the battery INA226.
#ifndef ROCK_VBAT_MULTIPLIER
  #define ROCK_VBAT_MULTIPLIER      (3600.0f / 4096.0f * 2.0f)
#endif
#ifndef ROCK_LOW_VOLTAGE_MV
  #define ROCK_LOW_VOLTAGE_MV       3300   // runtime cut-off, must persist for the whole window below
#endif
#ifndef ROCK_LOW_VOLTAGE_SAMPLES
  #define ROCK_LOW_VOLTAGE_SAMPLES  12     // consecutive low readings ...
#endif
#ifndef ROCK_VCHECK_MS
  #define ROCK_VCHECK_MS            5000   // ... one every 5 s (about 1 minute in total)
#endif
#ifndef ROCK_SOLAR_ACTIVE_MA
  #define ROCK_SOLAR_ACTIVE_MA      5      // solar input current above this counts as charging
#endif
#ifndef ROCK_WATCHDOG_SECS
  #define ROCK_WATCHDOG_SECS        0      // 0 = hardware watchdog disabled (test BLE OTA before enabling)
#endif
#ifndef ROCK_BTN_LONG_PRESS_MS
  #define ROCK_BTN_LONG_PRESS_MS    1000
#endif

class MeshCoreRockBoard : public NRF52Board {
  RockPowerMonitor _power;
  RockAHT  _aht;                                   // optional AHT10/AHT20 on the main I2C bus
  float    _adc_mult_user = 0.0f;                  // 'set adc.multiplier' (0 = automatic)
  float    _adc_mult_auto = ROCK_VBAT_MULTIPLIER;  // nominal divider value, calibrated at boot
  volatile bool _tx_active = false;
  uint8_t  _low_count = 0;
  uint8_t  _bus_stuck = 0;
  uint32_t _next_vcheck = 0;
  uint32_t _next_bus_check = 0;
  uint32_t _last_ms = 0;
  uint64_t _uptime_ms = 0;
  bool     _wdt_running = false;

  uint32_t readBattRaw();
  void calibrateAdc();
  void waitButtonRelease();
  void armButtonWake();
  void feedWatchdog();

protected:
#ifdef NRF52_POWER_MANAGEMENT
  void initiateShutdown(uint8_t reason) override;
#endif

public:
  MeshCoreRockBoard() : NRF52Board("MeshCoreRock_OTA") { }

  void begin() override;
  void loop() override;

  uint16_t getBattMilliVolts() override;
  bool setAdcMultiplier(float multiplier) override;
  float getAdcMultiplier() const override;
  const char* getManufacturerName() const override { return "MeshCoreRock"; }

  void onBeforeTransmit() override { _tx_active = true; }
  void onAfterTransmit() override { _tx_active = false; }

  bool hasSolarChargerDetect() const override { return _power.solarPresent(); }
  bool isSolarChargerActive() override;
  bool isChargerActive() override { return isSolarChargerActive(); }

  bool handleCommand(const char* command, uint32_t sender_timestamp, char* reply) override;

  void shutdownPeripherals() override;
  void powerOff() override;

  RockPowerMonitor& power() { return _power; }
  RockAHT& aht() { return _aht; }
  uint32_t getUptimeSecs() const { return (uint32_t)(_uptime_ms / 1000ULL); }
  uint32_t getLowVoltageCountdownSecs() const;   // 0 when no low-voltage shutdown is pending
};
