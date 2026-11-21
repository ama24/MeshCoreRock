/*
 * variant.h - MeshCoreRock
 * ProMicro / SuperMini nRF52840 + Ai-Thinker Ra-01SH-P (SX1262 with internal PA/LNA front-end).
 * Pin numbers are Arduino indices into g_ADigitalPinMap (variant.cpp).
 */

#pragma once

#include "WVariant.h"

////////////////////////////////////////////////////////////////////////////////
// Low frequency clock source

#define VARIANT_MCK       (64000000ul)

#ifndef USE_LFXO          // build with -D USE_LFXO if the board has a 32.768 kHz crystal
#define USE_LFRC          // 32.768 kHz RC oscillator
#endif

////////////////////////////////////////////////////////////////////////////////
// Power

#define PIN_EXT_VCC          (21)     // P0.13: ProMicro VCC switch, kept HIGH like the ProMicro variant
#define EXT_VCC              (PIN_EXT_VCC)

#define BATTERY_PIN          (17)     // P0.31 / AIN7: 1M (to battery+) / 1M (to GND) divider + 100 nF
#define PIN_VBAT_READ        BATTERY_PIN
#define ADC_RESOLUTION       12

// nRF52 power management: boot voltage lock + LPCOMP wake on the battery divider
#define PWRMGT_LPCOMP_AIN    7        // AIN7 = P0.31
#ifndef PWRMGT_LPCOMP_REFSEL
#define PWRMGT_LPCOMP_REFSEL 12       // 9/16 VDD: wake at ~3.71 V battery with a 1M/1M divider and VDD = 3.3 V
#endif
#ifndef PWRMGT_VOLTAGE_BOOTLOCK
#define PWRMGT_VOLTAGE_BOOTLOCK 3300  // mV: refuse to boot below this (skipped on USB power)
#endif

////////////////////////////////////////////////////////////////////////////////
// Number of pins

#define PINS_COUNT           (23)
#define NUM_DIGITAL_PINS     (23)
#define NUM_ANALOG_INPUTS    (3)
#define NUM_ANALOG_OUTPUTS   (0)

////////////////////////////////////////////////////////////////////////////////
// UART pin definition (Serial1 = GPS; EnvironmentSensorManager re-pins it anyway)

#define PIN_SERIAL1_RX       (4)      // P0.22 <- GPS TX
#define PIN_SERIAL1_TX       (3)      // P0.20 -> GPS RX

////////////////////////////////////////////////////////////////////////////////
// I2C pin definition
// Defaults point at the real bus. (On the ProMicro variant the default SDA is P1.00,
// which is the user button on this board.)

#define WIRE_INTERFACES_COUNT 1

#define PIN_WIRE_SDA         (8)      // P1.04
#define PIN_WIRE_SCL         (7)      // P0.11

////////////////////////////////////////////////////////////////////////////////
// SPI pin definition
// Defaults point at the LoRa module. (On the ProMicro variant the default SCK is P0.17,
// which is RF_EN on this board: an early SPI.begin() would toggle the front-end enable.)

#define SPI_INTERFACES_COUNT 2

#define PIN_SPI_SCK          (12)     // P1.11
#define PIN_SPI_MISO         (15)     // P0.02
#define PIN_SPI_MOSI         (14)     // P1.15
#define PIN_SPI_NSS          (13)     // P1.13

#define PIN_SPI1_SCK         (18)     // unused pads
#define PIN_SPI1_MISO        (19)
#define PIN_SPI1_MOSI        (20)

////////////////////////////////////////////////////////////////////////////////
// Builtin LEDs

#define PIN_LED              (22)     // P0.15
#define LED_PIN              PIN_LED
#define LED_BLUE             PIN_LED
#define LED_BUILTIN          PIN_LED
#define LED_STATE_ON         1

////////////////////////////////////////////////////////////////////////////////
// Builtin buttons

#define PIN_BUTTON1          (6)      // P1.00, push to GND, internal pull-up
#define BUTTON_PIN           PIN_BUTTON1

//////////////////////////////////////////////////////////////////////////////
// LoRa: Ai-Thinker Ra-01SH-P

#define P_LORA_NSS                (13)    // P1.13
#define P_LORA_DIO_1              (11)    // P0.10
#define P_LORA_RESET              (10)    // P0.09
#define P_LORA_BUSY               (16)    // P0.29
#define P_LORA_MISO               (15)    // P0.02
#define P_LORA_SCLK               (12)    // P1.11
#define P_LORA_MOSI               (14)    // P1.15
#define P_LORA_RF_EN              (2)     // P0.17: front-end (PA + LNA) enable, HIGH for RX and TX

#define SX126X_DIO2_AS_RF_SWITCH  true    // DIO2 drives the module's internal TX/RX switch
#define SX126X_DIO3_TCXO_VOLTAGE  (0.0f)  // crystal, no TCXO (TCXO mode breaks RX on this module)

// Deliberately NOT defined: SX126X_RXEN / SX126X_TXEN / SX126X_POWER_EN.
// RF_EN must stay HIGH during TX; RadioLib's RX/TX switch pins would drop it while transmitting.
