#pragma once
#include <Arduino.h>

// All Cardputer installer screens own the whole LCD. Never overlay a menu.
#ifdef ARDUINO_M5STACK_CARDPUTER
bool singleAppNotice(const char *title, const String &message, uint16_t color, bool confirmation=false);
void singleAppStage(const char *title, const String &detail);
void singleAppProgress(size_t done, size_t total);
void singleAppStatus(const char *title, const String &detail, uint16_t color);
#endif
