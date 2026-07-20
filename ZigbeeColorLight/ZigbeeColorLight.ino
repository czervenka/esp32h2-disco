/**
 * ESP32-H2 Zigbee color light bulb.
 *
 * Joins a Zigbee network as an end device and exposes the onboard
 * addressable RGB LED as a Zigbee Home Automation "Color Dimmable Light".
 * Pair it with any Zigbee coordinator Home Assistant supports (ZHA or
 * Zigbee2MQTT) to control on/off, brightness and color from HA.
 *
 * Required Arduino IDE settings (Tools menu):
 *   Board:                     ESP32H2 Dev Module (or your specific H2 board)
 *   Zigbee mode:                Zigbee ED (end device)
 *   Partition Scheme:           Zigbee 4MB with spiffs
 *   Erase All Flash Before Sketch Upload: Enabled (first flash only)
 *
 * See README.md for full setup and Home Assistant pairing instructions.
 */

#include <Arduino.h>

#ifndef ZIGBEE_MODE_ED
#error "Zigbee end device mode is not selected: Tools -> Zigbee mode -> Zigbee ED (end device)"
#endif

#include "Zigbee.h"

// Onboard addressable RGB LED. RGB_BUILTIN is provided by the board variant
// (e.g. wired to GPIO8 on ESP32-H2-DevKitM-1). Override if your board wires
// the LED elsewhere or doesn't define RGB_BUILTIN.
#ifndef RGB_BUILTIN
#define RGB_BUILTIN 8
#endif
static const uint8_t LED_PIN = RGB_BUILTIN;

// BOOT button (GPIO9 on ESP32-H2), used to factory reset / leave the network.
static const uint8_t BUTTON_PIN = BOOT_PIN;
static const uint32_t FACTORY_RESET_HOLD_MS = 3000;

#define ZIGBEE_LIGHT_ENDPOINT 10

ZigbeeColorDimmableLight zbLight = ZigbeeColorDimmableLight(ZIGBEE_LIGHT_ENDPOINT);

// Applies the light's on/off + level + RGB color state to the LED, called
// whenever Home Assistant changes any of them.
void applyLightState(bool state, uint8_t red, uint8_t green, uint8_t blue, uint8_t level) {
  if (!state) {
    rgbLedWrite(LED_PIN, 0, 0, 0);
    return;
  }
  float brightness = (float)level / 255;
  rgbLedWrite(LED_PIN, red * brightness, green * brightness, blue * brightness);
}

// Blinks the LED white while Home Assistant's "Identify" action is active.
void identify(uint16_t time_s) {
  static bool blinkOn = false;
  if (time_s == 0) {
    zbLight.restoreLight();  // identify finished, restore the real light state
    return;
  }
  blinkOn = !blinkOn;
  rgbLedWrite(LED_PIN, blinkOn ? 255 : 0, blinkOn ? 255 : 0, blinkOn ? 255 : 0);
}

// Holding BOOT for FACTORY_RESET_HOLD_MS wipes the stored Zigbee network
// info and reboots, so the bulb can be paired to a (different) network again.
void handleFactoryResetButton() {
  if (digitalRead(BUTTON_PIN) != LOW) {
    return;
  }
  delay(50);  // debounce
  uint32_t pressStart = millis();
  while (digitalRead(BUTTON_PIN) == LOW) {
    if (millis() - pressStart > FACTORY_RESET_HOLD_MS) {
      Serial.println("Factory resetting Zigbee and rebooting...");
      delay(500);
      Zigbee.factoryReset();  // erases network state and restarts the device
    }
    delay(50);
  }
}

void setup() {
  Serial.begin(115200);

  rgbLedWrite(LED_PIN, 0, 0, 0);  // keep the light off until Home Assistant sets a state
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  zbLight.onLightChangeRgb(applyLightState);
  zbLight.onIdentify(identify);
  zbLight.setManufacturerAndModel("esp32h2-disco", "ZBColorLight");

  Serial.println("Adding Zigbee color light endpoint");
  Zigbee.addEndpoint(&zbLight);

  Serial.println("Starting Zigbee...");
  if (!Zigbee.begin()) {
    Serial.println("Zigbee failed to start, rebooting...");
    delay(1000);
    ESP.restart();
  }

  Serial.print("Connecting to Zigbee network");
  while (!Zigbee.connected()) {
    Serial.print(".");
    delay(100);
  }
  Serial.println(" connected.");
}

void loop() {
  handleFactoryResetButton();
  delay(50);
}
