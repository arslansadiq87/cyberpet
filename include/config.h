#pragma once

// Optional Wi-Fi credentials for NTP time sync.
// Leave these empty to run with compile-time fallback clock.
// Example:
// #define WIFI_SSID "MyHomeWiFi"
// #define WIFI_PASSWORD "MyWiFiPassword"
#define WIFI_SSID ""
#define WIFI_PASSWORD ""

// POSIX timezone string. Default is Pakistan Standard Time.
// Change this for your local timezone if needed.
#define CLOCK_TZ "PKT-5"
