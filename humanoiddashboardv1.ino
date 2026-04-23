#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();
#define SERVO_FREQ 50
#define PULSE_90   375

WebServer server(80);

const char* ssid = "Humanoid_Bot";
const char* password = "password123";

// Enhanced HTML Dashboard
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html>
<head>
  <title>Humanoid Control</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <style>
    body { font-family: sans-serif; text-align: center; background-color: #1a1a1a; color: white; padding-top: 50px; }
    .btn { display: block; width: 80%; max-width: 300px; margin: 20px auto; padding: 20px; 
           font-size: 20px; color: white; border: none; border-radius: 12px; cursor: pointer; text-decoration: none; }
    .btn-90 { background-color: #27ae60; } /* Green */
    .btn-relax { background-color: #c0392b; } /* Red */
    .btn:active { opacity: 0.8; transform: translateY(2px); }
  </style>
</head>
<body>
  <h1>Humanoid Command Center</h1>
  <a href="/set90" class="btn btn-90">ALL SERVOS 90&deg;</a>
  <a href="/relax" class="btn btn-relax">RELAX ALL SERVOS</a>
  <p>Status: Check Serial Monitor</p>
</body>
</html>)rawliteral";

void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleSet90() {
  Serial.println("Action: Locking all to 90 degrees...");
  for (int i = 0; i < 16; i++) {
    pwm.setPWM(i, 0, PULSE_90);
    delay(50); // Faster but still sequential
  }
  server.sendHeader("Location", "/");
  server.send(303); // Redirect back to home
}

void handleRelax() {
  Serial.println("Action: Relaxing all servos (Power Off Signal)...");
  for (int i = 0; i < 16; i++) {
    // 4096 turns off the PWM pulse entirely for that channel
    pwm.setPWM(i, 4096, 0); 
    delay(20); 
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

void setup() {
  Serial.begin(115200);
  
  // Initialize PCA9685
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);

  // Setup WiFi
  WiFi.softAP(ssid, password);
  Serial.println("Hotspot: " + String(ssid));
  Serial.print("IP Address: ");
  Serial.println(WiFi.softAPIP());

  // Routes
  server.on("/", handleRoot);
  server.on("/set90", handleSet90);
  server.on("/relax", handleRelax);
  
  server.begin();
  Serial.println("HTTP server started");
}

void loop() {
  server.handleClient();
}
