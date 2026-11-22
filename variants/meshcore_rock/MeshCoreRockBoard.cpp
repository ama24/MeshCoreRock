#include <Arduino.h>
#include <Wire.h>
#include <nrf_sdm.h>
#include <nrf_soc.h>

#include "MeshCoreRockBoard.h"
#include "target.h"   // sensors: the GPS UART is powered down with the other peripherals

#ifdef NRF52_POWER_MANAGEMENT
static const PowerMgtConfig power_config = {
  .lpcomp_ain_channel = PWRMGT_LPCOMP_AIN,
  .lpcomp_refsel = PWRMGT_LPCOMP_REFSEL,
  .voltage_bootlock = PWRMGT_VOLTAGE_BOOTLOCK
};
#endif

void MeshCoreRockBoard::begin() {
  NRF52Board::begin();   // startup reason + nRFCrypto

#if defined(ROCK_NRF_DCDC) && ROCK_NRF_DCDC
  // only when the nRF52840 board has the DC/DC inductor fitted
  uint8_t sd_enabled = 0;
  sd_softdevice_is_enabled(&sd_enabled);
  if (sd_enabled) {
    sd_power_dcdc_mode_set(NRF_POWER_DCDC_ENABLE);
  } else {
    NRF_POWER->DCDCEN = 1;
  }
#endif

  // ProMicro VCC switch (P0.13): keep the 3.3 V output on, like the ProMicro variant.
  pinMode(PIN_EXT_VCC, OUTPUT);
  digitalWrite(PIN_EXT_VCC, HIGH);

  // Ra-01SH-P front-end (PA + LNA) must be enabled for RX as well as TX. 3V3 is already up,
  // which meets the datasheet sequencing (3V3 before or together with RF_EN).
  pinMode(P_LORA_RF_EN, OUTPUT);
  digitalWrite(P_LORA_RF_EN, HIGH);

  pinMode(PIN_USER_BTN, INPUT_PULLUP);

  // GPS lines: keep them at a defined level while the receiver is unplugged or the UART is off.
  pinMode(PIN_GPS_TX, INPUT_PULLUP);   // MCU RX <- GPS TX (the nRF core sets no pull-up itself)
  pinMode(PIN_GPS_RX, INPUT_PULLUP);   // MCU TX -> GPS RX (the UART takes over when it starts)

  pinMode(PIN_VBAT_READ, INPUT);

  Wire.setPins(PIN_BOARD_SDA, PIN_BOARD_SCL);
  Wire.begin();
  if (!RockPowerMonitor::busIdle()) {
    RockPowerMonitor::recoverBus();
  }

  _power.begin();
  _aht.begin();
  calibrateAdc();
  _last_ms = millis();

#ifdef NRF52_POWER_MANAGEMENT
  checkBootVoltage(&power_config);   // does not return if the battery is below the boot lock
#endif

  delay(10);   // give the SX1262 some time to power up
}

// ---------------------------------------------------------------- battery

uint32_t MeshCoreRockBoard::readBattRaw() {
  analogReadResolution(12);
  analogSampleTime(40);   // the 1M/1M divider is a high-impedance source
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += analogRead(PIN_VBAT_READ);
  }
  return sum / 8;
}

void MeshCoreRockBoard::calibrateAdc() {
  RockPowerReading b;
  if (!_power.readBattery(b) || b.volts < 2.5f) return;   // no battery INA226: keep the nominal value
  uint32_t raw = readBattRaw();
  if (raw < 100) return;                                   // divider not fitted
  float m = (b.volts * 1000.0f) / (float)raw;
  if (m > ROCK_VBAT_MULTIPLIER * 0.9f && m < ROCK_VBAT_MULTIPLIER * 1.1f) {
    _adc_mult_auto = m;
    MESH_DEBUG_PRINTLN("ROCK: ADC multiplier calibrated to %.4f (INA226 %.3f V)", m, b.volts);
  } else {
    MESH_DEBUG_PRINTLN("ROCK: ADC calibration rejected (%.4f), check the P0.31 divider", m);
  }
}

uint16_t MeshCoreRockBoard::getBattMilliVolts() {
  float mult = (_adc_mult_user > 0.0f) ? _adc_mult_user : _adc_mult_auto;
  return (uint16_t)(readBattRaw() * mult);
}

bool MeshCoreRockBoard::setAdcMultiplier(float multiplier) {
  _adc_mult_user = (multiplier > 0.0f) ? multiplier : 0.0f;   // 0 = back to automatic
  return true;
}

float MeshCoreRockBoard::getAdcMultiplier() const {
  return (_adc_mult_user > 0.0f) ? _adc_mult_user : _adc_mult_auto;
}

bool MeshCoreRockBoard::isSolarChargerActive() {
  RockPowerReading s;
  return _power.readSolar(s) && s.amps * 1000.0f > ROCK_SOLAR_ACTIVE_MA;
}

uint32_t MeshCoreRockBoard::getLowVoltageCountdownSecs() const {
  if (_low_count == 0) return 0;
  return (uint32_t)(ROCK_LOW_VOLTAGE_SAMPLES - _low_count) * ROCK_VCHECK_MS / 1000;
}

// ---------------------------------------------------------------- housekeeping

void MeshCoreRockBoard::feedWatchdog() {
#if ROCK_WATCHDOG_SECS > 0
  if (_wdt_running) NRF_WDT->RR[0] = WDT_RR_RR_Reload;
#endif
}

void MeshCoreRockBoard::loop() {
  uint32_t now = millis();
  _uptime_ms += (uint32_t)(now - _last_ms);
  _last_ms = now;

#if ROCK_WATCHDOG_SECS > 0
  // started here rather than in onBootComplete(): the sensor role never calls that
  if (!_wdt_running) {
    NRF_WDT->CONFIG = (WDT_CONFIG_HALT_Pause << WDT_CONFIG_HALT_Pos) | (WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos);
    NRF_WDT->CRV = (uint32_t)ROCK_WATCHDOG_SECS * 32768UL - 1;
    NRF_WDT->RREN = WDT_RREN_RR0_Msk;
    NRF_WDT->TASKS_START = 1;
    _wdt_running = true;
  }
#endif
  feedWatchdog();

  // I2C health: all I2C traffic is synchronous, so both lines must idle high here.
  if ((int32_t)(now - _next_bus_check) >= 0) {
    _next_bus_check = now + 1000;
    if (RockPowerMonitor::busIdle()) {
      _bus_stuck = 0;
    } else if (++_bus_stuck >= 2) {
      MESH_DEBUG_PRINTLN("ROCK: I2C bus stuck, running recovery");
      RockPowerMonitor::recoverBus();
      _bus_stuck = 0;
    }
  }

  _power.loop();
  _aht.loop();

#ifdef NRF52_POWER_MANAGEMENT
  // Runtime low-voltage protection (MeshCore only checks at boot). The sustained window
  // ignores TX sags; the LPCOMP wake (~3.71 V) gives ~0.4 V of hysteresis.
  if ((int32_t)(now - _next_vcheck) >= 0) {
    _next_vcheck = now + ROCK_VCHECK_MS;
    if (!_tx_active) {
      uint16_t mv = getBattMilliVolts();
      if (mv > 1000 && mv < ROCK_LOW_VOLTAGE_MV && !isExternalPowered()) {
        if (++_low_count >= ROCK_LOW_VOLTAGE_SAMPLES) {
          MESH_DEBUG_PRINTLN("ROCK: battery %u mV below %u mV, shutting down", (unsigned)mv, (unsigned)ROCK_LOW_VOLTAGE_MV);
          initiateShutdown(SHUTDOWN_REASON_LOW_VOLTAGE);
        }
      } else {
        _low_count = 0;
      }
    }
  }
#endif
}

bool MeshCoreRockBoard::handleCommand(const char* command, uint32_t sender_timestamp, char* reply) {
  if (strcmp(command, "ina") == 0) {
    RockPowerReading s, b;
    char sol[28], bat[28];
    if (_power.readSolar(s)) {
      snprintf(sol, sizeof(sol), "%.3fV %.1fmA", s.volts, s.amps * 1000.0f);
    } else {
      strcpy(sol, "absent");
    }
    if (_power.readBattery(b)) {
      snprintf(bat, sizeof(bat), "%.3fV %.1fmA", b.volts, b.amps * 1000.0f);
    } else {
      strcpy(bat, "absent");
    }
    sprintf(reply, "sol:%s bat:%s adc:%umV mult:%.4f", sol, bat, (unsigned)getBattMilliVolts(), getAdcMultiplier());
    return true;
  }
  if (strcmp(command, "aht") == 0) {
    float t, rh;
    if (!_aht.isPresent()) {
      strcpy(reply, "aht: not connected");
    } else if (_aht.read(t, rh)) {
      sprintf(reply, "aht@0x%02X: %.2fC %.1f%%RH (%lus ago)", _aht.address(), t, rh, (unsigned long)_aht.ageSecs());
    } else {
      sprintf(reply, "aht@0x%02X: no reading yet", _aht.address());
    }
    return true;
  }
  return false;
}

// ---------------------------------------------------------------- shutdown

void MeshCoreRockBoard::waitButtonRelease() {
  // a button still held at SYSTEMOFF would wake the board straight away
  uint32_t t0 = millis();
  while (digitalRead(PIN_USER_BTN) == LOW && (millis() - t0) < 3000) {
    feedWatchdog();
    delay(5);
  }
  delay(50);   // settle
}

void MeshCoreRockBoard::armButtonWake() {
  // a press (to GND) wakes the board from SYSTEMOFF; shutdownPeripherals() leaves this pin alone
  nrf_gpio_cfg_sense_input(g_ADigitalPinMap[PIN_USER_BTN], NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);
}

void MeshCoreRockBoard::shutdownPeripherals() {
  NRF52Board::shutdownPeripherals();   // display off, LoRa reset + sleep, GPS provider stop
  digitalWrite(P_LORA_RF_EN, LOW);     // front-end off: module deep sleep ~360 uA (datasheet table 4)
  _power.powerDown();                  // INA226s: ~330 uA each -> ~0.5 uA
  sensors.gpsUartOff();                // the UART receiver costs ~900 uA while it runs
}

#ifdef NRF52_POWER_MANAGEMENT
void MeshCoreRockBoard::initiateShutdown(uint8_t reason) {
  waitButtonRelease();
  // Unlike the XIAO reference, power the radio down first: otherwise the module keeps
  // listening (~13 mA) while the MCU is "off".
  shutdownPeripherals();
  if (reason == SHUTDOWN_REASON_LOW_VOLTAGE || reason == SHUTDOWN_REASON_BOOT_PROTECT) {
    configureVoltageWake(power_config.lpcomp_ain_channel, power_config.lpcomp_refsel);
  }
  armButtonWake();
  enterSystemOff(reason);
}
#endif

void MeshCoreRockBoard::powerOff() {
#ifdef NRF52_POWER_MANAGEMENT
  initiateShutdown(SHUTDOWN_REASON_USER);   // records the reason; button wake only
#else
  waitButtonRelease();
  armButtonWake();
  NRF52Board::powerOff();
#endif
}
