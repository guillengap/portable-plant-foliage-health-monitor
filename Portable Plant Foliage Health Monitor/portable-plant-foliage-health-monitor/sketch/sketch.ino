#include <Wire.h>
#include <Arduino_RouterBridge.h>
#include "AS726X.h"
#include <SFE_MicroOLED.h>  // SparkFun Micro OLED Breakout Library

// Configuration for Micro OLED via Qwiic (I2C)
#define PIN_RESET 9
#define DC_JUMPER 1
MicroOLED myOLED(PIN_RESET, DC_JUMPER);

AS726X sensor;

// White reference values measured at 2 cm (Gain 2, IntTime 50, BulbCurrent 1)
const float REF_R = 1655.50; // 610 nm
const float REF_S = 434.85;  // 680 nm (Rojo)
const float REF_T = 105.61;  // 730 nm (Red Edge)
const float REF_U = 62.34;   // 760 nm (NIR 1)
const float REF_V = 75.32;   // 810 nm (NIR 2)
const float REF_W = 51.00;   // 860 nm (NIR 3)

struct AnalysisFoliar {
  float chR, chS, chT, chU, chV, chW;
  float ndvi;
  float ndre;
  float ratioHydric;
  float tempC;
  String shortState;  // For the OLED screen (64x48 px)
  String diagnosis;  // For the Serial Monitor
};

void showMessageOLED(String line1, String line2 = "", String line3 = "", String line4 = "") {
  myOLED.clear(PAGE);     // Clear the previous content
  myOLED.setFontType(0);  // Standard 5x7 pixel font

  myOLED.setCursor(0, 0);
  myOLED.print(line1);

  if (line2 != "") {
    myOLED.setCursor(0, 12);
    myOLED.print(line2);
  }
  if (line3 != "") {
    myOLED.setCursor(0, 24);
    myOLED.print(line3);
  }
  if (line4 != "") {
    myOLED.setCursor(0, 36);
    myOLED.print(line4);
  }

  myOLED.display();  // Update the screen
}

void setup() {
  Wire.begin();
  Serial.begin(115200);

  // 1. Initialize Micro OLED display
  myOLED.begin();
  myOLED.clear(ALL);  // Delete the initial SparkFun logo from memory
  myOLED.display();
  showMessageOLED("Starting", "Monitor", "Foliar...");

  // 2. Initialize AS7263 sensor
  if (!sensor.begin()) {
    Serial.println("Error: AS7263 sensor not detected.");
    showMessageOLED("ERROR:", "Sensor", "AS7263", "not found");
    while (1);
  }

  sensor.setGain(2);             // 16x Gain
  sensor.setIntegrationTime(200); // ~140 ms
  sensor.setBulbCurrent(1);      // LED a 25 mA

  showMessageOLED("Sistem", "Ready!", "Aim at", "a leaf");
  delay(1000);
}

float calculateNormalizedIndex(float bandA, float bandB) {
  float sum = bandA + bandB;
  if (sum <= 0.001) return 0.0;
  return (bandA - bandB) / sum;
}

AnalysisFoliar analyzeLeaf() {
  AnalysisFoliar res;
  sensor.takeMeasurementsWithBulb();

  // LReading of the 6 bands normalized to reflectance
  res.chR = sensor.getCalibratedR() / REF_R; // 610 nm
  res.chS = sensor.getCalibratedS() / REF_S; // 680 nm (Rojo)
  res.chT = sensor.getCalibratedT() / REF_T; // 730 nm (Red Edge)
  res.chU = sensor.getCalibratedU() / REF_U; // 760 nm (NIR 1)
  res.chV = sensor.getCalibratedV() / REF_V; // 810 nm (NIR 2)
  res.chW = sensor.getCalibratedW() / REF_W; // 860 nm (NIR 3)
  res.tempC = sensor.getTemperature();
 
  // Calculation of multispectral indices
  res.ndvi = calculateNormalizedIndex(res.chV, res.chS); // NIR (810) vs Rojo (680)
  res.ndre = calculateNormalizedIndex(res.chT, res.chS); // Red-Edge (730) vs Rojo (680)
  res.ratioHydric = (res.chT > 0.001) ? (res.chW / res.chT) : 0.0;

  // Calibrated ranking with your actual data (IntegrationTime = 200)
  if (res.ndvi < 0.15) {
    res.shortState = "DRY LEAF";
    res.diagnosis = "DRY LEAF / NECROTIC OR NOT FOLIAGE";
  } 
  else if (res.ndvi >= 0.38 && res.ndre >= 0.40 && res.ratioHydric <= 0.55) {    
    res.shortState = "HEALTHY";
    res.diagnosis = "HEALTHY AND OPTIMAL LEAF";
  } 
  else if (res.ndvi >= 0.15 && res.ndvi < 0.38 && res.ratioHydric <= 0.55) {
    res.shortState = "UNDERFED";
    res.diagnosis = "POSSIBLE NUTRIENT DEFICIENCY (EARLY CHLOROSIS)";
  } 
  else if (res.ratioHydric > 0.48 && res.ndvi >= 0.15) {  
    res.shortState = "DEHYDRATED";
    res.diagnosis = "POSSIBLE WATER STRESS (LACK OF WATER)";
  } 
  else {
    res.shortState = "REVIEW";
    res.diagnosis = "MODERATE STRESS / CHECK";
  }

  return res;
}

String buildPayload(const AnalysisFoliar &s) {
  return String(s.chR, 4) + "," +
         String(s.chS, 4) + "," +
         String(s.chT, 4) + "," +
         String(s.chU, 4) + "," +
         String(s.chV, 4) + "," +
         String(s.chW, 4) + "," +
         String(s.ndvi, 4) + "," +
         String(s.ndre, 4) + "," +
         String(s.ratioHydric, 4) + "," +
         String(s.tempC, 1) + "," +
         s.diagnosis;
}

void loop() {
  if (sensor.getVersion() == SENSORTYPE_AS7263) {
    AnalysisFoliar sample = analyzeLeaf();

    // Short texts for the 4 lines of the Micro OLED (64x48 px)
    String l1 = "NDVI:" + String(sample.ndvi, 2);
    String l2 = "NDRE:" + String(sample.ndre, 2);
    String l3 = "H2O :" + String(sample.ratioHydric, 2);
    String l4 = sample.shortState;

    showMessageOLED(l1, l2, l3, l4);

    // Detailed output by Serial Monitor
    Serial.print("NDVI: "); Serial.print(sample.ndvi, 3);
    Serial.print(" | NDRE: "); Serial.print(sample.ndre, 3);
    Serial.print(" | Ratio H2O: "); Serial.print(sample.ratioHydric, 2);
    Serial.print(" | Temp: "); Serial.print(sample.tempC, 1);
    Serial.print(" C -> "); Serial.println(sample.diagnosis);
    
    String payload = buildPayload(sample);
    Bridge.call("record_reading", payload);
  }

  delay(1500);
}
