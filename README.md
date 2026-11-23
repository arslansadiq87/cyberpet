<div align="center">

  <img src="https://raw.githubusercontent.com/arslansadiq87/circuit-studio/main/techpanda%20logo.png" alt="TechPanda Logo" width="150">

  <h1>Tech Panda Labs</h1>

  <p>
    Create 3D electronics wiring diagrams, connect components,<br>
    and generate animated wiring tutorials.
  </p>

  <p>
    <a href="https://circuit.techpandalabs.com">
      <img src="https://img.shields.io/badge/Launch-Circuit_Studio-2563EB?style=for-the-badge" alt="Launch Circuit Studio">
    </a>
    <a href="https://techpandalabs.com">
      <img src="https://img.shields.io/badge/Explore-TechPanda_Labs-374151?style=for-the-badge" alt="Explore TechPanda Labs">
    </a>
  </p>

</div>

# ESP32-C6 CyberPet Smartwatch Display

A PlatformIO firmware project for an ESP32-C6 Super Mini cyberpet smartwatch display. It renders a 240x240 round GC9A01 watch UI with animated pet states, BMP280 temperature reactions, INMP441 microphone reactions, a digital clock, and optional Wi-Fi NTP sync.

## Hardware

- ESP32-C6 Super Mini
- 1.28 inch round GC9A01 TFT display, 240x240
- BMP280 temperature sensor over I2C
- INMP441 I2S microphone
- Optional Wi-Fi for NTP time sync
- Status LED on GPIO 15

## Wiring

| Module | Signal | ESP32-C6 GPIO |
| --- | --- | --- |
| Status LED | LED | GPIO 15 |
| GC9A01 TFT | SCLK | GPIO 4 |
| GC9A01 TFT | MOSI | GPIO 6 |
| GC9A01 TFT | DC | GPIO 2 |
| GC9A01 TFT | CS | GPIO 7 |
| GC9A01 TFT | RST | GPIO 1 |
| BMP280 | SDA | GPIO 19 |
| BMP280 | SCL | GPIO 20 |
| INMP441 | BCLK/SCK | GPIO 21 |
| INMP441 | WS/LRCL | GPIO 22 |
| INMP441 | DIN/SD | GPIO 23 |

Use the correct 3.3V and GND connections for every module. Do not power these modules from 5V unless your specific breakout board explicitly supports it.

## Software Requirements

- Visual Studio Code
- PlatformIO extension, or PlatformIO Core installed in a terminal
- USB driver for your ESP32-C6 board if your operating system needs one

PlatformIO installs the firmware libraries declared in `platformio.ini`:

- GFX Library for Arduino
- Adafruit BMP280 Library
- Adafruit Unified Sensor

## Wi-Fi and Time Configuration

Wi-Fi is optional. The pet runs without Wi-Fi and uses the firmware compile time as the fallback clock. Wi-Fi is only used to sync time through NTP.

Open `include/config.h` and change these values:

```cpp
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#define CLOCK_TZ "PKT-5"
```

For Wi-Fi, put your router name and password inside the quotes:

```cpp
#define WIFI_SSID "MyHomeWiFi"
#define WIFI_PASSWORD "MyWiFiPassword"
```

Keep both values empty if you do not want Wi-Fi:

```cpp
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
```

`CLOCK_TZ` uses a POSIX timezone string. The default is Pakistan Standard Time:

```cpp
#define CLOCK_TZ "PKT-5"
```

Change it only if you need another timezone.

## Build

From the project folder, run:

```sh
pio run
```

## Upload

Connect the ESP32-C6 Super Mini by USB, then run:

```sh
pio run -t upload
```

If PlatformIO does not auto-detect the serial port, specify it manually:

```sh
pio run -t upload --upload-port COM6
```

On Linux or macOS, the port is usually similar to `/dev/ttyUSB0`, `/dev/ttyACM0`, or `/dev/cu.usbmodem*`.

## Serial Monitor

Open the serial monitor at 115200 baud:

```sh
pio device monitor -b 115200
```

Expected boot messages include sensor scan details, BMP280 detection status, microphone initialization status, Wi-Fi/NTP status, and pet state changes.

## Behavior

- The display runs at about 25 FPS.
- The BMP280 is scanned at I2C address `0x76`, then fallback address `0x77`.
- Temperatures above 30 C switch the pet to hot mode.
- Temperatures below 18 C switch the pet to cold mode.
- Loud microphone input switches the pet to listening mode.
- Sudden loud sounds trigger surprised mode for about 2 seconds.
- If Wi-Fi connects, NTP sync uses `pool.ntp.org`, `time.nist.gov`, and `time.google.com`.

## Troubleshooting

- If the display is blank, recheck the TFT pins, power, ground, and display driver type. This firmware is for GC9A01.
- If temperature shows `--`, check BMP280 wiring and whether the board uses I2C address `0x76` or `0x77`.
- If the microphone gauge stays at zero, check INMP441 BCLK, WS, DIN, 3.3V, and GND wiring.
- If upload fails, press the board boot/reset button as required by your ESP32-C6 board, or pass the correct upload port.
- If NTP does not sync, confirm `WIFI_SSID`, `WIFI_PASSWORD`, and internet access. The firmware will still run with the compile-time fallback clock.

## Project Structure

```text
platformio.ini       PlatformIO board, framework, build flags, and libraries
include/config.h     User-editable Wi-Fi and timezone settings
src/main.cpp         Firmware, rendering, sensors, clock, and pet behavior
include/tft_setup.h  Compatibility helper for ESP32-C6 TFT builds
```
