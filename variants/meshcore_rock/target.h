#pragma once

// Self-contained: also included by shared code (NRF52Board.cpp, CommonRadioPrefs.cpp).

#define RADIOLIB_STATIC_ONLY 1
#include <RadioLib.h>
#include <helpers/radiolib/RadioLibWrappers.h>
#include <helpers/radiolib/CustomSX1262Wrapper.h>
#include <helpers/AutoDiscoverRTCClock.h>
#include <helpers/sensors/MicroNMEALocationProvider.h>
#include "MeshCoreRockBoard.h"
#include "RockSX1262.h"
#include "RockSensorManager.h"
#ifdef DISPLAY_CLASS
  #include "HotplugSSD1306Display.h"
  #include <helpers/ui/MomentaryButton.h>
#endif

extern MeshCoreRockBoard board;
extern RADIO_CLASS radio;
extern WRAPPER_CLASS radio_driver;
extern AutoDiscoverRTCClock rtc_clock;
extern RockSensorManager sensors;

#ifdef DISPLAY_CLASS
  extern DISPLAY_CLASS display;
  extern MomentaryButton user_btn;
  void renderBoardStatusPage(DisplayDriver& d);   // UI_BOARD_STATUS_PAGE hook
#endif

bool radio_init();
mesh::LocalIdentity radio_new_identity();
