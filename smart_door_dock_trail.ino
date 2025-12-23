// ESP32-S3 Camera Web Server with Clean LED Control
#include "esp_camera.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// Select camera model
#define CAMERA_MODEL_ESP32S3_EYE
#include "camera_pins.h"

#define Relay 2
#define Yellow 14
#define Green 3

const char* ssid = "EE3070_P1615_1";
const char* password = "EE3070P1615";

// ThingSpeak configuration
const char* thingSpeakApiKey = "4FN7T1KYUQFNL0WD";
const char* thingSpeakReadApiKey = "N2N9HS9FIZ686RYN";
const char* thingSpeakChannelID = "3178797";
const char* thingSpeakWriteURL = "https://api.thingspeak.com/update?api_key=4FN7T1KYUQFNL0WD&field1=0";
const char* thingSpeakReadURL = "http://api.thingspeak.com/channels/3178797/feeds.json";

void startCameraServer();

// Global Variables
boolean faceDetected = false;
boolean activateRelay = false;
boolean remoteActivate = false;
long prevMillis = 0;
long remoteActivateMillis = 0;
int interval = 5000;

// ThingSpeak variables
unsigned long thingspeakPrevMillis = 0;
const unsigned long thingspeakInterval = 3000; // Check every 3 seconds

void setup() {
  pinMode(Relay, OUTPUT);
  pinMode(14, OUTPUT);
  pinMode(3, OUTPUT);
  
  // Initial state: ALL LEDs OFF during startup
  digitalWrite(Relay, LOW);
  digitalWrite(14, HIGH);  // Yellow ON initially
  digitalWrite(3, LOW);    // Green OFF

  Serial.begin(115200);
  Serial.setDebugOutput(true);
  Serial.println("Starting ESP32-S3 Camera...");

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  
  if(psramFound()){
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  // Camera init
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    return;
  }

  sensor_t * s = esp_camera_sensor_get();
  s->set_framesize(s, FRAMESIZE_VGA);
  s->set_vflip(s, 1);
  s->set_hmirror(s, 1);

  // WiFi Connection
  WiFi.begin(ssid, password);
  Serial.println("Connecting to WiFi...");

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(1000);
      Serial.print(".");
      attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\n✅ WiFi Connected!");
      Serial.print("📱 IP address: ");
      Serial.println(WiFi.localIP());
      
      // Start Camera Server
      startCameraServer();
      
      Serial.println("📹 Camera server started - Streaming ready!");
      Serial.println("💡 LED Status: Yellow ON during streaming");
      Serial.println("💚 Green ON only when face detected or remote unlock");
      Serial.println("");
      Serial.println("🔧 Testing commands:");
      Serial.println("   Send '1' = Simulate face detected");
      Serial.println("   Send '0' = Manual reset");
      Serial.println("");
      Serial.println("🌐 Remote Control:");
      Serial.println("   Set ThingSpeak Field 2 to '1' to unlock remotely");
      Serial.println("   System auto-locks after 10 seconds");
  } else {
      Serial.println("\n❌ Failed to connect to WiFi!");
  }
}

void loop() {
  unsigned long currentMillis = millis();
  
  // Check for remote commands from ThingSpeak every 3 seconds
  if (currentMillis - thingspeakPrevMillis >= thingspeakInterval) {
    thingspeakPrevMillis = currentMillis;
    checkThingSpeakCommand();
  }

  // Manual testing via Serial Monitor
  if (Serial.available()) {
    char command = Serial.read();
    if (command == '1') {
      faceDetected = true;
      Serial.println("🎭 Face detected - Green LED ON, Relay ON");
    } else if (command == '2') {
      // Simulate remote unlock
      remoteActivate = true;
      remoteActivateMillis = currentMillis;
      Serial.println("🌐 Remote unlock simulated");
    }
  }
  
  // Face detection logic
  if(faceDetected == true && activateRelay == false) {
    activateRelay = true;
    digitalWrite(Relay, HIGH);      // Relay ON
    digitalWrite(14, LOW);          // YELLOW LED OFF
    digitalWrite(3, HIGH);          // GREEN LED ON
    prevMillis = currentMillis;
    Serial.println("✅ FACE ACTIVATED: Green ON, Relay ON");
    

  }
  
  // Remote unlock logic (ThingSpeak Field 2)
  if(remoteActivate == true && activateRelay == false) {
    activateRelay = true;
    digitalWrite(Relay, HIGH);      // Relay ON
    digitalWrite(14, LOW);          // YELLOW LED OFF
    digitalWrite(3, HIGH);          // GREEN LED ON
    prevMillis = currentMillis;
    Serial.println("✅ REMOTE ACTIVATED: Green ON, Relay ON");
    
    // Send status to ThingSpeak

    
    // Reset the remote activation flag
    remoteActivate = false;
  }
  
  // Auto reset after interval (10 seconds)
  if (activateRelay == true && currentMillis - prevMillis > interval) {
    activateRelay = false;
    faceDetected = false;
    digitalWrite(Relay, LOW);       // Relay OFF
    digitalWrite(14, HIGH);         // YELLOW LED ON
    digitalWrite(3, LOW);           // GREEN LED OFF
    Serial.println("🔄 Auto-reset: All OFF, waiting for detection...");
    
    // Send status to ThingSpeak
    sendToThingSpeak(0, 0);
    
    // Reset ThingSpeak Field 2 to 0
  }
  
  delay(50); // Small delay
}

// Function to check ThingSpeak Field 2 for remote commands
void checkThingSpeakCommand() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    
    // Read the last 2 entries from ThingSpeak
    String url = String(thingSpeakReadURL) + "?api_key=" + String(thingSpeakReadApiKey) + "&results=2";
    
    http.begin(url);
    int httpResponseCode = http.GET();
    
    if (httpResponseCode > 0) {
      String response = http.getString();
      
      // Parse JSON response
      DynamicJsonDocument doc(2048);
      DeserializationError error = deserializeJson(doc, response);
      
      if (!error) {
        // Get the feeds array
        JsonArray feeds = doc["feeds"];
        
        if (feeds.size() > 0) {
          // Get the most recent entry (last in the array)
          JsonObject latestFeed = feeds[feeds.size() - 1];
          String field2Value = latestFeed["field2"]; // Read Field 2 value
          
          if (field2Value == "1" && !activateRelay) {
            Serial.println("🌐 REMOTE COMMAND: Unlock received from ThingSpeak Field 2");
            remoteActivate = true;
            remoteActivateMillis = millis();
          }
        }
      } else {
        Serial.println("❌ JSON parsing error");
      }
    } else {
      Serial.println("❌ Error reading from ThingSpeak: " + String(httpResponseCode));
    }
    
    http.end();
  } else {
    Serial.println("❌ WiFi not connected - cannot check ThingSpeak");
  }
}

// Function to send data to ThingSpeak
void sendToThingSpeak(int faceStatus, int relayStatus) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    
    String url = String(thingSpeakWriteURL);
    url += "?api_key=" + String(thingSpeakApiKey);
    url += "&field1=" + String(faceStatus);   // Face detection status
    url += "&field2=" + String(relayStatus);  // Relay status
    
    http.begin(url);
    int httpResponseCode = http.GET();
    
    if (httpResponseCode > 0) {
      Serial.println("✅ Status sent to ThingSpeak: Face=" + String(faceStatus) + ", Relay=" + String(relayStatus));
    } else {
      Serial.println("❌ Error sending to ThingSpeak: " + String(httpResponseCode));
    }
    
    http.end();
  }
}

// Function to reset ThingSpeak Field 2 to 0
void resetThingSpeakField() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    
    String url = String(thingSpeakWriteURL);
    url += "?api_key=" + String(thingSpeakApiKey);
    url += "&field2=0";  // Reset Field 2 to 0
    
    http.begin(url);
    int httpResponseCode = http.GET();
    
    if (httpResponseCode > 0) {
      Serial.println("✅ ThingSpeak Field 2 reset to 0");
    } else {
      Serial.println("❌ Error resetting ThingSpeak Field 2: " + String(httpResponseCode));
    }
    
    http.end();
  }
}