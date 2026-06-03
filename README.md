# PlantWateringSystem

Automated plant watering controller running on an ESP32 (Denky32), built with ESP-IDF via PlatformIO. Supports up to 7 plants + 1 pump via relay board, with a web UI for manual control and scheduling.

## Hardware

- **Board:** Denky32 (ESP32)
- **Relay board:** up to 8-channel (active-low)
- **Default GPIO mapping:** relay 0 = pump, relays 1–7 = valves (starting at GPIO 15)

## Getting started

### 1. Prerequisites

- [PlatformIO](https://platformio.org/) (CLI or VS Code extension)
- Python 3 (for the HTML embedding pre-script)

### 2. Configure

```bash
cp src/config.h.example src/config.h
```

Edit `src/config.h` and set your WiFi credentials and timezone:

```c
#define WIFI_SSID      "your-ssid"
#define WIFI_PASSWORD  "your-password"
#define DEFAULT_TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"
```

Optionally adjust the relay GPIO base pin and count in `src/config.h` and `src/relay.h`.

### 3. Build & flash

```bash
pio run --target upload
```

Monitor serial output:

```bash
pio device monitor
```

### 4. Use

Once connected, the device prints its IP over serial. Open it in a browser to access the web UI where you can:

- Name your plants
- Trigger manual watering
- Set up automatic watering schedules

## Project structure

```
src/
  config.h.example   # copy to config.h and fill in credentials
  relay.{c,h}        # GPIO relay driver
  watering.{c,h}     # watering task (valve + pump sequencing)
  scheduler.{c,h}    # time-based watering schedules
  plants.{c,h}       # plant name storage (NVS)
  wifi.{c,h}         # WiFi connection
  timesync.{c,h}     # SNTP time sync
  webserver.{c,h}    # HTTP web UI
```
