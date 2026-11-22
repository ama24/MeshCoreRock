# MeshCoreRock

Solar MeshCore node on a ProMicro / SuperMini nRF52840:

- **Radio:** Ai-Thinker **Ra-01SH-P**, an SX1262 with a built-in PA/LNA front-end, up to about +29 dBm.
- **Charging:** **CN3791** MPPT solar charger.
- **Monitoring:** two **INA226** chips, one on the solar input and one on the battery output.
- **Battery voltage:** a divider on P0.31.
- **Optional plug-ins:** a **NEO-6M** GPS and a **SSD1306 128x64** OLED. Both can be plugged in and pulled out while the node runs.
- **Optional sensor:** an **AHT10** or **AHT20** for air temperature and humidity. Units without one run exactly the same.

Builds: `MeshCoreRock_repeater`, `MeshCoreRock_room_server`, `MeshCoreRock_companion_radio_ble`, `MeshCoreRock_companion_radio_usb`, `MeshCoreRock_sensor`.

## Read this first: the Ra-01SH-P front-end

- **Never drive the SX1262 above +3 dBm** (datasheet V1.0.3, section 6.6). More than that can destroy the module's front-end.
  - This firmware clamps every TX power path to +3 dBm.
  - Stock ProMicro/Faketec MeshCore and Meshtastic DIY ProMicro builds drive +22 dBm. They also use P0.17 as RXEN, which switches the front-end off during TX. Do not flash them on this board.
- **Leave VCCPA (pin 5) floating.** The PA is powered from the module's 3V3 internally.
- **Never transmit without an antenna.**
- `set tx` and the app set the **SX1262 drive**, not the antenna power. The front-end adds about 26 dB:

  | Drive | Antenna (est.) |
  |---|---|
  | 0 dBm (default) | about +26 dBm |
  | +3 dBm (max) | about +29 dBm |

  In EU868 the 869.4–869.65 MHz band allows 27 dBm ERP, so keep the default unless you have measured your output.

## Wiring (ProMicro pin numbering)

| Function | nRF pin | Notes |
|---|---|---|
| LoRa NSS / SCK / MOSI / MISO | P1.13 / P1.11 / P1.15 / P0.02 | |
| LoRa RESET / DIO1 | P0.09 / P0.10 | NFC pins, switched to GPIO by the firmware |
| LoRa BUSY | P0.29 | |
| RF_EN | P0.17 | Held HIGH while running, LOW in shutdown |
| DIO2 / DIO3 | not connected | DIO2 drives the module's TX/RX switch internally; the module uses a crystal, so there is no TCXO on DIO3 |
| I2C SDA / SCL | P1.04 / P0.11 | Keep pull-ups on the main board, so the INA226s still work with the OLED unplugged |
| INA226 solar | 0x41 | A0 = 3V3, A1 = GND, 0.1 Ω shunt |
| INA226 battery | 0x40 | A0 = A1 = GND, 0.1 Ω shunt |
| AHT10 / AHT20 (optional) | 0x38 (0x39 with ADDR high) | 3V3, GND, SDA, SCL on the main I2C bus |
| GPS | P0.22 ← GPS TX, P0.20 → GPS RX | 9600 baud |
| Button | P1.00 | Push to GND; internal pull-up |
| Battery divider | P0.31 (AIN7) | 1 MΩ battery+ → P0.31, 1 MΩ P0.31 → GND, 100 nF P0.31 → GND |
| LED | P0.15 | |

If the GPS sends nothing, swap `PIN_GPS_RX` and `PIN_GPS_TX` in `platformio.ini`.

**Plug-in connector (OLED, GPS):**
- GND and 3V3 must connect before the signal pins.
- Fit 100 Ω series resistors and ESD protection on SDA, SCL and the UART lines.
- Fit 1 kΩ in series on MCU TX → GPS RX.
- For the most robust I2C hot-plug, put a TCA4307 hot-swap buffer in front of the OLED.

**Power:** put ≥100 µF at the module's 3V3 pin. TX draws about 690 mA.

## Flashing

1. Build and create the UF2 file:
   `pio run -e MeshCoreRock_repeater -t create_uf2`
   (or another env from the list above).
2. Double-tap reset. The UF2 drive appears.
3. Copy `.pio/build/<env>/firmware.uf2` onto the drive.
4. **First install:** open the USB serial console and run `erase`, then reboot.
   - This wipes leftover files from earlier firmware (for example Meshtastic).
   - The node gets a new identity.
5. Set the node name, admin password and radio settings as usual.

## Battery protection

- **Battery voltage** is read from the ADC on P0.31.
  - At boot it is auto-calibrated against the battery INA226.
  - `set adc.multiplier <x>` overrides the calibration; `set adc.multiplier 0` returns to automatic.
- **Boot lock:** the node refuses to boot below 3.3 V.
- **Runtime cut-off:** if the battery stays below 3.3 V for about 1 minute, the node shuts down.
  - The radio, front-end, INA226s and GPS UART are switched off first. Off current is about 0.4 mA, plus the GPS if one is plugged in.
- **Wake-up:** the node wakes by itself when the battery rises above about 3.71 V (LPCOMP on AIN7). A button press also wakes it.
- **On USB power**, neither the boot lock nor the cut-off applies.
- **Status:**
  - `get pwrmgt.bootreason` shows why the node last booted and shut down.
  - `get pwrmgt.bootmv` shows the battery voltage at boot.
  - `power` shows `solar_chg:yes` while the panel delivers more than 5 mA.

## Telemetry and CLI

| Channel | Contents |
|---|---|
| 1 | Battery voltage (ADC), MCU temperature, GPS position (only with a live fix) |
| 2 | Solar voltage and current (INA226 0x41) |
| 3 | Battery-side voltage and current (INA226 0x40) |
| 4 | Air temperature and humidity (AHT10/AHT20, only if fitted) |

- **Current** is sent as a magnitude: the telemetry format has no sign.
- **Power** is left out because the telemetry format only has 1 W steps. Compute it as V × I.
- **`ina`** prints both INA226 readings, the ADC battery voltage and the multiplier.
- **`aht`** prints the last AHT reading and its age, or `not connected`.

**AHT10 / AHT20:**
- **Detection:** the sensor is found at boot. A sensor connected later is picked up within 10 s, and one that stops answering is dropped after 3 failed reads. Either way the node keeps running normally.
- **Readings:** taken every 30 s (`-D ROCK_AHT_INTERVAL_MS=...`). Telemetry and the OLED show the last good reading, and nothing once it is more than 90 s old.
- **Placement:** keep the sensor away from the radio module and the 3.3 V regulator, ideally outside the enclosure in a vented shield. Inside a sealed box it measures the electronics, not the air.
- **Shared bus:** some AHT10 batches are reported to misbehave on a shared I2C bus. After fitting one, check that `ina` and the OLED still work. The AHT20 does not have this reputation.

## OLED (hot-plug)

- Plug the panel in at any time.
- **On plug-in:** within about 2 s it wakes on the status page:
  - battery and solar V/mA
  - GPS state (with an AHT sensor fitted, this line alternates with the air temperature and humidity every 3 s)
  - RX/TX packet counts, last RSSI/SNR
  - uptime and the actual TX drive
- **Pages:** a click switches between the status page and the radio page.
- **Auto-off:** the screen turns off after 20 s.
- **Repeater button:** hold for 5 s to power off; a press powers it back on.
- **Companion:** it uses its own pages, plus a sensors page.
  - The random BLE PIN is used only if the OLED was plugged in at boot. Otherwise the PIN is 123456.

## GPS (hot-plug)

- **First setup:** run `gps on` once; it is remembered.
- **Detection:** the receiver counts as connected while valid NMEA sentences arrive. Unplugging it clears the stored fix, so the clock is never set from a stale time.
- **Power:** there is no GPS enable pin.
  - The NEO-6M draws about 45 mA whenever it is plugged in, even with `gps off` and even while the node is shut down.
  - `gps off` stops the UART, saving about 0.9 mA, but the module itself keeps drawing that 45 mA.
- **Typical use:** plug it in, `gps on`, wait for a fix, run `gps setloc`, then unplug it.

## Optional build flags

| Flag | Effect |
|---|---|
| `-D ROCK_NRF_DCDC=1` | Enable the nRF52840 DC/DC regulator. Only if your SuperMini has the DC/DC inductor. |
| `-D ROCK_WATCHDOG_SECS=60` | Hardware watchdog. Test a BLE OTA update before relying on it. |
| `-D USE_LFXO` | Use the 32.768 kHz crystal, if fitted. Default is the RC oscillator, which drifts about 20 s/day without time sync. |
| `-D ROCK_LOW_VOLTAGE_MV=...` `-D PWRMGT_VOLTAGE_BOOTLOCK=...` `-D PWRMGT_LPCOMP_REFSEL=...` | Battery thresholds. |
| `-D ROCK_SHUNT_SOLAR_OHMS=...` `-D ROCK_SHUNT_BATT_OHMS=...` | INA226 shunt values. With 0.1 Ω full scale is ±819 mA, which TX bursts come close to. |
| `-D DISPLAY_ADDRESS=0x3D` | OLED at 0x3D. SH1106 1.3" panels are not supported by this driver. |
