#pragma once

#include <Arduino.h>

#ifndef ROCK_AHT_INTERVAL_MS
  #define ROCK_AHT_INTERVAL_MS  30000   // one measurement every 30 s (avoids self-heating)
#endif

// Optional AHT10 / AHT20 temperature and humidity sensor on the main I2C bus (0x38, or 0x39
// with ADDR high). Fitted or not, the node runs the same: a missing chip is re-probed every
// 10 s, and a chip that stops answering is dropped after 3 failed reads.
//
// Not the Adafruit AHTX0 library: its busy-wait loops forever when a read fails (getStatus()
// returns 0xFF, which has the busy bit set), so a loose sensor would freeze the node. Here a
// measurement is triggered in loop() and collected about 80 ms later, without blocking.
class RockAHT {
  enum State : uint8_t { ABSENT, IDLE, MEASURING };

  State    _state = ABSENT;
  uint8_t  _addr = 0;
  uint8_t  _errors = 0;
  bool     _valid = false;
  float    _temp_c = 0;
  float    _rh = 0;
  uint32_t _t_trigger = 0;
  uint32_t _next_action = 0;
  uint32_t _last_ok = 0;

  bool probe();
  bool probeAt(uint8_t addr);
  bool readStatus(uint8_t& status);
  bool waitIdle(uint8_t& status, uint32_t max_ms);
  bool writeCmd(uint8_t c0, uint8_t c1, uint8_t c2, uint8_t len);
  void fail();

public:
  void begin();
  void loop();

  // Last good reading; false if no sensor is fitted or the reading is older than 3 intervals.
  bool read(float& temp_c, float& rh) const;
  bool isPresent() const { return _state != ABSENT; }
  uint8_t address() const { return _addr; }
  uint32_t ageSecs() const { return (millis() - _last_ok) / 1000; }
};
