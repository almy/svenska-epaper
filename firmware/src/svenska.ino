// The Arduino build discovers libraries in the sketch and compiles the C++ implementation separately.
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <WiFi.h>
#include <Wire.h>

void runTrainer();

void setup() {
    runTrainer();
}

void loop() {
    delay(1000);
}
