#pragma once

#include <helpers/sensors/EnvironmentSensorManager.h>
#include <helpers/sensors/MicroNMEALocationProvider.h>
#include "RockPowerMonitor.h"
#include "RockAHT.h"

// Telemetry layout: channel 1 = battery (ADC), MCU temperature and GPS (added by the examples
// and below); channel 2 = solar INA226; channel 3 = battery-side INA226; channel 4 = AHT10/AHT20
// air temperature and humidity. Channels are fixed, so they keep their meaning whatever is fitted.
#ifndef ROCK_TELEM_CH_SOLAR
  #define ROCK_TELEM_CH_SOLAR   2
#endif
#ifndef ROCK_TELEM_CH_BATT
  #define ROCK_TELEM_CH_BATT    3
#endif
#ifndef ROCK_TELEM_CH_AIR
  #define ROCK_TELEM_CH_AIR     4
#endif
#ifndef ROCK_GPS_TIMEOUT_MS
  #define ROCK_GPS_TIMEOUT_MS   5000   // no valid NMEA sentence for this long = receiver unplugged
#endif

// Same extension pattern as MuziBaseSensorManager (variants/muzi_base).
class RockSensorManager : public EnvironmentSensorManager {
  MicroNMEALocationProvider& _nmea;
  RockPowerMonitor& _power;
  RockAHT& _aht;
  bool     _uart_on = false;
  bool     _gps_present = false;
  uint32_t _next_presence_check = 0;

  void gpsUartOn();

public:
  enum GpsState { GPS_OFF, GPS_ABSENT, GPS_NO_FIX, GPS_FIX };

  RockSensorManager(MicroNMEALocationProvider& nmea, RockPowerMonitor& power, RockAHT& aht)
    : EnvironmentSensorManager(nmea), _nmea(nmea), _power(power), _aht(aht) { }

  bool begin() override;
  void loop() override;
  bool querySensors(uint8_t requester_permissions, CayenneLPP& telemetry) override;
  bool setSettingValue(const char* name, const char* value) override;

  GpsState getGpsState();
  long getGpsSatellites() { return _nmea.satellitesCount(); }

  // Safe at any time: Uart::end() hangs on a UART that never started, so only end Serial1
  // when this class knows it is running.
  void gpsUartOff();
};
