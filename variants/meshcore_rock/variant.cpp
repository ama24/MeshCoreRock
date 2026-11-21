#include "variant.h"
#include "wiring_constants.h"
#include "wiring_digital.h"

// Same pin map as variants/promicro (ProMicro / SuperMini nRF52840 header pins).
const uint32_t g_ADigitalPinMap[] = {
  8,  // P0.08 = 0
  6,  // P0.06 = 1
  17, // P0.17 = 2   RF_EN (Ra-01SH-P front-end enable)
  20, // P0.20 = 3   MCU TX -> GPS RX
  22, // P0.22 = 4   MCU RX <- GPS TX
  24, // P0.24 = 5
  32, // P1.00 = 6   user button (to GND)
  11, // P0.11 = 7   I2C SCL
  36, // P1.04 = 8   I2C SDA
  38, // P1.06 = 9
  9,  // P0.09 = 10  LoRa RESET (NFC1 used as GPIO)
  10, // P0.10 = 11  LoRa DIO1  (NFC2 used as GPIO)
  43, // P1.11 = 12  LoRa SCK
  45, // P1.13 = 13  LoRa NSS
  47, // P1.15 = 14  LoRa MOSI
  2,  // P0.02 = 15  LoRa MISO
  29, // P0.29 = 16  LoRa BUSY
  31, // P0.31 = 17  battery divider (AIN7)
  33, // P1.01 = 18
  34, // P1.02 = 19
  37, // P1.05 = 20
  13, // P0.13 = 21  ProMicro VCC switch
  15  // P0.15 = 22  blue LED
};

void initVariant() {}
