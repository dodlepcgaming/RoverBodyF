#include "RoverFunctions.h"
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <Wire.h>
#include <VL53L0X.h>
#include <Preferences.h>

Preferences prefs;

#define IN1 14
#define IN2 12
#define ENA 13   // PWM pin

#define IN3 27
#define IN4 26
#define ENA2 25   // PWM pin

// PWM settings
#define PWM_FREQ 1000
#define PWM_RESOLUTION 8  // 0–255

const char* ssid = "ESP32MDWORKDAMN";
const char* password = "ESP32MDFF";

VL53L0X sensor;

// Current time
unsigned long currentTime = millis();

// Previous time
unsigned long previousTime = 0;

// Define timeout time in milliseconds (example: 2000ms = 2s)
const long timeoutTime = 2000;

AsyncWebServer server(8080);
AsyncWebSocket ws("/ws");

unsigned long lastSensorRead = 0;

HardwareSerial mySerial(2);

int lastPrintTime = 0;

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        html { font-family: Helvetica; text-align: center; }
        .button { background-color: #4CAF50; border: none; color: white; padding: 20px; 
                  text-decoration: none; font-size: 25px; margin: 5px; width: 150px; cursor: pointer; user-select: none; }
        .button:active { background-color: #e67e22; }
        #dist-box { font-size: 40px; color: #2980b9; font-weight: bold; }
    </style>
</head>
<body>
    <h1>Rover Live Control</h1>
    <div id="dist-box"><span id="distance">0</span> mm</div>
    <p><button class="button" onmousedown="send('1')" onmouseup="send('0')" ontouchstart="send('1')" ontouchend="send('0')">FORWARD</button></p>
    <p>
        <button class="button" onmousedown="send('3')" onmouseup="send('0')" ontouchstart="send('3')" ontouchend="send('0')">LEFT</button>
        <button class="button" onmousedown="send('4')" onmouseup="send('0')" ontouchstart="send('4')" ontouchend="send('0')">RIGHT</button>
    </p>
    <p><button class="button" onmousedown="send('2')" onmouseup="send('0')" ontouchstart="send('2')" ontouchend="send('0')">BACKWARD</button></p>

    <script>
        var gateway = `ws://${window.location.hostname}:8080/ws`;
        var websocket;
        function initWebSocket() {
            websocket = new WebSocket(gateway);
            websocket.onmessage = function(event) { document.getElementById('distance').innerHTML = event.data; };
        }
        function send(cmd) { websocket.send(cmd); }
        window.onload = initWebSocket;
    </script>
</body></html>
)rawliteral";

void initPins(){
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(2, OUTPUT);

  // Setup PWM
  ledcAttach(ENA,  PWM_FREQ, PWM_RESOLUTION);
  ledcAttach(ENA2,  PWM_FREQ, PWM_RESOLUTION);

  prefs.begin("RP5S", false);

    mySerial.begin(115200, SERIAL_8N1, 19, 18);

  isAPActive = prefs.getBool("ap_mode", false);
}

void moveMotors(int p1, int p2, int p3, int p4, int speed) {
  digitalWrite(IN1, p1);
  digitalWrite(IN2, p2);
  digitalWrite(IN3, p3);
  digitalWrite(IN4, p4);
  ledcWrite(ENA, speed);
  ledcWrite(ENA2, speed);
}

void APESP32() {
  WiFi.mode(WIFI_AP);
  // Connect to Wi-Fi network with SSID and password
  Serial.print("Setting AP (Access Point)…");
  // Remove the password parameter, if you want the AP (Access Point) to be open
  WiFi.softAP(ssid, password);

  IPAddress IP = WiFi.softAPIP();
  Serial.print("AP IP address: ");
  Serial.println(IP);

  ws.onEvent([](AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
      if (type == WS_EVT_CONNECT) {
          Serial.println("WebSocket client connected!");
      } else if (type == WS_EVT_DATA) {
          data[len] = 0;
          Movement = atoi((char*)data);
          Serial.print("New Movement Command: ");
          Serial.println(Movement);
      }
  });

  server.addHandler(&ws);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", index_html);
  });

  server.begin();
}

void LSRRFS() {
  Wire.begin();
 
  sensor.setTimeout(500);
  if (!sensor.init()) {
    Serial.println("WARNING: Sensor not found! Continuing without it...");
  } else {
    sensor.startContinuous();
  }

}

void sensorWS() {
    ws.cleanupClients();

    int currentDist = sensor.readRangeContinuousMillimeters();

    if (currentDist <= 100) {
      if (millis() - lastPrintTime > 500) {
        Serial.println("Too close!");
        lastPrintTime = millis();
      }
      
      switch(Movement) {

        case 2:
          Movement = 2;
        break;

        case 3:
          Movement = 3;
        break;

        case 4:
          Movement = 4;
        break;

        default:
          Movement = 0;
        break;
      }
    }

    if (millis() - lastSensorRead > 100) {
    int dist = sensor.readRangeContinuousMillimeters() - 50;
    if (sensor.timeoutOccurred()) Serial.println(" TIMEOUT");
    ws.textAll(String(dist)); // Push to all connected browsers
    lastSensorRead = millis();
  }
}

unsigned long lastTimeReceived = 0;
const long interval = 5000; // 5 seconds

void StateMachine() {
    // 1. Check for incoming Serial data from Pi
    if (mySerial.available() > 0) {
        char incoming = mySerial.read();

        // If Pi sends '2', stay in Pi-control mode and reset the timer
        if (incoming == '2') {
            lastTimeReceived = millis();

            // Debug: Send 'K' (for OK) back to the Pi so it knows we are alive
            digitalWrite(2, HIGH); 
            mySerial.write('K'); 
            delay(10); // Tiny delay to see the flash
            digitalWrite(2, LOW); 
            
            // If we receive '2' but AP is still ON, turn it OFF and reboot
            if (isAPActive) {
                Serial.println("Pi active. Disabling AP and Rebooting...");
                prefs.putBool("ap_mode", false);
                delay(1000);
                ESP.restart();
            }
        } else {
            // Check for the "LSRSD" string without blocking
            if (mySerial.find("LSRSD")) {
                int distance = sensor.readRangeContinuousMillimeters() - 50;
                mySerial.write(highByte(distance));
                mySerial.write(lowByte(distance));
            }
        }
    }

    // 2. TIMEOUT LOGIC: The Failsafe
    // If we haven't heard from the Pi in 5 seconds AND the AP is currently OFF
    if (!isAPActive && lastTimeReceived > 0 && (millis() - lastTimeReceived > interval)) {
        Serial.println("Lost contact with Pi for 5 seconds!");
        Serial.println("Re-enabling AP for emergency control...");
        
        lastTimeReceived = 0; // Clear the timer
        prefs.putBool("ap_mode", true); // Set preference to ON
        delay(1000);
        ESP.restart(); // Reboot to start AP mode
    }
}