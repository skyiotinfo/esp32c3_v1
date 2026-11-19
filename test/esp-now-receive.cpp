#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_idf_version.h>
#include <esp_wifi.h>

typedef struct __attribute__((packed))
{
    int node_id;
    int sensor_state;
    int mt_state;
    int packet_type;
    int timeout;
    int sender_node_id; // <-- ADDED: To track who sent the current transmission over the air
} struct_message;

struct_message myData;

#if ESP_IDF_VERSION_MAJOR < 5
uint8_t lastRssiSource[ESP_NOW_ETH_ALEN];
int8_t lastPacketRssi = 0;
bool hasLastPacketRssi = false;

void OnPromiscuousPacket(void *buffer, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT || buffer == nullptr) return;

  const wifi_promiscuous_pkt_t *packet =
      static_cast<const wifi_promiscuous_pkt_t *>(buffer);
  const uint8_t *frame = packet->payload;

  // ESP-NOW action frame: 24-byte MAC header, vendor category, then Espressif OUI.
  if (packet->rx_ctrl.sig_len < 28 ||
      (frame[0] & 0xFC) != 0xD0 ||
      frame[24] != 127 ||
      frame[25] != 0x18 ||
      frame[26] != 0xFE ||
      frame[27] != 0x34) {
    return;
  }

  memcpy(lastRssiSource, frame + 10, ESP_NOW_ETH_ALEN);
  lastPacketRssi = packet->rx_ctrl.rssi;
  hasLastPacketRssi = true;
}
#endif

void handleReceivedPacket(const uint8_t *sourceAddress, const uint8_t *incomingData,
                          int len, bool hasRssi, int8_t rssi) {
  if (sourceAddress == nullptr || incomingData == nullptr) {
    Serial.println(F("Invalid ESP-NOW receive data"));
    return;
  }

  if (len != sizeof(myData)) {
    Serial.printf("Unexpected ESP-NOW packet size: %d bytes\n", len);
    return;
  }

  memcpy(&myData, incomingData, sizeof(myData));

  Serial.println(F("----------------------------------"));
  Serial.print(F("Received from MAC: "));
  for (int i = 0; i < ESP_NOW_ETH_ALEN; ++i) {
    if (sourceAddress[i] < 0x10) Serial.print('0');
    Serial.print(sourceAddress[i], HEX);
    if (i < ESP_NOW_ETH_ALEN - 1) Serial.print(':');
  }
  Serial.println();
  Serial.printf("Node ID: %d\n", myData.node_id);
  Serial.printf("Sensor state: %d\n", myData.sensor_state);
  Serial.printf("MT state: %d\n", myData.mt_state);
  Serial.printf("Packet type: %d\n", myData.packet_type);
  Serial.printf("Timeout: %d\n", myData.timeout);
  Serial.printf("Sender node ID: %d\n", myData.sender_node_id);

  if (hasRssi) {
    Serial.printf("RSSI (Signal Strength): %d dBm\n", rssi);
  } else {
    Serial.println(F("RSSI (Signal Strength): unavailable"));
  }
}

#if ESP_IDF_VERSION_MAJOR >= 5
void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  if (info == nullptr) {
    Serial.println(F("Invalid ESP-NOW receive metadata"));
    return;
  }

  const bool hasRssi = info->rx_ctrl != nullptr;
  const int8_t rssi = hasRssi ? info->rx_ctrl->rssi : 0;
  handleReceivedPacket(info->src_addr, incomingData, len, hasRssi, rssi);
}
#else
void OnDataRecv(const uint8_t *sourceAddress, const uint8_t *incomingData, int len) {
  const bool hasRssi = sourceAddress != nullptr && hasLastPacketRssi &&
                       memcmp(lastRssiSource, sourceAddress, ESP_NOW_ETH_ALEN) == 0;
  handleReceivedPacket(sourceAddress, incomingData, len, hasRssi, lastPacketRssi);
  hasLastPacketRssi = false;
}
#endif

void setup() {
  Serial.begin(115200);
  delay(1000);

  WiFi.mode(WIFI_STA);
  WiFi.channel(1);
  esp_wifi_set_max_tx_power(80);

#if ESP_IDF_VERSION_MAJOR < 5
  wifi_promiscuous_filter_t filter = {};
  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;

  if (esp_wifi_set_promiscuous_filter(&filter) != ESP_OK ||
      esp_wifi_set_promiscuous_rx_cb(OnPromiscuousPacket) != ESP_OK ||
      esp_wifi_set_promiscuous(true) != ESP_OK) {
    Serial.println(F("Failed to enable Wi-Fi promiscuous RSSI capture"));
    return;
  }
#endif

  if (esp_now_init() != ESP_OK) {
    Serial.println(F("Error initializing ESP-NOW"));
    return;
  }

  if (esp_now_register_recv_cb(OnDataRecv) != ESP_OK) {
    Serial.println(F("Failed to register ESP-NOW receive callback"));
    return;
  }

  Serial.println(F("ESP32-C3 ESP-NOW receiver listening on channel 1"));
}

void loop() {
  delay(1000);
}
