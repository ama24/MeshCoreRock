#include <Arduino.h>
#include "target.h"
#include <helpers/ArduinoHelpers.h>

static_assert(LORA_TX_POWER <= RA01SHP_MAX_SX1262_DBM, "LORA_TX_POWER exceeds the Ra-01SH-P front-end input limit");
static_assert(MAX_LORA_TX_POWER <= RA01SHP_MAX_SX1262_DBM, "MAX_LORA_TX_POWER exceeds the Ra-01SH-P front-end input limit");

MeshCoreRockBoard board;

RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, SPI);

WRAPPER_CLASS radio_driver(radio, board);

VolatileRTCClock fallback_clock;
AutoDiscoverRTCClock rtc_clock(fallback_clock);

MicroNMEALocationProvider nmea(Serial1, &rtc_clock);
RockSensorManager sensors(nmea, board.power(), board.aht());

#ifdef DISPLAY_CLASS
  DISPLAY_CLASS display;
  MomentaryButton user_btn(PIN_USER_BTN, ROCK_BTN_LONG_PRESS_MS, true, true);
#endif

bool radio_init() {
  rtc_clock.begin(Wire);
  return radio.std_init(&SPI);
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);  // create new random identity
}

#ifdef DISPLAY_CLASS
// Status page shown when the OLED is plugged in (repeater / room server / sensor UIs).
// 6 lines of 21 characters.
void renderBoardStatusPage(DisplayDriver& d) {
  char line[32];
  RockPowerReading r;

  d.setTextSize(1);
  d.setColor(UIColor::primary_txt);

  if (board.power().readBattery(r)) {
    snprintf(line, sizeof(line), "BAT %.2fV %6.1fmA", r.volts, r.amps * 1000.0f);
  } else {
    snprintf(line, sizeof(line), "BAT %.2fV (adc)", board.getBattMilliVolts() / 1000.0f);
  }
  d.setCursor(0, 0);
  d.print(line);

  if (board.power().readSolar(r)) {
    snprintf(line, sizeof(line), "SOL %.2fV %6.1fmA", r.volts, r.amps * 1000.0f);
  } else {
    strcpy(line, "SOL --");
  }
  d.setCursor(0, 11);
  d.print(line);

  // With an AHT sensor fitted, this line alternates every 3 s: GPS state / air temperature.
  float air_t, air_rh;
  bool show_air = board.aht().read(air_t, air_rh) && ((millis() / 3000) & 1);
  if (show_air) {
    snprintf(line, sizeof(line), "AIR %.1fC  %.0f%%RH", air_t, air_rh);
  } else switch (sensors.getGpsState()) {
    case RockSensorManager::GPS_OFF:
      strcpy(line, "GPS off");
      break;
    case RockSensorManager::GPS_ABSENT:
      strcpy(line, "GPS not connected");
      break;
    case RockSensorManager::GPS_NO_FIX:
      snprintf(line, sizeof(line), "GPS no fix (%ld sat)", sensors.getGpsSatellites());
      break;
    case RockSensorManager::GPS_FIX:
      snprintf(line, sizeof(line), "GPS fix, %ld sat", sensors.getGpsSatellites());
      break;
  }
  d.setCursor(0, 22);
  d.print(line);

  snprintf(line, sizeof(line), "RX %lu  TX %lu",
      (unsigned long)radio_driver.getPacketsRecv(), (unsigned long)radio_driver.getPacketsSent());
  d.setCursor(0, 33);
  d.print(line);

  snprintf(line, sizeof(line), "RSSI %d  SNR %.1f", (int)radio_driver.getLastRSSI(), radio_driver.getLastSNR());
  d.setCursor(0, 44);
  d.print(line);

  uint32_t lv = board.getLowVoltageCountdownSecs();
  if (lv > 0) {
    snprintf(line, sizeof(line), "LOW BATT! off in %lus", (unsigned long)lv);
  } else {
    uint32_t up = board.getUptimeSecs();
    snprintf(line, sizeof(line), "UP %lud%02luh%02lum TX%+ddBm",
        (unsigned long)(up / 86400), (unsigned long)((up / 3600) % 24), (unsigned long)((up / 60) % 60),
        (int)radio.getEffectiveTxPower());
  }
  d.setCursor(0, 55);
  d.print(line);
}
#endif
