#pragma once

#include <Arduino.h>

// Why the pedal started, this time and every time before. The chip's raw reset
// code tells apart what esp_reset_reason() calls the same (README, "Starts").
namespace starts {

// Counts this start in NVS. Call once, first thing in setup().
void count();

// This start's codes, the chip's revision, and the counts by reason.
String report();

}  // namespace starts
