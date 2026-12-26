#pragma once

#include <ArduinoJson.h>

// Stock CrossInk shares the settings file. It does not write CrossMoe-only settings and resets
// button actions it does not know. CrossMoe keeps its own copy of those and puts them back.
namespace SettingsKeep {

// Writes the copy from a freshly built settings document.
void save(const JsonDocument& settings);

// For a settings file that other firmware wrote: puts the kept values back into it. A button the
// other firmware changed to something else keeps that change. `defaults` is the settings document
// of a reader with nothing loaded yet. Returns false when there is no copy.
bool restore(JsonDocument& settings, const JsonDocument& defaults);

}  // namespace SettingsKeep
