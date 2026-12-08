#pragma once
#include <stdint.h>
#include <string.h>
// In-memory stand-in for the ESP32 NVS Preferences API (the simulator starts from blank NVS).
// "rot" is the screen rotation; any other key (Claude Ctrl's "target") shares one more slot.
extern int g_prefRot;
inline int g_prefOther = -1;
struct Preferences {
  bool begin(const char*, bool){ return true; }
  uint8_t getUChar(const char* k, uint8_t def){ int v = strcmp(k, "rot") ? g_prefOther : g_prefRot; return v < 0 ? def : (uint8_t)v; }
  size_t putUChar(const char* k, uint8_t v){ if (strcmp(k, "rot")) g_prefOther = v; else g_prefRot = v; return 1; }
};
