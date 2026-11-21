#include "RockPowerMonitor.h"

#include <MeshCore.h>
#include <Wire.h>

#define INA226_REG_CONFIG   0x00
#define INA226_REG_SHUNT    0x01        // signed, 2.5 uV per LSB
#define INA226_REG_BUS      0x02        // unsigned, 1.25 mV per LSB
#define INA226_REG_MANUF    0xFE        // 0x5449 ("TI")
#define INA226_REG_DIE      0xFF        // 0x226x

// AVG = 16 samples, VBUSCT = VSHCT = 1.1 ms, continuous shunt + bus: a new averaged
// result about every 35 ms.
#define INA226_CONFIG_RUN   0x4527
#define INA226_CONFIG_OFF   0x4520      // same settings, MODE = power-down

// ---------------------------------------------------------------- bus helpers

bool RockPowerMonitor::busIdle() {
  return digitalRead(PIN_BOARD_SDA) == HIGH && digitalRead(PIN_BOARD_SCL) == HIGH;
}

void RockPowerMonitor::recoverBus() {
  Wire.end();

  digitalWrite(PIN_BOARD_SCL, HIGH);    // preload the latches: open-drain HIGH = released
  digitalWrite(PIN_BOARD_SDA, HIGH);
  pinMode(PIN_BOARD_SCL, OUTPUT_S0D1);
  pinMode(PIN_BOARD_SDA, INPUT_PULLUP);

  for (int i = 0; i < 9 && digitalRead(PIN_BOARD_SDA) == LOW; i++) {
    digitalWrite(PIN_BOARD_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(PIN_BOARD_SCL, HIGH);
    delayMicroseconds(5);
  }

  // STOP condition: SDA rises while SCL is high
  pinMode(PIN_BOARD_SDA, OUTPUT_S0D1);
  digitalWrite(PIN_BOARD_SDA, LOW);
  delayMicroseconds(5);
  digitalWrite(PIN_BOARD_SCL, HIGH);
  delayMicroseconds(5);
  digitalWrite(PIN_BOARD_SDA, HIGH);
  delayMicroseconds(5);

  Wire.setPins(PIN_BOARD_SDA, PIN_BOARD_SCL);
  Wire.begin();
}

// ---------------------------------------------------------------- INA226

bool RockINA226::readReg(uint8_t reg, uint16_t& value) {
  if (!RockPowerMonitor::busIdle()) return false;
  Wire.beginTransmission(_addr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(_addr, (size_t)2) != 2) return false;
  uint8_t hi = Wire.read();
  uint8_t lo = Wire.read();
  value = ((uint16_t)hi << 8) | lo;
  return true;
}

bool RockINA226::writeReg(uint8_t reg, uint16_t value) {
  if (!RockPowerMonitor::busIdle()) return false;
  Wire.beginTransmission(_addr);
  Wire.write(reg);
  Wire.write((uint8_t)(value >> 8));
  Wire.write((uint8_t)(value & 0xFF));
  return Wire.endTransmission() == 0;
}

bool RockINA226::probe() {
  uint16_t manuf = 0, die = 0;
  _present = readReg(INA226_REG_MANUF, manuf) && manuf == 0x5449
          && readReg(INA226_REG_DIE, die) && (die & 0xFFF0) == 0x2260
          && writeReg(INA226_REG_CONFIG, INA226_CONFIG_RUN);
  _errors = 0;
  return _present;
}

bool RockINA226::read(RockPowerReading& out) {
  if (!_present) return false;
  uint16_t shunt = 0, bus = 0;
  if (!readReg(INA226_REG_SHUNT, shunt) || !readReg(INA226_REG_BUS, bus)) {
    if (++_errors >= 3) _present = false;   // RockPowerMonitor::loop() re-probes it
    return false;
  }
  _errors = 0;
  out.amps = (float)(int16_t)shunt * 2.5e-6f / _shunt_ohms;
  out.volts = (float)bus * 1.25e-3f;
  return true;
}

bool RockINA226::checkConfig() {
  uint16_t cfg = 0;
  if (!readReg(INA226_REG_CONFIG, cfg)) return false;
  if ((cfg & 0x7FFF) != (INA226_CONFIG_RUN & 0x7FFF)) {
    return writeReg(INA226_REG_CONFIG, INA226_CONFIG_RUN);
  }
  return true;
}

void RockINA226::powerDown() {
  if (_present) writeReg(INA226_REG_CONFIG, INA226_CONFIG_OFF);
}

// ---------------------------------------------------------------- monitor

void RockPowerMonitor::begin() {
  bool solar = _solar.probe();
  bool batt = _batt.probe();
  MESH_DEBUG_PRINTLN("ROCK: INA226 solar@0x%02X %s, battery@0x%02X %s",
      ROCK_INA_SOLAR_ADDR, solar ? "found" : "missing", ROCK_INA_BATT_ADDR, batt ? "found" : "missing");
  _next_maint = millis() + 10000;
}

void RockPowerMonitor::loop() {
  if ((int32_t)(millis() - _next_maint) < 0) return;
  _next_maint = millis() + 10000;

  if (_solar.isPresent()) _solar.checkConfig(); else _solar.probe();
  if (_batt.isPresent()) _batt.checkConfig(); else _batt.probe();
}

void RockPowerMonitor::powerDown() {
  _solar.powerDown();
  _batt.powerDown();
}
