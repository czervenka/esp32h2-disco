# esp32h2-disco

Turns a Waveshare **ESP32-H2-Zero** board into a Zigbee Home Automation
end device acting as a smart bulb, using the board's onboard WS2812 RGB
LED as the light source.

It joins a Zigbee network and exposes a standard HA Color Dimmable Light
endpoint (On/Off + Level Control + Color Control, XY color mode), so any
Zigbee coordinator (Home Assistant + ZHA/zigbee2mqtt, deCONZ, etc.) can
pair with it and control the onboard LED's power, brightness and color.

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
a color dimmable light named `ESP32H2-Disco` (manufacturer `Waveshare`)
with brightness and color controls.

To force a rejoin, erase flash before reflashing:

```bash
idf.py -p /dev/ttyACM0 erase-flash
```

> Whenever the firmware's Zigbee endpoint/cluster list changes (as it did
> when the gamma control was added, and again with the Power Configuration
> cluster added for battery reporting), already-paired coordinators won't
> see the change until they re-interview the device: remove and re-pair it
> (or in ZHA, use "reconfigure device") rather than just reflashing.

### Battery / power

This is a battery-powered end device, so it uses Zigbee **light sleep**:
the radio and CPU power down whenever the stack has no pending work, and
only wake once per `ED_KEEP_ALIVE` interval (currently 5 s, see
`main/esp_zb_light.h`) to poll the parent for buffered commands, or
immediately when driving the LED in response to one. This trades a little
worst-case latency (up to ~5 s before an On/Off/brightness command is
picked up) for a large cut in average idle current versus keeping the
receiver on continuously. Deep sleep was deliberately not used: a device in
deep sleep can't receive Zigbee commands at all, which isn't acceptable for
something that needs to turn on when told to.

The device also exposes a standard **Power Configuration** cluster so
coordinators (e.g. ZHA) know it's battery-powered and show a battery-level
entity. The board has no battery-voltage sense circuit today, so the
reported battery percentage is currently a stub ("unknown") rather than a
real reading — wiring up an ADC read against a voltage divider is a
follow-up hardware-dependent task.

### Dimming gamma correction

CurrentLevel is linear, but perceived brightness isn't, so the light also
exposes a gamma correction factor (default 2.2, range 1.0-4.0) applied to
brightness before it drives the LED. It's exposed as a generic **Analog
Output** cluster's PresentValue rather than a custom attribute on Level
Control, because ZCL has no standard attribute for this and coordinators
don't render unrecognized custom attributes as UI controls — Analog Output
is a generic cluster Home Assistant's ZHA (and most other coordinators)
already know how to expose automatically, as a `number` entity named
"Gamma", no custom quirk required.

## Next steps

- Persist the last on/off/brightness/color state across reboots.
- Report real battery percentage: add an ADC read against a battery voltage
  divider (if/when the board has one) and update the Power Configuration
  cluster's `BatteryPercentageRemaining` attribute instead of the current
  stub "unknown" value.
