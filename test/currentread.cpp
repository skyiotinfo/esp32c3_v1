#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>

// Create an instance of the INA219 sensor
Adafruit_INA219 ina219;

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    delay(10);
  }

  Serial.println("Initializing INA219 current sensor...");

  // Initialize I2C (ESP32 defaults: SDA = 21, SCL = 22)
  Wire.begin(21, 22);

  // Initialize the INA219. Default address is 0x40.
  if (!ina219.begin()) {
    Serial.println("Failed to find INA219 chip. Check wiring!");
    while (1) {
      delay(10);
    }
  }

  // Optional: You can calibrate the sensor for a specific current/voltage range.
  // By default, Adafruit's library initializes it to 32V and 2A (or 1A depending on version).
  // ina219.setCalibration_32V_2A(); 

  Serial.println("INA219 initialized successfully!");
}

void loop() {
  float shuntvoltage = 0;
  float busvoltage = 0;
  float current_mA = 0;
  float loadvoltage = 0;
  float power_mW = 0;

  // Read measurements from the sensor
  shuntvoltage = ina219.getShuntVoltage_mV();
  busvoltage = ina219.getBusVoltage_V();
  current_mA = ina219.getCurrent_mA();
  power_mW = ina219.getPower_mW();
  loadvoltage = busvoltage + (shuntvoltage / 1000.0);

  // Print readings to the Serial Monitor
  Serial.print("Bus Voltage:   "); Serial.print(busvoltage); Serial.println(" V");
  Serial.print("Shunt Voltage: "); Serial.print(shuntvoltage); Serial.println(" mV");
  Serial.print("Load Voltage:  "); Serial.print(loadvoltage); Serial.println(" V");
  Serial.print("Current:       "); Serial.print(current_mA); Serial.println(" mA");
  Serial.print("Power:         "); Serial.print(power_mW); Serial.println(" mW");
  Serial.println("");

  delay(1000); // Wait 1 second between readings
}