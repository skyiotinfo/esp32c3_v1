#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>

// Define the broadcast MAC address
uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void printBroadcastLog();

// Structure to send data
typedef struct struct_message {
  int id;
  int counter;
  char message[32];
} struct_message;

struct_message myData;
esp_now_peer_info_t peerInfo;

// Callback when data is sent
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  // Note: Broadcast status will usually report "Delivery Fail" because 
  // broadcast frames do not send an ACK (acknowledgment) back from receivers.
  Serial.print("Broadcast status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Sent (No ACK expected)");
}

void setup() {
  Serial.begin(115200);
  while (!Serial);
  delay(1000);

  // Set device as a Wi-Fi Station and explicitly set a channel (e.g., channel 1)
  WiFi.mode(WIFI_STA);
  WiFi.channel(1); 

  // Initialize ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Register send callback
  esp_now_register_send_cb(OnDataSent);

  // Register broadcast peer
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 1;  // Must match the receiver's channel
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add broadcast peer");
    return;
  }
  
  Serial.println("ESP32-C3 ESP-NOW Broadcaster Ready");
}

void loop() {
  myData.id = 1;
  myData.counter++;
  strcpy(myData.message, "Hello Broadcast!");

  // Send message to the broadcast address
  esp_err_t result = esp_now_send(broadcastAddress, (uint8_t *) &myData, sizeof(myData));

  if (result == ESP_OK) {
    printBroadcastLog();
  } else {
    Serial.println("Error broadcasting data");
  }

  delay(3000);
}

void printBroadcastLog() {
  Serial.print("Broadcasted packet #");
  Serial.println(myData.counter);
}