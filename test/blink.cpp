#include <Arduino.h>

const int PIN_GPIO_0 = 0;
const int PIN_GPIO_1 = 1;

// Variable to hold the assigned combination state
String assignedState = "";

void setup() {
  Serial.begin(115200);
  pinMode(8, OUTPUT);
  delay(2000);
  
  // Configure pins as inputs. 
  // Use INPUT_PULLUP if your buttons/switches pull to GND, 
  // or INPUT if you have external pull resistors.
  pinMode(PIN_GPIO_0, INPUT_PULLUP);
  pinMode(PIN_GPIO_1, INPUT_PULLUP);
}

void loop() {
  // Read current states of GPIO 0 and GPIO 1
  int hpin = digitalRead(PIN_GPIO_0);
  int lpin = digitalRead(PIN_GPIO_1);

  // Assign to the variable based on the 3 distinct combinations
  if (hpin == LOW && lpin == LOW) {
    assignedState = "00";  // Full
  } 
  else if (hpin == HIGH && lpin == HIGH) {
    assignedState = "11";  // LOW
  } 
  else if (hpin == HIGH && lpin == LOW) {
    assignedState = "22";  // MIDDLE
  }
  else {
    assignedState = "99";  // This should not happen with proper wiring
  }


  // Debug output to monitor values
  Serial.print("GPIO 0: ");
  Serial.print(hpin);
  Serial.print(" | GPIO 1: ");
  Serial.print(lpin);
  Serial.print(" | Assigned Variable: ");
  Serial.println(assignedState);

  delay(1000); // Adjust polling interval as needed
  digitalWrite(8, !digitalRead(8)); // Toggle GPIO 8 for visual feedback (if connected to an LED)
}