# esp32h2-disco

Turns a Waveshare **ESP32-H2-Zero** board into a Zigbee Home Automation
end device acting as a smart bulb, using the board's onboard WS2812 RGB
LED as the light source.

This is a **base project**: it joins a Zigbee network and exposes a
standard HA On/Off Light endpoint, so any Zigbee coordinator (Home
Assistant + ZHA/zigbee2mqtt, deCONZ, etc.) can pair with it and switch
the onboard LED on/off. Dimming and color are natural next steps — see
[Next steps](#next-steps).

## Hardware

- Board: Waveshare ESP32-H2-Zero (ESP32-H2FH4, 4MB flash, built-in
  802.15.4 radio for Zigbee/Thread)
- Light source: onboard addressable WS2812 RGB LED, driven over GPIO8
  (configurable via `idf.py menuconfig` → "ESP32-H2 Disco Light
  Configuration" if your board revision differs)

## Firmware layout

```
CMakeLists.txt          top-level project file
partitions.csv           custom partition table (adds Zigbee's NVS storage)
sdkconfig.defaults        target = esp32h2, Zigbee End Device role
main/
  esp_zb_light.c/.h        Zigbee stack init, BDB commissioning, On/Off endpoint
  light_driver.c/.h         WS2812 driver (led_strip component)
  idf_component.yml         dependencies: esp-zigbee-lib, esp-zboss-lib, led_strip
  Kconfig.projbuild          LIGHT_STRIP_GPIO option
```

## Prerequisites

- [ESP-IDF](https://github.com/espressif/esp-idf) v5.1 or newer, with the
  `esp32h2` target support installed
- The [esp-zigbee-sdk](https://github.com/espressif/esp-zigbee-sdk)
  components are pulled automatically by the IDF Component Manager from
  `main/idf_component.yml` on first build (requires network access)

## Build & flash

```bash
. $IDF_PATH/export.sh
idf.py set-target esp32h2
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

> This repository was scaffolded without a local ESP-IDF toolchain, so it
> has not yet been build-verified end-to-end. Run the steps above and fix
> up any component-version mismatches reported by `idf.py build` before
> relying on it.

## Pairing

On first boot (or after a factory reset) the device is "factory new" and
starts Zigbee network steering automatically, looking for a coordinator
with permit-join enabled. Put your coordinator (e.g. Home Assistant's ZHA
integration) into pairing mode and the device should join and appear as
an On/Off light named `ESP32H2-Disco` (manufacturer `Waveshare`).

To force a rejoin, erase flash before reflashing:

```bash
idf.py -p /dev/ttyACM0 erase-flash
```

## Next steps

The base firmware only wires up the On/Off cluster. To turn this into a
full dimmable/color bulb:

- Add a **Level Control** cluster to the endpoint and map
  `ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID` to LED brightness.
- Add a **Color Control** cluster and map hue/saturation (or XY) to RGB
  values sent to the WS2812 via `led_strip_set_pixel`.
- Persist the last on/off (and eventually brightness/color) state across
  reboots.
