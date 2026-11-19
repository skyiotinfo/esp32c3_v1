#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>


int mydevice_id = 1;
#define VPIN 8
#define hsen 0
#define lsen 1
int water_state = 2;
int temp_count1 = 0;
int temp_count2 = 0;
int temp_count3 = 0;
 
//--------------------------------------------------
// Packet Structure
//--------------------------------------------------
 
typedef struct __attribute__((packed))
{
    int node_id;
    int sensor_state;
    int mt_state;
    int packet_type;
    int timeout;
    int sender_node_id; // <-- ADDED: To track who sent the current transmission over the air
} ESP_PACKET;
 
//--------------------------------------------------
// Configuration
//--------------------------------------------------
 
ESP_PACKET txPacket;
ESP_PACKET rxPacket;
ESP_PACKET myPacket;
uint8_t broadcastAddress[] = {0xff,0xff,0xff,0xff,0xff,0xff};

void sensor_read(){
  if(digitalRead(hsen)==0 && digitalRead(lsen)==1){
    temp_count1=temp_count1+1;
    if(temp_count1>=5){
        water_state=1; //high
        myPacket.sensor_state=1;
        temp_count1=0;
    }
  }
  else if(digitalRead(hsen)==1 && digitalRead(lsen)==0){
    temp_count2=temp_count2+1;
    if(temp_count2>=5){
        water_state=0; //low
        myPacket.sensor_state=0;
        temp_count2=0;
    }
  }
  else if(digitalRead(hsen)==1 && digitalRead(lsen)==1){
    temp_count3=temp_count3+1;
    if(temp_count3>=2){
        water_state=2; //middle
        myPacket.sensor_state=2;
        temp_count3=0;
    }
  }
}
 
void config_device()
{
    myPacket.node_id = mydevice_id;        // Let's assume this is Node 1
    myPacket.sensor_state = 2;
    myPacket.mt_state = 0;
    myPacket.packet_type = 0;
    myPacket.timeout = 10;
    myPacket.sender_node_id = mydevice_id;
 
    txPacket.node_id = 0;
    txPacket.sensor_state = 2;
    txPacket.mt_state = 0;
    txPacket.packet_type = 0;
    txPacket.timeout = 0;
    txPacket.sender_node_id = 0;
}
 
void sendmyPacket()
{
    myPacket.sender_node_id = mydevice_id;
    esp_now_send(broadcastAddress, (uint8_t *)&myPacket, sizeof(myPacket));
    Serial.println("Packet Sent to Broadcast Address");
    Serial.print("Sender Device ID: ");
    Serial.print(myPacket.sender_node_id);
    Serial.print(" ____ ");
    Serial.print("Sensor State: ");
    Serial.print(myPacket.sensor_state);
    Serial.print(" ____ ");
    Serial.print("Node ID: ");
    Serial.print(myPacket.node_id);
    Serial.print("Random: ");
    Serial.println(myPacket.timeout);
}
 
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
{
    memcpy(&rxPacket, incomingData, sizeof(rxPacket));
 
    Serial.println();
}
 
void setup()
{
    Serial.begin(115200);
    pinMode(VPIN, OUTPUT);
    pinMode(hsen, INPUT_PULLUP);
    pinMode(lsen, INPUT_PULLUP);
    digitalWrite(VPIN, HIGH);

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.channel(1);
    WiFi.setTxPower(WIFI_POWER_19_5dBm);

    esp_err_t err = esp_wifi_set_protocol(
        WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_LR);
    if (err != ESP_OK)
    {
        Serial.printf("Failed to set Wi-Fi protocol: %s\n", esp_err_to_name(err));
        return;
    }

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW Init Failed");
        return;
    }

    err = esp_wifi_config_espnow_rate(WIFI_IF_STA, WIFI_PHY_RATE_1M_L);
    if (err != ESP_OK)
    {
        Serial.printf("Failed to set ESP-NOW rate: %s\n", esp_err_to_name(err));
        return;
    }

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW Init Failed");
        return;
    }

    esp_now_register_recv_cb(OnDataRecv);

    esp_now_peer_info_t peerInfo;
    memset(&peerInfo, 0, sizeof(peerInfo));
    memcpy(peerInfo.peer_addr, broadcastAddress, sizeof(broadcastAddress));
    peerInfo.channel = 1;
    peerInfo.encrypt = false;

    if (esp_now_add_peer(&peerInfo) != ESP_OK)
    {
        Serial.println("Failed to add broadcast peer");
        return;
    }

    config_device();
}
 
void loop()
{
    static unsigned long lastSendTime = 0;
    unsigned long currentMillis = millis();
 
    if (currentMillis - lastSendTime >= 200)
    {
        lastSendTime = currentMillis;
        myPacket.timeout = myPacket.timeout + 1;
        sensor_read();
        sendmyPacket();
        if (myPacket.timeout >= 99)
        {
            myPacket.timeout = 0;
        }
    }
 
    delay(250);
}