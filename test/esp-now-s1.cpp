#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>

// REPLACE WITH YOUR RECEIVING ESP32's MAC ADDRESS
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// Define a data structure for your payload (keep it small for long range: < 250 bytes)
typedef struct struct_message {
    char a[32];
    int b;
    float c;
} struct_message;

struct_message myData;

// Callback when data is sent
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.print("\r\nLast Packet Send Status:\t");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
}

void setup() {
  Serial.begin(115200);

  // 1. Set Wi-Fi to Station mode and disconnect from any AP
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  // 2. FORCE 802.11b PROTOCOL (CRITICAL FOR LONG RANGE)
  // This locks the transceiver to slow, robust DSSS/CCK modulation (1-2 Mbps)
  if (esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B) != ESP_OK) {
    Serial.println("Failed to set 802.11b protocol!");
  }

  // 3. FORCE 20 MHz BANDWIDTH
  // Prevents wide-channel noise and increases power spectral density
  if (esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW_HT20) != ESP_OK) {
    Serial.println("Failed to set 20MHz bandwidth!");
  }

  // 4. SET MAXIMUM TRANSMIT POWER (20 dBm = 80 units of 0.25 dBm)
  if (esp_wifi_set_max_tx_power(80) != ESP_OK) {
    Serial.println("Failed to set max TX power!");
  }

  // Print current settings to verify
  Serial.println("ESP32-C3 Long-Range Mode Initialized.");
  Serial.print("Channel: "); Serial.println(WiFi.channel());

  // 5. Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Register peer
  esp_now_peer_info_t peerInfo;
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK){
    Serial.println("Failed to add peer");
    return;
  }
  
  // Register send callback
  esp_now_register_send_cb(OnDataSent);
}

void loop() {
  // Set values to send
  strcpy(myData.a, "Hello Long Range!");
  myData.b = random(1, 20);
  myData.c = 1.2;

  // Send message via ESP-NOW
  esp_err_t result = esp_now_send(broadcastAddress, (uint8_t *) &myData, sizeof(myData));
   
  if (result == ESP_OK) {
    Serial.println("Sent successfully");
  } else {
    Serial.println("Error sending the data");
  }
  
  delay(5000); // Send every 5 seconds
}