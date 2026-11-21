#pragma once

#include <helpers/radiolib/CustomSX1262.h>

// Ai-Thinker Ra-01SH-P datasheet V1.0.3, section 6.6: "The maximum input power of the FEM
// chip must not exceed +3dBm; otherwise, the FEM chip may be damaged." The module adds about
// +26 dB, so +3 dBm SX1262 drive is roughly +29 dBm at the antenna.
#ifndef RA01SHP_MAX_SX1262_DBM
  #define RA01SHP_MAX_SX1262_DBM  3
#endif

class RockSX1262 : public CustomSX1262 {
  int8_t _effective_dbm = 0;

public:
  RockSX1262(Module* mod) : CustomSX1262(mod) { }

  // Every TX power path ends here: SX1262::begin() (LORA_TX_POWER), RadioLibWrapper::setTxPower()
  // (CLI 'set tx', companion app, values saved by older firmware). There is intentionally no
  // `using CustomSX1262::setOutputPower;`, so the unclamped two-argument overload is not
  // reachable through this class.
  int16_t setOutputPower(int8_t power) override {
    int8_t clipped = power;
    if (clipped > RA01SHP_MAX_SX1262_DBM) clipped = RA01SHP_MAX_SX1262_DBM;
    if (clipped < -9) clipped = -9;
    if (clipped != power) {
      MESH_DEBUG_PRINTLN("RockSX1262: TX power %d dBm clamped to %d dBm (Ra-01SH-P front-end limit)", power, clipped);
    }
    int16_t state = CustomSX1262::setOutputPower(clipped);
    if (state == RADIOLIB_ERR_NONE) _effective_dbm = clipped;
    return state;
  }

  int8_t getEffectiveTxPower() const { return _effective_dbm; }
};
