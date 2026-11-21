#pragma once

#include <Arduino.h>

#ifndef ROCK_INA_SOLAR_ADDR
  #define ROCK_INA_SOLAR_ADDR    0x41   // solar input INA226: A1 = GND, A0 = VS
#endif
#ifndef ROCK_INA_BATT_ADDR
  #define ROCK_INA_BATT_ADDR     0x40   // battery output INA226: A1 = A0 = GND
#endif
#ifndef ROCK_SHUNT_SOLAR_OHMS
  #define ROCK_SHUNT_SOLAR_OHMS  0.1f
#endif
#ifndef ROCK_SHUNT_BATT_OHMS
  #define ROCK_SHUNT_BATT_OHMS   0.1f
#endif

struct RockPowerReading {
  float volts = 0;   // INA226 bus voltage
  float amps = 0;    // from the shunt voltage; the sign follows the IN+/IN- wiring
};

// Minimal INA226 driver. Every I2C error is reported to the caller, so a missing or glitched
// chip is never mistaken for 0 V. Current is computed from the shunt-voltage register, so no
// calibration register is needed (and a chip reset cannot corrupt the current reading).
class RockINA226 {
  uint8_t _addr;
  float   _shunt_ohms;
  bool    _present = false;
  uint8_t _errors = 0;

  bool readReg(uint8_t reg, uint16_t& value);
  bool writeReg(uint8_t reg, uint16_t value);

public:
  RockINA226(uint8_t addr, float shunt_ohms) : _addr(addr), _shunt_ohms(shunt_ohms) { }

  bool probe();                         // check the IDs and start continuous conversions
  bool read(RockPowerReading& out);
  bool checkConfig();                   // rewrite the config if a supply glitch reset the chip
  void powerDown();
  bool isPresent() const { return _present; }
};

class RockPowerMonitor {
  RockINA226 _solar;
  RockINA226 _batt;
  uint32_t   _next_maint = 0;

public:
  RockPowerMonitor()
    : _solar(ROCK_INA_SOLAR_ADDR, ROCK_SHUNT_SOLAR_OHMS), _batt(ROCK_INA_BATT_ADDR, ROCK_SHUNT_BATT_OHMS) { }

  void begin();
  void loop();                          // re-probes missing chips every 10 s
  void powerDown();                     // before SYSTEMOFF: ~330 uA -> ~0.5 uA per chip

  bool readSolar(RockPowerReading& out) { return _solar.read(out); }
  bool readBattery(RockPowerReading& out) { return _batt.read(out); }
  bool solarPresent() const { return _solar.isPresent(); }
  bool batteryPresent() const { return _batt.isPresent(); }

  // The nRF52 TWIM driver busy-waits forever if SCL is held low (e.g. a half-inserted
  // connector), so no transfer is started unless both lines idle high. Uses digitalRead()
  // only: the pins stay configured by Wire.begin().
  static bool busIdle();
  // Clock out a slave stuck mid-byte (9 SCL pulses + STOP), then restart the I2C driver.
  static void recoverBus();
};
