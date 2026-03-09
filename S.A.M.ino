#include <ESPmDNS.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>

const char* ssid = "WIFI_NAME_HERE";
const char* password = "PASSWORD_NAME_HERE";

// Setting pins and sensor type
#define PELTIER_MOSFET_PIN 26  
#define DHT_PIN 27  
#define DHT_TYPE DHT22
#define MIST_MOSFET_PIN 33

float targetTemp = 20.0;
float hysteresis = 1.0;
float targetHumid = 60.0;

DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);

float currentTemp = 0.0;
float currentHumid = 0.0;
String peltierState = "OFF";
String mistState = "OFF";

// Turning data into json and sending it to frontend
void handleData() {
  server.sendHeader("Access-Control-Allow-Origin", "*");  
  String json = "{\"temperature\":" + String(currentTemp) + 
                ",\"humidity\":" + String(currentHumid) + 
                ",\"peltierState\":\"" + peltierState + "\"" + 
                ",\"mistState\":\"" + mistState + "\"" + 
                ",\"targetTemp\":" + String(targetTemp) + 
                ",\"targetHumid\":" + String(targetHumid) + 
                "}";
  server.send(200, "application/json", json);
}

// When frontend send back data (POST), change these values
void handleSet() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS"); // Critical for React
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");

  if (server.hasArg("targetTemp")) {
    targetTemp = server.arg("targetTemp").toFloat();
    Serial.println("New Target Temp: " + String(targetTemp));
  }
  
  if (server.hasArg("targetHumid")) {
    targetHumid = server.arg("targetHumid").toFloat();
    Serial.println("New Target Humid: " + String(targetHumid));
  }
  
  server.send(200, "text/plain", "OK");
}

// Setting up roots
void handleRoot() {
  server.send(200, "text/plain", "SPB on");
} 

void handleOptions() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(200);
}

void setup() {
  Serial.begin(115200);
  
  pinMode(PELTIER_MOSFET_PIN, OUTPUT);
  pinMode(MIST_MOSFET_PIN, OUTPUT);

  digitalWrite(PELTIER_MOSFET_PIN, LOW);
  digitalWrite(MIST_MOSFET_PIN, LOW);
  dht.begin();

  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nIP: " + WiFi.localIP().toString());
  
  server.on("/", handleRoot);
  server.on("/set_data", handleSet);
  server.on("/get_data", handleData);
  server.on("/set_data", HTTP_OPTIONS, handleOptions);
  server.begin();

  // Getting customized address
  if (MDNS.begin("smart-fridge")) {
    Serial.println("MDNS started: http://smart-fridge.local");
  }
}

void loop() {
  server.handleClient();
  static unsigned long lastRead = 0;
  if (millis() - lastRead > 2000) {
    lastRead = millis();
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    
    if (!isnan(t)) {
      currentTemp = t;
      currentHumid = h;
      
      if (currentTemp > targetTemp + hysteresis) {
        digitalWrite(PELTIER_MOSFET_PIN, HIGH);
        peltierState = "ON";
      } else if (currentTemp < targetTemp - hysteresis) {
        digitalWrite(PELTIER_MOSFET_PIN, LOW);
        peltierState = "OFF";
      }
    }
    if (!isnan(currentHumid)) {

      if (currentHumid < targetHumid - hysteresis) {
        digitalWrite(MIST_MOSFET_PIN, HIGH);
        mistState = "ON";
      } 
      else if (currentHumid > targetHumid) {
        digitalWrite(MIST_MOSFET_PIN, LOW);
        mistState = "OFF";
      }
    }
  }
}