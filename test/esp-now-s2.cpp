#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>


int mydevice_id = 1;
#define VPIN 8
#define hsen 0
#define lsen 1
int water_state = 0;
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
    if(temp_count1>=3){
        water_state=1; //high
        myPacket.sensor_state=1;
        temp_count1=0;
    }
  }
  else if(digitalRead(hsen)==1 && digitalRead(lsen)==0){
    temp_count2=temp_count2+1;
    if(temp_count2>=3){
        water_state=0; //low
        myPacket.sensor_state=0;
        temp_count2=0;
    }
  }
  else if(digitalRead(hsen)==1 && digitalRead(lsen)==1){
    temp_count3=temp_count3+1;
    if(temp_count3>=3){
        water_state=2; //middle
        myPacket.sensor_state=2;
        temp_count3=0;
    }
  }
}
 
void config_device()
{
    myPacket.node_id = mydevice_id;        // Let's assume this is Node 1
    myPacket.sensor_state = 0;
    myPacket.mt_state = 0;
    myPacket.packet_type = 0;
    myPacket.timeout = 10;
    myPacket.sender_node_id = mydevice_id;
 
    txPacket.node_id = 0;
    txPacket.sensor_state = 0;
    txPacket.mt_state = 0;
    txPacket.packet_type = 0;
    txPacket.timeout = 0;
    txPacket.sender_node_id = 0;
}
 
void sendPacket()
{
    txPacket.sender_node_id = myPacket.node_id; // Stamp package with our ID before sending
    esp_now_send(broadcastAddress, (uint8_t *)&txPacket, sizeof(txPacket));
    Serial.println("Request Forwarded to Next Node..");
}
 
void sendResponse()
{
    txPacket.sender_node_id = myPacket.node_id;
    esp_now_send(broadcastAddress, (uint8_t *)&txPacket, sizeof(txPacket));
    Serial.println("Response Forwarded to Previous Node..");
}
 
void sendmyPacket()
{
    myPacket.sender_node_id = mydevice_id;
    esp_now_send(broadcastAddress, (uint8_t *)&myPacket, sizeof(myPacket));
}
 
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
{
    memcpy(&rxPacket, incomingData, sizeof(rxPacket));

    // 1. LOOP PREVENTION: Ignore any packet sent by this exact node itself
    if (rxPacket.sender_node_id == myPacket.node_id) {
        return; 
    }

    Serial.print("Sender Device ID:");
    Serial.print(rxPacket.sender_node_id);
    Serial.print(" ____ ");
    Serial.print("Request State:");
    Serial.print(rxPacket.sensor_state);
    Serial.print(" ____ ");
    Serial.print("Requested Node:");
    Serial.println(rxPacket.node_id);
 
    // 2. Handling Requests (packet_type == 1)
    if (rxPacket.packet_type == 1)
    {
        // If this request is meant specifically for this node
        if (rxPacket.node_id == myPacket.node_id)
        {
            Serial.println("Processing ...");
            myPacket.sensor_state = rxPacket.sensor_state;
            myPacket.mt_state = rxPacket.mt_state;
            if (rxPacket.sensor_state == 1)
            {
                digitalWrite(VPIN, LOW);
            }
            else
            {
                digitalWrite(VPIN, HIGH);
            }
            return;
        }
        else
        {
            // Otherwise, if it's meant for another node down the line, forward it
            Serial.println("Request Received. Forwarding Request to Next Node.");
            txPacket.sensor_state = rxPacket.sensor_state;
            txPacket.node_id = rxPacket.node_id;
            txPacket.packet_type = rxPacket.packet_type;
            txPacket.timeout = rxPacket.timeout;
            txPacket.mt_state = rxPacket.mt_state;
            txPacket.sender_node_id = rxPacket.sender_node_id;
            sendPacket();
            return;
        }
    }
 
    // 3. Handling Responses (packet_type == 0)
    if (rxPacket.packet_type == 0)
    {
        Serial.println("Response Received. Forwarding Response to Previous Node.");
        
        txPacket.sender_node_id = rxPacket.sender_node_id;
        txPacket.sensor_state = rxPacket.sensor_state;
        txPacket.node_id = rxPacket.node_id;
        txPacket.packet_type = rxPacket.packet_type;
        txPacket.timeout = rxPacket.timeout;
        txPacket.mt_state = rxPacket.mt_state;
        
        sendResponse();
        return;
    }
 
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

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW Init Failed");
        return;
    }

    esp_now_register_recv_cb(OnDataRecv);

    esp_now_peer_info_t peerInfo = {};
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
 
    if (currentMillis - lastSendTime >= 2000)
    {
        lastSendTime = currentMillis;
        sensor_read();
        sendmyPacket();
    }
 
    delay(250);
}