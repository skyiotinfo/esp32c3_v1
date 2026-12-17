#include <Arduino.h>
#include <ArduinoJson.h>
#include <string.h>
#include <EEPROM.h>
#include <time.h>
#include <TM1637Display.h>
#include <Wire.h>
#include "RTClib.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>

bool updateConfig();
uint32_t count = 0;
uint32_t node_duraion = 0;

// ─────────────────────────── PIN MAP ────────────────────────
#define MOTOR_PIN      8
#define BUTTON_PIN     0
#define CONFIG_PIN     1
#define OT_SENSOR_PIN  2
#define UT_SENSOR_PIN  3

// ─────────────────────────── DEVICE ─────────────────────────
#define device_id             18
#define device_url            "https://bwhsxmxkicasnwlngasf.supabase.co/rest/v1/nodes?main_device=eq.18"
#define supa_url              "https://bwhsxmxkicasnwlngasf.supabase.co"
#define supa_key              "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6ImJ3aHN4bXhraWNhc253bG5nYXNmIiwicm9sZSI6ImFub24iLCJpYXQiOjE3OTQzMjAyMTgsImV4cCI6MjEwOTg5NjIxOH0.fj-wxqTSujiQY-yO8oy6esjk2XJ0YzFbz4kGglLvmuk"
#define OT_TRIP_COUNT         5
#define TOKEN_REFRESH_BEFORE_S 120
#define DRIFT_THRESHOLD_S      30
#define SYNC_INTERVAL_MS       (1UL * 60 * 60 * 1000)   // 1 hour

// ─────────────────────────── CREDENTIALS / CONFIGURATION ────────
Preferences prefs;

// Supabase REST endpoint (built in setup)
String supabase_device_url;

// ─────────────────────────── HARDWARE OBJECTS ───────────────
RTC_DS1307     rtc;
bool           rtcAvail = false;
bool cloudUpdatePending = false;

// ─────────────────────────── SCHEDULE STRUCT ────────────────

struct maindevice{
  uint8_t dev_id;
  uint8_t device_type;
  long update_time;
  String offline_time;
};

maindevice main_device;

struct devicedata {
  uint8_t node_id;
  uint8_t node_type;
  uint8_t net_type;

  uint8_t s1_state;
  uint8_t s2_state;
  uint8_t s3_state;

  uint8_t rl1_state;
  uint8_t rl2_state;
  uint8_t rl3_state;
	
	uint16_t rl1_duration;
	uint16_t rl2_duration;
	uint16_t rl3_duration;
	
	String sch1;
	String sch2;
	String sch3;
	
	uint16_t sch1_duration;
	uint16_t sch2_duration;
	uint16_t sch3_duration;

  uint8_t syncRequired;
  uint32_t rl1_timeout;
  uint32_t rl2_timeout;
  uint32_t rl3_timeout;
};

devicedata node_data[10];
devicedata local_node_data;
size_t node_dataCount = 0;
bool localNodeDataValid = false;


// ─────────────────────────── AUTH STATE ─────────────────────
String        USER_TOKEN      = "";
bool          login_status    = false;
unsigned long tokenExpiresAt  = 0;   // millis() deadline

struct deviceConfig {
    int deviceID;
    String wifiSSID;
    String wifiPASS;
    String userEmail;
    String userPASS;
    String supabaseURL;
    String supabaseKEY;
    int syncRequired = 0;
};

deviceConfig config;

// ---------------------------------------------------------------

void localdataconfig(){
    local_node_data.node_id = 0;
    local_node_data.node_type = 1;
    local_node_data.net_type = 1;
    local_node_data.s1_state = 0;
    local_node_data.s2_state = 0;
    local_node_data.s3_state = 0;
    local_node_data.rl1_state = 0;
    local_node_data.rl2_state = 0;
    local_node_data.rl3_state = 0;
    local_node_data.rl1_duration = 10;
    local_node_data.rl2_duration = 10;
    local_node_data.rl3_duration = 10;
    local_node_data.sch1 = "11:00";
    local_node_data.sch2 = "11:00";
    local_node_data.sch3 = "11:00";
    local_node_data.sch1_duration = 0;
    local_node_data.sch2_duration = 0;
    local_node_data.sch3_duration = 0;
    local_node_data.syncRequired = 1;

    local_node_data.rl1_timeout = 0;
    local_node_data.rl2_timeout = 0;  
    local_node_data.rl3_timeout = 0;
}

bool saveConfig(const deviceConfig &config) {

    if (!prefs.begin("credentials", false)) {
        return false;
    }
    bool success = true;
    success &= prefs.putInt("device_id", config.deviceID) > 0;
    success &= prefs.putString("wifi_ssid", config.wifiSSID) > 0;
    success &= prefs.putString("wifi_pass", config.wifiPASS) > 0;
    success &= prefs.putString("user_email", config.userEmail) > 0;
    success &= prefs.putString("user_pass", config.userPASS) > 0;
    success &= prefs.putString("sb_url", config.supabaseURL) > 0;
    success &= prefs.putString("sb_key", config.supabaseKEY) > 0;

    prefs.end();

    return success;
}

bool loadConfig(deviceConfig &config) {

    if (!prefs.begin("credentials", true)) {
        return false;
    }

    bool exists = prefs.isKey("wifi_ssid") &&
                  prefs.isKey("wifi_pass");

    if (exists) {
        config.wifiSSID    = prefs.getString("wifi_ssid", "");
        config.wifiPASS    = prefs.getString("wifi_pass", "");
        config.userEmail   = prefs.getString("user_email", "");
        config.userPASS    = prefs.getString("user_pass", "");
        config.supabaseURL = prefs.getString("sb_url", supa_url);
        config.supabaseKEY = prefs.getString("sb_key", supa_key);
        config.deviceID    = prefs.getInt("device_id", 0);
    }

    prefs.end();

    return exists;
}

bool serialReadLine() {
  static char line[128];
  static size_t lineLength = 0;
  static bool lineTooLong = false;

  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());

    if (c == '\r') continue;
    if (c != '\n') {
      if (lineLength < sizeof(line) - 1) {
        line[lineLength++] = c;
      } else {
        lineTooLong = true;
      }
      continue;
    }

    if (lineTooLong) {
      Serial.println(F("JSON input is too long"));
    } else if (lineLength > 0) {
      line[lineLength] = '\0';

      if (strcmp(line, "exit") == 0) {
        Serial.println(F("Exit received; stopping configuration updates."));
        lineLength = 0;
        lineTooLong = false;
        return true;
      } else {
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, line);
        if (error) {
          Serial.print(F("Invalid JSON: "));
          Serial.println(error.c_str());
        } else if (
                  !doc["device_id"].is<const char *>() ||
                  !doc["wifi_id"].is<const char *>() ||
                   !doc["wifi_pass"].is<const char *>() ||
                   !doc["user_id"].is<const char *>() ||
                   !doc["user_pass"].is<const char *>()) {
          Serial.println(F("JSON must contain string fields \"wifi_id\", \"wifi_pass\", \"user_id\", and \"user_pass\""));
        } else {
          config.deviceID = doc["device_id"].as<int>();
          config.wifiSSID = doc["wifi_id"].as<String>();
          config.wifiPASS = doc["wifi_pass"].as<String>();
          config.userEmail = doc["user_id"].as<String>();
          config.userPASS = doc["user_pass"].as<String>();
          config.supabaseURL = supa_url;
          config.supabaseKEY = supa_key;

          if (!saveConfig(config)) {
            Serial.println(F("Failed to save configuration to Preferences"));
          } else {
            Serial.println(F("Configuration updated and saved to Preferences:"));
          }
          Serial.print(F("device_id: "));
          Serial.println(config.deviceID);
          Serial.print(F("wifi_id: "));
          Serial.println(config.wifiSSID);
          Serial.print(F("wifi_pass: "));
          Serial.println(config.wifiPASS);
          Serial.print(F("user_id: "));
          Serial.println(config.userEmail);
          Serial.print(F("user_pass: "));
          Serial.println(config.userPASS);
        }
      }
    }

    lineLength = 0;
    lineTooLong = false;
  }

  return false;
}

void getUsertoken() {
  Serial.println(F("Fetching user token from Supabase..."));
  if (config.userEmail.length() == 0 || config.userPASS.length() == 0) {
    Serial.println(F("User credentials not set. Please configure them first."));
    return;
  }

  HTTPClient http;
  WiFiClientSecure secureClient;
  secureClient.setInsecure(); 
  String url = config.supabaseURL + "/auth/v1/token?grant_type=password";
  http.begin(secureClient, url);
  http.addHeader("apikey", config.supabaseKEY);
  http.addHeader("Content-Type", "application/json");

  String payload = "{\"email\":\"" + config.userEmail + "\",\"password\":\"" + config.userPASS + "\"}";
  int httpResponseCode = http.POST(payload);

  if (httpResponseCode > 0) {
    String response = http.getString();
    Serial.print(F("Token response: "));
    Serial.println(response);

    DynamicJsonDocument doc(1024);
    DeserializationError error = deserializeJson(doc, response);
    if (error) {
      Serial.print(F("Failed to parse JSON: "));
      Serial.println(error.c_str());
      return;
    }

    if (doc.containsKey("access_token")) {
      USER_TOKEN = doc["access_token"].as<String>();
      tokenExpiresAt = millis() + (doc["expires_in"].as<unsigned long>() * 1000);
      login_status = true;
      Serial.println(F("User token obtained successfully."));
    } else {
      Serial.println(F("No access_token found in the response."));
    }
  } else {
    Serial.print(F("Error on POST request: "));
    Serial.println(httpResponseCode);
  }
  http.end();
}

bool checkWifiConnection() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("WiFi not connected. Attempting to reconnect..."));
    WiFi.disconnect();
    WiFi.begin(config.wifiSSID.c_str(), config.wifiPASS.c_str());
    unsigned long startAttemptTime = millis();

    while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 10000) {
      delay(500);
      Serial.print(F("."));
    }

    if (WiFi.status() == WL_CONNECTED) {
      Serial.println(F("\nWiFi reconnected!"));
      getUsertoken();
    } else {
      Serial.println(F("\nFailed to reconnect to WiFi."));
      count=count+10;
    }
  }
  return WiFi.status() == WL_CONNECTED;
}

void storeNode(JsonObjectConst node) {
  if (node_dataCount >= 10) {
    Serial.println(F("Node limit reached; additional nodes ignored."));
    return;
  }

  devicedata &data = node_data[node_dataCount++];
  data.node_id = node["node_id"] | 0;
  data.node_type = node["node_type"] | 0;
  data.net_type = node["net_type"] | 0;
  data.s1_state = node["sensor1_state"] | 0;
  data.s2_state = node["sensor2_state"] | 0;
  data.s3_state = node["sensor3_state"] | 0;
  data.rl1_state = node["control1_state"] | 0;
  data.rl2_state = node["control2_state"] | 0;
  data.rl3_state = node["control3_state"] | 0;
  data.rl1_duration = node["control1_duration"] | 0;
  data.rl2_duration = node["control2_duration"] | 0;
  data.rl3_duration = node["control3_duration"] | 0;
  data.sch1 = node["sch1"] | "";
  data.sch2 = node["sch2"] | "";
  data.sch3 = node["sch3"] | "";
  data.sch1_duration = node["sch1_duration"] | 0;
  data.sch2_duration = node["sch2_duration"] | 0;
  data.sch3_duration = node["sch3_duration"] | 0;

  if(data.node_id == 0){
    local_node_data.node_id = data.node_id;
    local_node_data.node_type = data.node_type;
    local_node_data.net_type = data.net_type;
    local_node_data.s1_state = data.s1_state;
    local_node_data.s2_state = data.s2_state;
    local_node_data.s3_state = data.s3_state;
    local_node_data.rl1_state = data.rl1_state;
    local_node_data.rl2_state = data.rl2_state;
    local_node_data.rl3_state = data.rl3_state;
    local_node_data.sch1 = data.sch1;
    local_node_data.sch2 = data.sch2;
    local_node_data.sch3 = data.sch3;
    local_node_data.rl1_duration = data.rl1_duration;
    local_node_data.rl2_duration = data.rl2_duration;
    local_node_data.rl3_duration = data.rl3_duration;
  }

  localNodeDataValid = true;
}

void printnode_data() {
  Serial.println(F("\nStored nodes"));
  Serial.println(F("ID  |TYPE |NET |S1  S2   S3 | R1  R2  R3 | D1 D2   D3 | SCH1  SCH2  SCH3  |SD1 SD2 SD3"));

  for (size_t i = 0; i < node_dataCount; i++) {
    const devicedata &data = node_data[i];

    Serial.printf("%-3u | %-4u| %-3u| %-3u %-3u %-3u| %-3u %-3u %-3u| %-3u %-3u %-3u| %-5s %-5s %-5s | %-3u %-3u %-3u\n",
                  static_cast<unsigned>(data.node_id),
                  static_cast<unsigned>(data.node_type),
                  static_cast<unsigned>(data.net_type),
                  static_cast<unsigned>(data.s1_state),
                  static_cast<unsigned>(data.s2_state),
                  static_cast<unsigned>(data.s3_state),
                  static_cast<unsigned>(data.rl1_state),
                  static_cast<unsigned>(data.rl2_state),
                  static_cast<unsigned>(data.rl3_state),
                  static_cast<unsigned>(data.rl1_duration),
                  static_cast<unsigned>(data.rl2_duration),
                  static_cast<unsigned>(data.rl3_duration),
                  data.sch1.substring(0, 5).c_str(),
                  data.sch2.substring(0, 5).c_str(),
                  data.sch3.substring(0, 5).c_str(),
                  static_cast<unsigned>(data.sch1_duration),
                  static_cast<unsigned>(data.sch2_duration),
                  static_cast<unsigned>(data.sch3_duration));
  }

  Serial.print(F("Count: "));
  Serial.println(node_dataCount);
  /*
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  time_t now = time(nullptr);
  if (now > 1700000000) {  
  Serial.print(F("Unix timestamp: "));
  Serial.println(static_cast<uint32_t>(now));
  } else {
    Serial.println(F("Failed to get valid time from NTP servers."));
  }

  */
}

void printlocalnode_data() {
  Serial.println(F("\nStored nodes"));
  Serial.println(F("ID  |TYPE |NET |S1  S2   S3 | R1  R2  R3 | D1 D2   D3 | SCH1  SCH2  SCH3  |SD1 SD2 SD3  |SYNC  |TO1 TO2 TO3"));
    const devicedata &data = local_node_data;

    Serial.printf("%-3u | %-4u| %-3u| %-3u %-3u %-3u| %-3u %-3u %-3u| %-3u %-3u %-3u| %-5s %-5s %-5s | %-3u %-3u %-3u | %-3u | %-3u %-3u %-3u\n",
                  static_cast<unsigned>(data.node_id),
                  static_cast<unsigned>(data.node_type),
                  static_cast<unsigned>(data.net_type),
                  static_cast<unsigned>(data.s1_state),
                  static_cast<unsigned>(data.s2_state),
                  static_cast<unsigned>(data.s3_state),
                  static_cast<unsigned>(data.rl1_state),
                  static_cast<unsigned>(data.rl2_state),
                  static_cast<unsigned>(data.rl3_state),
                  static_cast<unsigned>(data.rl1_duration),
                  static_cast<unsigned>(data.rl2_duration),
                  static_cast<unsigned>(data.rl3_duration),
                  data.sch1.substring(0, 5).c_str(),
                  data.sch2.substring(0, 5).c_str(),
                  data.sch3.substring(0, 5).c_str(),
                  static_cast<unsigned>(data.sch1_duration),
                  static_cast<unsigned>(data.sch2_duration),
                  static_cast<unsigned>(data.sch3_duration),
                  static_cast<unsigned>(data.syncRequired),
                  static_cast<unsigned>(data.rl1_timeout),
                  static_cast<unsigned>(data.rl2_timeout),
                  static_cast<unsigned>(data.rl3_timeout));

  Serial.print(F("Count: "));
  Serial.println(node_dataCount);
}

bool publish_data(){
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("Cannot publish node data: WiFi is disconnected."));
    return false;
  }
  if (USER_TOKEN.length() == 0) {
    Serial.println(F("Cannot publish node data: no user token."));
    return false;
  }
  if (config.deviceID <= 0 ) {
    Serial.println(F("Cannot publish node data: device or local node data is not set."));
    return false;
  }

  JsonDocument payloadDoc;
  payloadDoc["sensor1_state"] = local_node_data.s1_state;
  payloadDoc["sensor2_state"] = local_node_data.s2_state;
  payloadDoc["sensor3_state"] = local_node_data.s3_state;
  payloadDoc["control1_state"] = local_node_data.rl1_state;
  payloadDoc["control2_state"] = local_node_data.rl2_state;
  payloadDoc["control3_state"] = local_node_data.rl3_state;

  String payload;
  serializeJson(payloadDoc, payload);

  String url = config.supabaseURL + "/rest/v1/nodes?main_device=eq." +
               String(config.deviceID) + "&node_id=eq.0";
  HTTPClient http;
  WiFiClientSecure secureClient;
  secureClient.setInsecure();
  if (!http.begin(secureClient, url)) {
    Serial.println(F("Failed to start Supabase update request."));
    return false;
  }

  http.addHeader("Authorization", "Bearer " + USER_TOKEN);
  http.addHeader("apikey", config.supabaseKEY);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");
  http.addHeader("Prefer", "return=representation");

  int responseCode = http.sendRequest("PATCH", payload);
  String response = http.getString();
  http.end();

  if (responseCode < 200 || responseCode >= 300) {
    Serial.print(F("Supabase update failed: "));
    Serial.println(responseCode);
    if (response.length() > 0) {
      Serial.println(response);
    }
    return false;
  }

  JsonDocument responseDoc;
  DeserializationError error = deserializeJson(responseDoc, response);
  if (error || !responseDoc.is<JsonArray>() ||
      responseDoc.as<JsonArray>().size() == 0) {
    Serial.println(F("Supabase update returned no matching node 0."));
    return false;
  }

  Serial.println(F("Local node data published to Supabase."));
  return true;
}

void getUserdata() {
  Serial.println(F("Fetching user data from Supabase..."));
  if (USER_TOKEN.length() == 0) {
    Serial.println(F("No user token available. Please log in first."));
    return;
  }

  HTTPClient http;
  WiFiClientSecure secureClient;
  secureClient.setInsecure(); 
  String url = device_url;
  http.begin(secureClient, url);
  http.addHeader("Authorization", "Bearer " + USER_TOKEN);
  http.addHeader("apikey", config.supabaseKEY);
  http.addHeader("Accept", "application/json");
  
  if(local_node_data.syncRequired == 1) {
   if(publish_data()) {
     local_node_data.syncRequired = 0;
   }
  }

  int httpResponseCode = http.GET();
  if (httpResponseCode > 0) {
    String response = http.getString();
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, response);

    if (error) {
      Serial.print(F("Failed to parse nodes JSON: "));
      Serial.println(error.c_str());
      http.end();
      return;
    }

    node_dataCount = 0;
    if (doc.is<JsonArray>()) {
      for (JsonObjectConst node : doc.as<JsonArray>()) {
        storeNode(node);
      }
    } else if (doc.is<JsonObject>()) {
      storeNode(doc.as<JsonObject>());
    } else {
      Serial.println(F("Nodes response must be a JSON array or object."));
      http.end();
      return;
    }

    Serial.print(F("Parsed nodes: "));
    Serial.println(node_dataCount);
    
  } else {
    Serial.print(F("Error on GET request: "));
    Serial.println(httpResponseCode);
  }
  http.end();
}

void process_localevents(){
  Serial.println(F("local events..."));
  printlocalnode_data();

  uint8_t motorState = digitalRead(MOTOR_PIN);

  if(digitalRead(BUTTON_PIN) == LOW) {
    Serial.println(F("Button pressed."));
    motorState = !digitalRead(MOTOR_PIN);
    digitalWrite(MOTOR_PIN, motorState);
    local_node_data.rl1_state = motorState;
    if(digitalRead(MOTOR_PIN) == HIGH) {
      Serial.println(F("Device turned ON."));
      local_node_data.rl1_timeout = local_node_data.rl1_duration * 60;
      local_node_data.syncRequired = 1;
    } else {
      Serial.println(F("Device turned OFF."));
      local_node_data.rl1_timeout = 0;
      local_node_data.syncRequired = 1;
    }
  }

  if (local_node_data.rl1_timeout > 0) {
    local_node_data.rl1_timeout--;
    if (local_node_data.rl1_timeout <= 0) {
      Serial.println(F("Relay 1 timeout reached; turning off device."));
      digitalWrite(MOTOR_PIN, LOW);
      local_node_data.rl1_state = 0;
      local_node_data.syncRequired = 1;
      if(publish_data()) {
        local_node_data.syncRequired = 0;
      }
    }
  }

  int mt_state = local_node_data.rl1_state;
  if(mt_state != digitalRead(MOTOR_PIN)) {
    Serial.print(F("Device state changed to: "));
    Serial.println(mt_state);
    digitalWrite(MOTOR_PIN, mt_state);
    if(mt_state == 1) {
      local_node_data.rl1_timeout = local_node_data.rl1_duration * 60;
    } 
  }

  if(local_node_data.syncRequired == 1 && WiFi.status() == WL_CONNECTED && USER_TOKEN.length() > 0) {
      Serial.println(F("Sync required; attempting to publish data."));
      if(publish_data()) {
        local_node_data.syncRequired = 0;
        Serial.println(F("Data published successfully; sync_required cleared."));
      } else {
        Serial.println(F("Data publish failed; sync_required remains set."));
      }
  } else if(local_node_data.syncRequired == 1) {
      Serial.println(F("Sync required but cannot publish: WiFi or token not available."));
  }

  
  
}

void setup() {
  Serial.begin(115200);
  pinMode(CONFIG_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(MOTOR_PIN, OUTPUT);
  pinMode(OT_SENSOR_PIN, INPUT);
  pinMode(UT_SENSOR_PIN, INPUT);

  delay(10000);
  localdataconfig();
  Serial.println(F("\n=== Pump Controller ESP32-C3 v0.1 ==="));
  digitalWrite(MOTOR_PIN, LOW);
  if (loadConfig(config)) {
        Serial.println("Configuration loaded!");
        String ssid = config.wifiSSID;
        String pass = config.wifiPASS;
        String supabaseURL = config.supabaseURL;
        Serial.println(ssid);
        Serial.println(pass);
        Serial.println(supabaseURL);
  }
  else {
      Serial.println("Configuration not found!");
      delay(1000);
  }

  
  if(digitalRead(CONFIG_PIN) == LOW) {
    Serial.println(F("Entering configuration mode."));
    Serial.println(F("Send configuration JSON, or type 'exit' to stop."));
    while (!serialReadLine()) {
     delay(10);
    }
  }

}

void loop() {
  static const unsigned long wifiCheckIntervalMs = 30000UL;
  static unsigned long lastWifiCheckMs = 0;
  static bool wifiCheckCompleted = false;

  process_localevents();
  printnode_data();

  if (!wifiCheckCompleted ||
      millis() - lastWifiCheckMs >= wifiCheckIntervalMs) {
    if (!checkWifiConnection()) {
      Serial.println(F("WiFi connection lost."));
    }
    lastWifiCheckMs = millis();
    wifiCheckCompleted = true;
  }

  if (WiFi.status() == WL_CONNECTED) {
    getUserdata();
  }
  
  Serial.print(F("Looping... "));
  Serial.println(count);

  count++;
  delay(1000);
}