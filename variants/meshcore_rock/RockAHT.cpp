#include "RockAHT.h"

#include <MeshCore.h>
#include <Wire.h>
#include "RockPowerMonitor.h"   // busIdle(): never start a transfer on a stuck bus

#define AHT_CMD_SOFTRESET    0xBA
#define AHT_CMD_INIT_AHT10   0xE1   // + 0x08 0x00
#define AHT_CMD_INIT_AHT20   0xBE   // + 0x08 0x00
#define AHT_CMD_TRIGGER      0xAC   // + 0x33 0x00
#define AHT_STATUS_BUSY      0x80
#define AHT_STATUS_CAL       0x08

#define AHT_MEASURE_MS       80     // conversion time, datasheet: 75 ms
#define AHT_MEASURE_MAX_MS   300    // still busy after this = failed read
#define AHT_INIT_MAX_MS      300    // reset / init: some AHT10 clones are slow
#define AHT_RETRY_MS         2000
#define AHT_REPROBE_MS       10000

bool RockAHT::writeCmd(uint8_t c0, uint8_t c1, uint8_t c2, uint8_t len) {
  if (!RockPowerMonitor::busIdle()) return false;
  Wire.beginTransmission(_addr);
  Wire.write(c0);
  if (len > 1) {
    Wire.write(c1);
    Wire.write(c2);
  }
  return Wire.endTransmission() == 0;
}

bool RockAHT::readStatus(uint8_t& status) {
  if (!RockPowerMonitor::busIdle()) return false;
  if (Wire.requestFrom(_addr, (size_t)1) != 1) return false;
  status = Wire.read();
  return true;
}

bool RockAHT::waitIdle(uint8_t& status, uint32_t max_ms) {
  uint32_t t0 = millis();
  do {
    delay(10);
    if (!readStatus(status)) return false;
  } while ((status & AHT_STATUS_BUSY) && (millis() - t0) < max_ms);
  return (status & AHT_STATUS_BUSY) == 0;
}

// Only reached when something ACKs the address, so an empty bus costs one address byte.
bool RockAHT::probeAt(uint8_t addr) {
  _addr = addr;
  if (!RockPowerMonitor::busIdle()) return false;
  Wire.beginTransmission(addr);
  if (Wire.endTransmission() != 0) return false;

  uint8_t st = 0;
  if (!writeCmd(AHT_CMD_SOFTRESET, 0, 0, 1)) return false;
  delay(20);
  if (!waitIdle(st, AHT_INIT_MAX_MS)) return false;
  if (!(st & AHT_STATUS_CAL)) {
    writeCmd(AHT_CMD_INIT_AHT10, 0x08, 0x00, 3);
    if (!waitIdle(st, AHT_INIT_MAX_MS)) return false;
  }
  if (!(st & AHT_STATUS_CAL)) {
    writeCmd(AHT_CMD_INIT_AHT20, 0x08, 0x00, 3);   // AHT20 uses its own init command
    if (!waitIdle(st, AHT_INIT_MAX_MS)) return false;
  }
  return (st & AHT_STATUS_CAL) != 0;
}

bool RockAHT::probe() {
  if (probeAt(0x38) || probeAt(0x39)) return true;
  _addr = 0;
  return false;
}

void RockAHT::fail() {
  if (++_errors >= 3) {
    _state = ABSENT;
    _valid = false;
    _next_action = millis() + AHT_REPROBE_MS;
    MESH_DEBUG_PRINTLN("ROCK: AHT sensor stopped answering");
  } else {
    _state = IDLE;
    _next_action = millis() + AHT_RETRY_MS;
  }
}

void RockAHT::begin() {
  _errors = 0;
  _valid = false;
  if (probe()) {
    _state = IDLE;
    _next_action = millis();   // first measurement on the first loop()
    MESH_DEBUG_PRINTLN("ROCK: AHT10/AHT20 found at 0x%02X", _addr);
  } else {
    _state = ABSENT;
    _next_action = millis() + AHT_REPROBE_MS;
    MESH_DEBUG_PRINTLN("ROCK: no AHT10/AHT20 sensor");
  }
}

void RockAHT::loop() {
  uint32_t now = millis();

  switch (_state) {
    case ABSENT:
      if ((int32_t)(now - _next_action) < 0) return;
      _next_action = now + AHT_REPROBE_MS;
      if (probe()) {
        _state = IDLE;
        _errors = 0;
        _next_action = now;
        MESH_DEBUG_PRINTLN("ROCK: AHT10/AHT20 connected at 0x%02X", _addr);
      }
      return;

    case IDLE:
      if ((int32_t)(now - _next_action) < 0) return;
      if (writeCmd(AHT_CMD_TRIGGER, 0x33, 0x00, 3)) {
        _state = MEASURING;
        _t_trigger = now;
      } else {
        fail();
      }
      return;

    case MEASURING: {
      if ((now - _t_trigger) < AHT_MEASURE_MS) return;

      uint8_t d[6];
      bool ok = RockPowerMonitor::busIdle() && Wire.requestFrom(_addr, (size_t)6) == 6;
      if (ok) {
        for (int i = 0; i < 6; i++) d[i] = Wire.read();
        if (d[0] & AHT_STATUS_BUSY) {
          if ((now - _t_trigger) < AHT_MEASURE_MAX_MS) return;   // not done yet: look again next loop
          ok = false;
        }
      }
      if (ok) {
        uint32_t hraw = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
        uint32_t traw = ((uint32_t)(d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
        float rh = (float)hraw * (100.0f / 1048576.0f);
        float t = (float)traw * (200.0f / 1048576.0f) - 50.0f;
        ok = (hraw != 0 || traw != 0) && t >= -40.0f && t <= 85.0f;   // reject empty frames
        if (ok) {
          _temp_c = t;
          _rh = rh;
          _valid = true;
          _last_ok = now;
          _errors = 0;
        }
      }
      _state = IDLE;
      _next_action = now + ROCK_AHT_INTERVAL_MS;
      if (!ok) fail();
      return;
    }
  }
}

bool RockAHT::read(float& temp_c, float& rh) const {
  if (_state == ABSENT || !_valid) return false;
  if ((millis() - _last_ok) > 3UL * ROCK_AHT_INTERVAL_MS) return false;
  temp_c = _temp_c;
  rh = _rh;
  return true;
}
