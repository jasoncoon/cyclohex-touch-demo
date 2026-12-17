// Remembers the pattern and brightness across power cycles, in flash emulating EEPROM (FlashStorage_SAMD).
// Power-up shows the last pattern and brightness picked with the buttons.
//
// Button picks are saved once no button has been pressed for SETTINGS_SAVE_DELAY_MS, and only if
// they differ from what is already saved, so clicking through several steps costs one flash write.
//
// Each save erases and rewrites one flash row (EEPROM_EMULATION_SIZE is set to 64 bytes in the .ino).
// The SAMD21's flash is rated for at least 25,000 erase cycles, so no wear leveling is needed.
//
// Included by the .ino after `brightness`, `patterns` and `currentPatternIndex` are declared.

#pragma once

#ifndef SETTINGS_SAVE_DELAY_MS
  #define SETTINGS_SAVE_DELAY_MS 3000
#endif

// change when the layout of Settings changes, so old saved values are ignored instead of misread
const uint8_t settingsVersion = 1;

struct Settings {
  uint8_t version;
  uint8_t pattern;
  uint8_t brightness;
};

const int settingsAddress = 0;

Settings savedSettings;

bool settingsSavePending = false;
uint32_t settingsChangedMillis = 0;

Settings currentSettings() {
  return Settings { settingsVersion, currentPatternIndex, brightness };
}

void saveSettings(const Settings& settings) {
  if (settings.version == savedSettings.version &&
      settings.pattern == savedSettings.pattern &&
      settings.brightness == savedSettings.brightness) return;

  EEPROM.put(settingsAddress, settings);  // writes to flash right away (commit ASAP is on by default)
  savedSettings = settings;

  Serial.print("saved pattern: ");
  Serial.print(settings.pattern);
  Serial.print(", brightness: ");
  Serial.println(settings.brightness);
}

// sets currentPatternIndex and brightness; call before FastLED.setBrightness in setup
void loadSettings() {
  EEPROM.get(settingsAddress, savedSettings);

  // erased flash, or saved by a firmware with a different layout
  bool valid = savedSettings.version == settingsVersion;

  // a pattern that doesn't exist in this firmware
  currentPatternIndex = (valid && savedSettings.pattern < patternCount) ? savedSettings.pattern : 0;

  if (valid && savedSettings.brightness > 0) brightness = savedSettings.brightness;

  Serial.print("pattern: ");
  Serial.print(currentPatternIndex);
  Serial.print(", brightness: ");
  Serial.println(brightness);
}

// call when a setting is changed by hand; it is saved after SETTINGS_SAVE_DELAY_MS without changes
void settingsChanged() {
  settingsSavePending = true;
  settingsChangedMillis = millis();
}

void handleSettings() {
  if (settingsSavePending && millis() - settingsChangedMillis >= SETTINGS_SAVE_DELAY_MS) {
    settingsSavePending = false;
    saveSettings(currentSettings());
  }
}
