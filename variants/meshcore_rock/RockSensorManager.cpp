#include <Arduino.h>
#include "RockSensorManager.h"

#ifdef GPS_BAUD_RATE
  #define ROCK_GPS_BAUD GPS_BAUD_RATE
#else
  #define ROCK_GPS_BAUD 9600   // NEO-6M default
#endif

bool RockSensorManager::begin() {
  bool ok = EnvironmentSensorManager::begin();   // initBasicGPS() starts Serial1 on the GPS pins
  _uart_on = true;
  return ok;
}

void RockSensorManager::gpsUartOn() {
  if (_uart_on) return;
  pinMode(PIN_GPS_TX, INPUT_PULLUP);
  Serial1.setPins(PIN_GPS_TX, PIN_GPS_RX);
  Serial1.begin(ROCK_GPS_BAUD);
  _uart_on = true;
}

void RockSensorManager::gpsUartOff() {
  if (!_uart_on) return;
  Serial1.end();
  _uart_on = false;
  pinMode(PIN_GPS_TX, INPUT_PULLUP);   // keep both lines at a defined level while the UART is off
  pinMode(PIN_GPS_RX, INPUT_PULLUP);
}

bool RockSensorManager::setSettingValue(const char* name, const char* value) {
  if (strcmp(name, "gps") == 0) {
    bool on = strcmp(value, "0") != 0;
    if (on) gpsUartOn();
    bool ok = EnvironmentSensorManager::setSettingValue(name, value);
    if (!on) gpsUartOff();   // there is no GPS enable pin: stopping the UART saves ~0.9 mA
    _gps_present = false;
    _next_presence_check = millis() + ROCK_GPS_TIMEOUT_MS;   // give the receiver time to talk
    return ok;
  }
  return EnvironmentSensorManager::setSettingValue(name, value);
}

void RockSensorManager::loop() {
  EnvironmentSensorManager::loop();   // parses NMEA while the GPS is enabled

  uint32_t now = millis();
  if ((int32_t)(now - _next_presence_check) < 0) return;
  _next_presence_check = now + 1000;

  bool present = gps_active && _nmea.hasSeenNmea()
              && (uint32_t)(now - _nmea.getLastNmeaMillis()) < ROCK_GPS_TIMEOUT_MS;
  if (_gps_present && !present) {
    // Receiver unplugged (or switched off). MicroNMEA would keep reporting the last fix as
    // valid, and the provider would push that frozen time into the RTC every 30 minutes.
    _nmea.syncTime();   // clears the parser state
    MESH_DEBUG_PRINTLN("ROCK: GPS receiver gone, fix cleared");
  } else if (!_gps_present && present) {
    MESH_DEBUG_PRINTLN("ROCK: GPS receiver detected");
  }
  _gps_present = present;
}

RockSensorManager::GpsState RockSensorManager::getGpsState() {
  if (!gps_active) return GPS_OFF;
  if (!_gps_present) return GPS_ABSENT;
  return _nmea.isValid() ? GPS_FIX : GPS_NO_FIX;
}

bool RockSensorManager::querySensors(uint8_t requester_permissions, CayenneLPP& telemetry) {
  next_available_channel = TELEM_CHANNEL_SELF + 1;

  if ((requester_permissions & TELEM_PERM_LOCATION) && getGpsState() == GPS_FIX) {
    telemetry.addGPS(TELEM_CHANNEL_SELF, node_lat, node_lon, node_altitude);
  }

  if (requester_permissions & TELEM_PERM_ENVIRONMENT) {
    // Power is left out on purpose: the LPP power field has 1 W resolution.
    RockPowerReading r;
    if (_power.readSolar(r)) {
      telemetry.addVoltage(ROCK_TELEM_CH_SOLAR, r.volts);
      telemetry.addCurrent(ROCK_TELEM_CH_SOLAR, r.amps);
    }
    if (_power.readBattery(r)) {
      telemetry.addVoltage(ROCK_TELEM_CH_BATT, r.volts);
      telemetry.addCurrent(ROCK_TELEM_CH_BATT, r.amps);
    }
    float t, rh;
    if (_aht.read(t, rh)) {   // cached: the measurement runs in board.loop(), nothing blocks here
      telemetry.addTemperature(ROCK_TELEM_CH_AIR, t);
      telemetry.addRelativeHumidity(ROCK_TELEM_CH_AIR, rh);
    }
    next_available_channel = ROCK_TELEM_CH_AIR + 1;
  }
  return true;
}
