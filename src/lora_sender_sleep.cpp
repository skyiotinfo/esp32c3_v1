#include <SPI.h>
#include <LoRa.h>
#include "driver/gpio.h"
#include "esp_sleep.h"
#include <WiFi.h>
// ---------- LoRa module wiring (ESP32-C3 Mini) ----------
// SCK  -> GPIO 2
// MISO -> GPIO 3
// MOSI -> GPIO 4
// NSS  -> GPIO 5
// RST  -> GPIO 6
// DIO0 -> GPIO 10 (not needed for sending, kept for the library)
#define SCK_PIN  2
#define MISO_PIN 3
#define MOSI_PIN 4
#define ss   5
#define rst  6
#define dio0 10

#define networkid "2014"
#define deviceid  "01"

// ---------- Sensor / LED pins ----------
// Deep-sleep wake-up on the ESP32-C3 only works on GPIO 0..5,
// so both sensors MUST stay on pins in that range.
const int hsen = 0;    // High-level sensor (was D1)
const int lsen = 1;    // Low-level sensor  (was D2)
const int spin = 7;    // Status LED (connect an external LED if needed)

// Stay awake this long after the last state change, then deep sleep
#define ACTIVE_TIME_MS (2UL * 60UL * 1000UL)   // 5 minutes

// These survive deep sleep
RTC_DATA_ATTR int vstate1 = 2;
RTC_DATA_ATTR int vstate2 = 2;
RTC_DATA_ATTR int counter = 1;

int temp_count1 = 0;
int temp_count2 = 0;
int temp_count3 = 0;

unsigned long activeStart = 0;
int lastH = 1, lastL = 1;
int lastVstate1 = 2;

void goToSleep()
{
  Serial.println("Going to deep sleep...");
  Serial.flush();

  LoRa.sleep();           // put the radio in sleep mode
  digitalWrite(spin, LOW);

  int h = digitalRead(hsen);
  int l = digitalRead(lsen);

  // Keep the pull-ups on while sleeping
  // (ESP32-C3 has no RTC IO; it uses normal GPIO + hold)
  gpio_pullup_en((gpio_num_t)hsen);
  gpio_pulldown_dis((gpio_num_t)hsen);
  gpio_hold_en((gpio_num_t)hsen);

  gpio_pullup_en((gpio_num_t)lsen);
  gpio_pulldown_dis((gpio_num_t)lsen);
  gpio_hold_en((gpio_num_t)lsen);

  gpio_deep_sleep_hold_en();

  // Wake when a sensor goes to the OPPOSITE level of what it is now
  // (any change of state, wet->dry or dry->wet)
  esp_deep_sleep_enable_gpio_wakeup(1ULL << hsen,
      h ? ESP_GPIO_WAKEUP_GPIO_LOW : ESP_GPIO_WAKEUP_GPIO_HIGH);
  esp_deep_sleep_enable_gpio_wakeup(1ULL << lsen,
      l ? ESP_GPIO_WAKEUP_GPIO_LOW : ESP_GPIO_WAKEUP_GPIO_HIGH);

  esp_deep_sleep_start();
}

void setup()
{
  WiFi.mode(WIFI_OFF);   // Wi-Fi off
  btStop(); 
  Serial.begin(115200);
  delay(500);

  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  if (cause == ESP_SLEEP_WAKEUP_GPIO) {
    Serial.println("Woke up: sensor state changed");
  } else {
    Serial.println("Power-on / reset");
  }

  // Release the held pins so they can be used as normal inputs again
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)hsen);
  gpio_hold_dis((gpio_num_t)lsen);

  pinMode(hsen, INPUT_PULLUP);
  pinMode(lsen, INPUT_PULLUP);
  pinMode(spin, OUTPUT);

  Serial.println("LoRa Sender");

  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, ss);
  LoRa.setPins(ss, rst, dio0);

  while (!LoRa.begin(433920000))   // 433 MHz - Asia
  {
    Serial.println(".");
    delay(500);
  }

  // Settings must be applied AFTER LoRa.begin(), otherwise begin() resets them.
 // LoRa.setSyncWord(0xA2);
  LoRa.setTxPower(20);
  //LoRa.setSpreadingFactor(12);
  //LoRa.setSignalBandwidth(62.5E3);

  Serial.println("LoRa Initializing OK!");

  lastH = digitalRead(hsen);
  lastL = digitalRead(lsen);
  lastVstate1 = vstate1;
  activeStart = millis();          // start the 5 minute active window
}

void send_data()
{
  for (int i = 0; i <= 20; i++) {
    LoRa.beginPacket();
    LoRa.print(networkid);
    LoRa.print(deviceid);
    LoRa.print(vstate1);
    LoRa.print(vstate2);
    LoRa.endPacket();

    Serial.print(".");
    Serial.print(networkid);
    Serial.print(deviceid);
    Serial.print(vstate1);
    Serial.print(vstate2);

    delay(200);
  }
  Serial.println("");
}

void loop()
{
  Serial.print("Sending packet: ");
  Serial.println(counter);

  int h = digitalRead(hsen);
  int l = digitalRead(lsen);
  bool highWet = (h == 0);
  bool lowWet  = (l == 0);

  // Any raw change restarts the 5 minute active window
  if (h != lastH || l != lastL) {
    lastH = h;
    lastL = l;
    activeStart = millis();
    Serial.println("Sensor change - active window restarted");
  }

  if (highWet) {
    temp_count1++;
    Serial.println("Water High...");
    Serial.println(temp_count1);
    if (temp_count1 >= 3) {
      vstate1 = 0;
      vstate2 = 0;
      temp_count1 = 0;
      Serial.println("High....");
    }
  } else {
    temp_count1 = 0;
  }

  if (lowWet) {
    temp_count2++;
    Serial.println("Water Low...");
    Serial.println(temp_count2);
    if (temp_count2 >= 3) {
      Serial.println("Low...");
      vstate1 = 1;
      vstate2 = 1;
      temp_count2 = 0;
    }
  } else {
    temp_count2 = 0;
  }

  //=======================

  if (!lowWet && !highWet) {
    temp_count3++;
    Serial.println("temp count");
    Serial.println(temp_count3);
    if (temp_count3 >= 10) {
      Serial.println("Normal......");
      vstate1 = 2;
      vstate2 = 2;
      temp_count3 = 0;
    }
  } else {
    temp_count3 = 0;
  }

  // A confirmed state change also restarts the active window,
  // so the receiver always gets enough packets of the new state
  if (vstate1 != lastVstate1) {
    lastVstate1 = vstate1;
    activeStart = millis();
    Serial.println("State changed - active window restarted");
  }

  counter++;
  if (counter >= 200) {
    counter = 1;
  }

  send_data();
  digitalWrite(spin, HIGH);
  delay(500);
  digitalWrite(spin, LOW);
  delay(2000);

  // 5 minutes without any change -> deep sleep
  if (millis() - activeStart >= ACTIVE_TIME_MS) {
    goToSleep();
  }
}
