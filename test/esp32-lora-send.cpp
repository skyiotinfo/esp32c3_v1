#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>

namespace {
constexpr int LORA_SCK_PIN = 4;
constexpr int LORA_MISO_PIN = 5;
constexpr int LORA_MOSI_PIN = 6;
constexpr int LORA_CS_PIN = 7;
constexpr int LORA_RST_PIN = 10;
constexpr int LORA_DIO0_PIN = 3;

constexpr long LORA_FREQUENCY_HZ = 433E6;
constexpr unsigned long SEND_INTERVAL_MS = 2UL * 60UL * 1000UL;
constexpr char LORA_PACKET[] = "LORA-SKY-01";

bool radioReady = false;
unsigned long lastSendMs = 0;

void sendFixedPacket() {
  if (LoRa.beginPacket() == 0) {
    Serial.println(F("[LORA] Could not start packet"));
    return;
  }

  LoRa.print(LORA_PACKET);
  if (LoRa.endPacket() == 0) {
    Serial.println(F("[LORA] Packet transmission failed"));
    return;
  }

  Serial.printf("[LORA] Sent: %s\n", LORA_PACKET);
}
}

void setup() {
  Serial.begin(115200);
  delay(200);

  SPI.begin(LORA_SCK_PIN, LORA_MISO_PIN, LORA_MOSI_PIN, LORA_CS_PIN);
  LoRa.setPins(LORA_CS_PIN, LORA_RST_PIN, LORA_DIO0_PIN);

  if (!LoRa.begin(LORA_FREQUENCY_HZ)) {
    Serial.println(F("[LORA] Radio initialization failed; check wiring and module power"));
    return;
  }

  radioReady = true;
  Serial.println(F("[LORA] Ready at 433 MHz"));
  sendFixedPacket();
  lastSendMs = millis();
}

void loop() {
  if (!radioReady) {
    delay(1000);
    return;
  }

  const unsigned long now = millis();
  if (now - lastSendMs >= SEND_INTERVAL_MS) {
    lastSendMs = now;
    sendFixedPacket();
  }
}