#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <WiFi.h>

// Define the GPIO pin you want to monitor (e.g., GPIO 3)
#define MONITOR_PIN GPIO_NUM_3
#define BUILTIN_LED_PIN 8

#define WIFI_SSID "sm42"
#define WIFI_PASSWORD "chai1111"


// RTC_DATA_ATTR places this variable in RTC memory, preserving it across deep sleep
RTC_DATA_ATTR int last_gpio_state = -1; 
RTC_DATA_ATTR long cnt = 0;

void blinkWifiFailure() {
    pinMode(BUILTIN_LED_PIN, OUTPUT);
    for (int i = 0; i < 4; ++i) {
        digitalWrite(BUILTIN_LED_PIN, HIGH);
        delay(100);
        digitalWrite(BUILTIN_LED_PIN, LOW);
        delay(100);
    }
}

void connectWifiIfNeeded() {
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("[WIFI] Already connected");
        return;
    }

    if (WIFI_SSID[0] == '\0') {
        Serial.println("[WIFI] Credentials missing; skipping connection attempt");
        blinkWifiFailure();
        return;
    }

    WiFi.mode(WIFI_STA);
    Serial.printf("[WIFI] Connecting to %s", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
        delay(100);
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("\n[WIFI] Connected - IP: %s\n", WiFi.localIP().toString().c_str());
        return;
    }

    Serial.println("\n[WIFI] Connection failed");
    blinkWifiFailure();
}

void runFunction() {
    Serial.println("[ACTION] GPIO state changed! Running custom function...");
    pinMode(0, OUTPUT);

    for (int i = 0; i < 100; ++i) {
        digitalWrite(0, (i % 2 == 0) ? HIGH : LOW);
        delay(200);
    }

    digitalWrite(0, LOW);
    // Put your task logic here
}

void setup() {
    Serial.begin(115200);
    delay(1000); // Allow Serial Monitor to initialize
    connectWifiIfNeeded();
    pinMode(MONITOR_PIN, INPUT_PULLUP);
    esp_sleep_wakeup_cause_t wakeup_cause = esp_sleep_get_wakeup_cause();

    // Read the current state of the GPIO pin
    int current_gpio_state = digitalRead(MONITOR_PIN);
    
    Serial.printf("[INFO] Current GPIO %d State: %d | RTC Memory Stored State: %d\n", 
                  MONITOR_PIN, current_gpio_state, last_gpio_state);

    if (wakeup_cause == ESP_SLEEP_WAKEUP_TIMER) {
        cnt += 300;
        Serial.printf("[INFO] Timer wakeup. cnt: %ld\n", cnt);
        last_gpio_state = current_gpio_state;
        Serial.println("[INFO] Five-minute interval reached.");
        runFunction();
    }
    // Check if this is the first boot (RTC memory is uninitialized)
    else if (last_gpio_state == -1) {
        Serial.println("[INFO] First boot detected. Initializing RTC state.");
        last_gpio_state = current_gpio_state;
        runFunction();
    } 
    // Compare GPIO state with RTC memory state
    else if (current_gpio_state == last_gpio_state) {
        Serial.println("[INFO] GPIO state matches RTC memory. Re-entering deep sleep...");
    } 
    else {
        Serial.println("[INFO] State mismatch detected!");
        // Update RTC memory with the new state
        last_gpio_state = current_gpio_state;
        // Run your target function
        runFunction();
    }

    esp_sleep_enable_timer_wakeup(300ULL * 1000000ULL);

    esp_deepsleep_gpio_wake_up_mode_t gpio_wakeup_level =
        current_gpio_state == HIGH ? ESP_GPIO_WAKEUP_GPIO_LOW : ESP_GPIO_WAKEUP_GPIO_HIGH;

    gpio_hold_en((gpio_num_t)MONITOR_PIN);
    
    esp_deep_sleep_enable_gpio_wakeup(1ULL << MONITOR_PIN, gpio_wakeup_level);

    Serial.println("[INFO] Entering Deep Sleep now...\n");
    Serial.flush();
    
    // Enter Deep Sleep
    esp_deep_sleep_start();
}

void loop() {
    // Code here is never reached because the chip goes straight to deep sleep from setup()
}