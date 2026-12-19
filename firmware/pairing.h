#pragma once
#include <Preferences.h>

enum class NetworkStatus : uint8_t { Unpaired, Invalid, Offline, Connected };
bool pairUSB(Preferences &prefs, bool sdReady);
NetworkStatus connectSaved(Preferences &prefs);
