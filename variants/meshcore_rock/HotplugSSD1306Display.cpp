#ifdef DISPLAY_CLASS

#include "HotplugSSD1306Display.h"
#include "RockPowerMonitor.h"   // busIdle()

// Color scheme (same as SSD1306Display)
ColorVal UIColor::window_bkg = SSD1306_BLACK;
ColorVal UIColor::title_bkg = SSD1306_BLACK;
ColorVal UIColor::title_txt = SSD1306_WHITE;
ColorVal UIColor::primary_txt = SSD1306_WHITE;
ColorVal UIColor::secondary_txt = SSD1306_WHITE;
ColorVal UIColor::warning_txt = SSD1306_WHITE;
ColorVal UIColor::popup_bkg = SSD1306_BLACK;
ColorVal UIColor::popup_txt = SSD1306_WHITE;
ColorVal UIColor::corp_blue = SSD1306_WHITE;

bool HotplugSSD1306Display::probe() {
  if (!RockPowerMonitor::busIdle()) return false;
  Wire.beginTransmission(DISPLAY_ADDRESS);
  return Wire.endTransmission() == 0;
}

// Full SSD1306 init sequence. The first call also allocates the frame buffer; without a panel
// the transfers just NACK. Adafruit's begin() only fails if that allocation fails.
bool HotplugSSD1306Display::initPanel() {
  if (!RockPowerMonitor::busIdle()) return false;
#ifdef DISPLAY_ROTATION
  _oled.setRotation(DISPLAY_ROTATION);
#endif
  bool ok = _oled.begin(SSD1306_SWITCHCAPVCC, DISPLAY_ADDRESS, false, false);
  if (ok) _buffer_ready = true;
  return ok;
}

bool HotplugSSD1306Display::begin() {
  initPanel();
  _present = probe() || probe();      // immediate answer for the splash screen / companion PIN
  _ack_streak = _present ? 2 : 0;
  _nack_streak = _present ? 0 : 2;
  _next_probe = millis() + 1000;
  if (_present && _buffer_ready) {
    _oled.clearDisplay();
    _oled.display();
  }
  return _present;
}

void HotplugSSD1306Display::poll() {
  uint32_t now = millis();
  if ((int32_t)(now - _next_probe) < 0) return;
  _next_probe = now + 1000;

  if (probe()) {
    _nack_streak = 0;
    if (_ack_streak < 2) _ack_streak++;
  } else {
    _ack_streak = 0;
    if (_nack_streak < 2) _nack_streak++;
  }

  if (!_present && _ack_streak >= 2) {
    // panel plugged in (two answers in a row): it powered up blank, so run the full init
    if (initPanel()) {
      _oled.clearDisplay();
      _oled.display();
      if (!_on) _oled.ssd1306_command(SSD1306_DISPLAYOFF);
      _present = true;
      _attach_event = true;
    }
  } else if (_present && _nack_streak >= 2) {
    _present = false;                 // pulled out: stop all display traffic
  }
}

bool HotplugSSD1306Display::consumeAttachEvent() {
  poll();
  bool ev = _attach_event;
  _attach_event = false;
  return ev;
}

void HotplugSSD1306Display::turnOn() {
  _on = true;
  if (_present && RockPowerMonitor::busIdle()) _oled.ssd1306_command(SSD1306_DISPLAYON);
}

void HotplugSSD1306Display::turnOff() {
  _on = false;
  if (_present && RockPowerMonitor::busIdle()) _oled.ssd1306_command(SSD1306_DISPLAYOFF);
}

void HotplugSSD1306Display::clear() {
  if (!_buffer_ready) return;
  _oled.clearDisplay();
  if (_present && RockPowerMonitor::busIdle()) _oled.display();
}

void HotplugSSD1306Display::startFrame(ColorVal bkg) {
  if (!_buffer_ready) return;
  _oled.clearDisplay();   // TODO: apply 'bkg'
  _color = SSD1306_WHITE;
  _oled.setTextColor(_color);
  _oled.setTextSize(1);
  _oled.cp437(true);      // full 256 char 'Code Page 437' font
}

void HotplugSSD1306Display::setTextSize(int sz) {
  _oled.setTextSize(sz);
}

void HotplugSSD1306Display::setColor(ColorVal c) {
  _color = c;
  _oled.setTextColor(_color);
}

void HotplugSSD1306Display::setCursor(int x, int y) {
  _oled.setCursor(x, y);
}

void HotplugSSD1306Display::print(const char* str) {
  if (_buffer_ready) _oled.print(str);
}

void HotplugSSD1306Display::fillRect(int x, int y, int w, int h) {
  if (_buffer_ready) _oled.fillRect(x, y, w, h, _color);
}

void HotplugSSD1306Display::drawRect(int x, int y, int w, int h) {
  if (_buffer_ready) _oled.drawRect(x, y, w, h, _color);
}

void HotplugSSD1306Display::drawXbm(int x, int y, const uint8_t* bits, int w, int h) {
  if (_buffer_ready) _oled.drawBitmap(x, y, bits, w, h, _color);
}

uint16_t HotplugSSD1306Display::getTextWidth(const char* str) {
  int16_t x1, y1;
  uint16_t w, h;
  _oled.getTextBounds(str, 0, 0, &x1, &y1, &w, &h);
  return w;
}

void HotplugSSD1306Display::endFrame() {
  // pushes the frame whenever a panel is attached (the companion draws "Loading..." before turnOn())
  if (_buffer_ready && _present && RockPowerMonitor::busIdle()) _oled.display();
}

#endif // DISPLAY_CLASS
