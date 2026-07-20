# esp32h2-disco

Zigbee color light bulb firmware for the ESP32-H2, controllable from
Home Assistant.

The sketch joins a Zigbee network as an end device and exposes a Zigbee
Home Automation "Color Dimmable Light" endpoint. The onboard addressable
RGB LED acts as the light: Home Assistant can turn it on/off and set its
brightness and RGB color, and it will show up as a normal color light
entity (via ZHA or Zigbee2MQTT).

## Hardware

- An ESP32-H2 board with an onboard WS2812-style addressable RGB LED
  (e.g. ESP32-H2-DevKitM-1, LED on GPIO8).
- A Zigbee coordinator that Home Assistant supports and that already has
  a Zigbee network running (e.g. a SkyConnect, ConBee II, or Sonoff
  Zigbee dongle with the ZHA or Zigbee2MQTT integration).

If your board wires the RGB LED to a different pin or doesn't define
`RGB_BUILTIN`, edit the `RGB_BUILTIN` fallback near the top of
[`ZigbeeColorLight/ZigbeeColorLight.ino`](ZigbeeColorLight/ZigbeeColorLight.ino).

## Arduino IDE setup

1. Install the `esp32` board package (Espressif Arduino core) via
   **Boards Manager**, version 3.x or newer (needed for the built-in
   `Zigbee` library and `rgbLedWrite`).
2. Open `ZigbeeColorLight/ZigbeeColorLight.ino`.
3. In the **Tools** menu, set:
   - **Board**: `ESP32H2 Dev Module` (or your specific H2 board entry)
   - **Zigbee mode**: `Zigbee ED (end device)`
   - **Partition Scheme**: `Zigbee 4MB with spiffs`
   - **Port**: your board's serial port
   - On the very first upload (or after re-flashing a different Zigbee
     role/example), also set **Erase All Flash Before Sketch Upload**:
     `Enabled`, to clear any stale Zigbee network state.
4. Upload the sketch, then open the Serial Monitor at 115200 baud to
   watch it join the network.

## Pairing with Home Assistant

1. Put your Zigbee coordinator's network in pairing mode (in ZHA:
   **Settings -> Devices & Services -> ZHA -> Add device**; in
   Zigbee2MQTT: enable "Permit join" from the dashboard).
2. Power on the ESP32-H2 (or press the reset button). A freshly flashed
   device automatically searches for an open network and joins it - no
   button press is required.
3. Once joined, the device appears in Home Assistant as a light entity
   supporting on/off, brightness, and RGB color.

### Re-pairing / factory reset

Hold the **BOOT** button for 3 seconds. This erases the stored Zigbee
network credentials and reboots the device, so it can join a network
again (its own or a different one).

### Identify

Triggering "Identify" on the device from Home Assistant blinks the LED
white until identify finishes, then restores the light to its previous
state.

## Notes

- The light starts powered off after every boot/reset; Home Assistant
  restores its last commanded state once it resumes control.
- The device advertises RGB (XY) color only, no color-temperature mode,
  matching a plain color light bulb.
