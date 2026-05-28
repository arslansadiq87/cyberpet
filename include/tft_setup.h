#pragma once

// TFT_eSPI 2.5.x does not yet have a dedicated ESP32-C6 processor path.
// Use its generic Arduino SPI path for C6 while keeping driver, pins, and
// display options configured by platformio.ini build flags.
#if defined(CONFIG_IDF_TARGET_ESP32C6)
  #undef ESP32
#endif
