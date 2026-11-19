#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <esp_idf_version.h>

#define VPIN 8 // Adjust if using a different built-in LED or pin

//--------------------------------------------------
// Matching Packet Structure
//--------------------------------------------------
typedef struct __attribute__((packed))
{
    int node_id;
    int sensor_state;
    int mt_state;
    int packet_type;
    int timeout;
    int sender_node_id;
} ESP_PACKET;

ESP_PACKET rxPacket;



//--------------------------------------------------
// Receive Callback with RSSI Extraction
//--------------------------------------------------
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
{
    // Extract RSSI directly from the metadata info structure

    const uint8_t *mac_addr = mac;

    // Ensure incoming data matches our packet size
    if (len != sizeof(rxPacket)) {
        Serial.println("Received packet size mismatch!");
        return;
    }

    memcpy(&rxPacket, incomingData, sizeof(rxPacket));

    // Print sender MAC address
    Serial.printf("MAC: %02X:%02X:%02X:%02X:%02X:%02X | ", 
                  mac_addr[0], mac_addr[1], mac_addr[2], mac_addr[3], mac_addr[4], mac_addr[5]);
    
    // Print Packet Details
    Serial.print("Sender Node ID: ");
    Serial.print(rxPacket.sender_node_id);
    Serial.print(" ____ Sensor State: ");
    Serial.print(rxPacket.sensor_state);
    Serial.print(" ____ Node ID: ");
    Serial.println(rxPacket.node_id);
    Serial.print("Random: ");
    Serial.println(rxPacket.timeout);

    // Example action based on sensor state
    if (rxPacket.sensor_state == 1) {
        digitalWrite(VPIN, LOW);  // High water state action
    } else if (rxPacket.sensor_state == 0) {
        digitalWrite(VPIN, HIGH); // Low water state action
    }
}

void setup()
{
    Serial.begin(115200);
    pinMode(VPIN, OUTPUT);
    digitalWrite(VPIN, HIGH);

    // Initialize Wi-Fi in Station mode on channel 1 (matching sender)
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.channel(1);
    WiFi.setTxPower(WIFI_POWER_19_5dBm);

    // Set 802.11b and Long Range protocol to match sender
    esp_err_t err = esp_wifi_set_protocol(
        WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_LR);
    if (err != ESP_OK)
    {
        Serial.printf("Failed to set Wi-Fi protocol: %s\n", esp_err_to_name(err));
        return;
    }

    // Initialize ESP-NOW
    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW Init Failed");
        return;
    }

    // Configure Long-Range ESP-NOW PHY rate
    err = esp_wifi_config_espnow_rate(WIFI_IF_STA, WIFI_PHY_RATE_1M_L);
    if (err != ESP_OK)
    {
        Serial.printf("Failed to set ESP-NOW rate: %s\n", esp_err_to_name(err));
        return;
    }

    // Register the modern receive callback function
    esp_now_register_recv_cb(OnDataRecv);
    
    Serial.println("ESP32-C3 Long-Range Receiver Initialized.");
}

void loop()
{
    // Receiver loop can remain lean; tasks are handled asynchronously via the callback.
    delay(1000);
}