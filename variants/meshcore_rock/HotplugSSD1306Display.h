#pragma once

#include <helpers/ui/DisplayDriver.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#define SSD1306_NO_SPLASH
#include <Adafruit_SSD1306.h>

#ifndef DISPLAY_ADDRESS
  #define DISPLAY_ADDRESS     0x3C
#endif
#ifndef ROCK_OLED_I2C_HZ
  #define ROCK_OLED_I2C_HZ    400000UL   // bus clock during frame transfers (100 kHz otherwise)
#endif

// SSD1306 128x64 I2C driver for a panel that can be plugged in and pulled out at any time.
// Standalone version of SSD1306Display (helpers/ui) that keeps "panel present" separate from
// "UI wants it on", re-initialises a re-attached panel and never starts an I2C transfer on a
// stuck bus. Defines the UIColor statics itself, so SSD1306Display.cpp must not be built with it.
class HotplugSSD1306Display : public DisplayDriver {
  Adafruit_SSD1306 _oled;
  bool     _buffer_ready = false;   // Adafruit begin() ran once, so the frame buffer exists
  bool     _present = false;        // panel answers on the bus
  bool     _on = false;             // state requested by the UI
  bool     _attach_event = false;
  uint8_t  _ack_streak = 0;
  uint8_t  _nack_streak = 0;
  uint32_t _next_probe = 0;
  uint16_t _color = SSD1306_WHITE;

  bool probe();
  bool initPanel();
  void poll();

public:
  HotplugSSD1306Display() : DisplayDriver(128, 64), _oled(128, 64, &Wire, -1, ROCK_OLED_I2C_HZ, 100000UL) { }

  bool begin();                     // true if a panel is attached right now
  bool isPresent() const { return _present; }

  bool isOn() override { return _present && _on; }
  void turnOn() override;
  void turnOff() override;
  void clear() override;
  void startFrame(ColorVal bkg = UIColor::window_bkg) override;
  void setTextSize(int sz) override;
  void setColor(ColorVal c) override;
  void setCursor(int x, int y) override;
  void print(const char* str) override;
  void fillRect(int x, int y, int w, int h) override;
  void drawRect(int x, int y, int w, int h) override;
  void drawXbm(int x, int y, const uint8_t* bits, int w, int h) override;
  uint16_t getTextWidth(const char* str) override;
  void endFrame() override;
  bool consumeAttachEvent() override;
};
