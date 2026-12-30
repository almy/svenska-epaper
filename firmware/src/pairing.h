#pragma once
#include <stdint.h>

class Preferences;

enum class NetworkStatus : uint8_t { Unpaired, Invalid, Offline, Connected };
bool pairUSB(Preferences &prefs, bool sdReady);
NetworkStatus connectSaved(Preferences &prefs);
