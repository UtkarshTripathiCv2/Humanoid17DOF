#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

// Initialize PCA9685 I2C Driver at default address 0x40
Adafruit_PWMServoDriver pca = Adafruit_PWMServoDriver(0x40);

// Servo pulse bounds for PCA9685 at 50Hz
#define SERVOMIN 120
#define SERVOMAX 600

// Wi-Fi Access Point Credentials
const char *ssid = "ESP32_Servo_Control";
const char *password = "12345678";

// Web server running on port 80
WebServer server(80);

// Target angles for Self Balance preset
const int selfBalanceAngles[16] = {
  52, 75, 90, 90, 52, 106, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90
};

// Global state tracking for current angles of each channel
int currentAngles[16] = {90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90};

// Low-level PCA9685 writer
void writeServoPulse(uint8_t channel, int angle) {
  angle = constrain(angle, 0, 180);
  int pulse = map(angle, 0, 180, SERVOMIN, SERVOMAX);
  pca.setPWM(channel, 0, pulse);
  currentAngles[channel] = angle;
}

// Helper function to smoothly move a single servo degree by degree
void smoothMove(uint8_t channel, int targetAngle, int stepDelayMs = 10) {
  targetAngle = constrain(targetAngle, 0, 180);
  int startAngle = currentAngles[channel];

  if (startAngle == targetAngle) return;

  int step = (targetAngle > startAngle) ? 1 : -1;
  for (int angle = startAngle; angle != targetAngle; angle += step) {
    writeServoPulse(channel, angle);
    delay(stepDelayMs);
  }
  writeServoPulse(channel, targetAngle); // Ensure target is reached
}

// Helper to set all motors smoothly one by one
void setPresetSequentially(const int targetArray[16], int perServoDelayMs = 300) {
  for (int ch = 0; ch < 16; ch++) {
    smoothMove(ch, targetArray[ch]);
    delay(perServoDelayMs); // Brief pause before starting the next servo
  }
}

// HTML & JavaScript Web Interface
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 PCA9685 Servo Dashboard</title>
  <style>
    body { font-family: Arial, sans-serif; background: #121212; color: #fff; margin: 0; padding: 20px; }
    h1 { text-align: center; color: #00e676; margin-bottom: 20px; }
    .btn-container { text-align: center; margin-bottom: 25px; display: flex; justify-content: center; gap: 15px; flex-wrap: wrap; }
    .btn { 
      color: white; border: none; padding: 14px 24px; 
      font-size: 15px; font-weight: bold; border-radius: 6px; cursor: pointer; transition: 0.2s;
    }
    .reset-btn { background-color: #ff3d00; }
    .reset-btn:hover { background-color: #dd2c00; }
    .balance-btn { background-color: #29b6f6; color: #000; }
    .balance-btn:hover { background-color: #0288d1; color: #fff; }
    .wave-btn { background-color: #ab47bc; color: #fff; }
    .wave-btn:hover { background-color: #8e24aa; }
    .grid { 
      display: grid; grid-template-columns: repeat(auto-fit, minmax(280px, 1fr)); gap: 15px; 
      max-width: 1200px; margin: 0 auto;
    }
    .card { background: #1e1e1e; padding: 15px; border-radius: 8px; box-shadow: 0 4px 6px rgba(0,0,0,0.3); }
    .card-header { display: flex; justify-content: space-between; font-weight: bold; margin-bottom: 10px; }
    input[type=range] { width: 100%; accent-color: #00e676; cursor: pointer; }
  </style>
</head>
<body>
  <h1>ESP32 Servo Dashboard</h1>
  
  <div class="btn-container">
    <button class="btn reset-btn" onclick="resetAll()">RESET ALL TO 90°</button>
    <button class="btn balance-btn" onclick="selfBalance()">SELF BALANCE</button>
    <button class="btn wave-btn" onclick="waveSequence()">WAVE</button>
  </div>

  <div class="grid" id="servoGrid"></div>

  <script>
    const balancePreset = [52, 75, 90, 90, 52, 106, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90];

    // Build 16 servo controls dynamically
    const grid = document.getElementById('servoGrid');
    for (let i = 0; i < 16; i++) {
      grid.innerHTML += `
        <div class="card">
          <div class="card-header">
            <span>Servo Channel ${i}</span>
            <span id="val-${i}">90°</span>
          </div>
          <input type="range" id="slider-${i}" min="0" max="180" value="90" onchange="updateServo(${i}, this.value)" oninput="document.getElementById('val-${i}').innerText = this.value + '°'">
        </div>
      `;
    }

    function updateServo(ch, val) {
      fetch(`/set?ch=${ch}&val=${val}`);
    }

    function resetAll() {
      fetch('/reset').then(() => {
        for (let i = 0; i < 16; i++) updateUI(i, 90);
      });
    }

    function selfBalance() {
      fetch('/balance').then(() => {
        for (let i = 0; i < 16; i++) updateUI(i, balancePreset[i]);
      });
    }

    function waveSequence() {
      fetch('/wave').then(() => {
        for (let i = 0; i < 16; i++) updateUI(i, balancePreset[i]);
        updateUI(11, 160);
        updateUI(14, 0);
      });
    }

    function updateUI(ch, val) {
      document.getElementById(`slider-${ch}`).value = val;
      document.getElementById(`val-${ch}`).innerText = val + '°';
    }
  </script>
</body>
</html>
)rawliteral";

// Web Route Handlers
void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleSet() {
  if (server.hasArg("ch") && server.hasArg("val")) {
    int ch = server.arg("ch").toInt();
    int val = server.arg("val").toInt();
    if (ch >= 0 && ch < 16) {
      smoothMove(ch, val);
      Serial.printf("Servo %d smoothly adjusted to %d°\n", ch, val);
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleReset() {
  server.send(200, "text/plain", "Sequential reset initiated");
  Serial.println("Resetting all servos smoothly to 90° one by one...");
  
  int target90[16] = {90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90};
  setPresetSequentially(target90, 150);
  
  Serial.println("Sequential reset complete.");
}

void handleBalance() {
  server.send(200, "text/plain", "Self balance initiated");
  Serial.println("Moving servos smoothly to Self Balance positions one by one...");

  setPresetSequentially(selfBalanceAngles, 150);

  Serial.println("Self balance complete.");
}

void handleWave() {
  server.send(200, "text/plain", "Wave sequence initiated");
  Serial.println("Starting Wave sequence...");

  // Phase 1: Set all servos into balance mode position smoothly one by one
  Serial.println("Phase 1: Setting base Self Balance angles sequentially...");
  setPresetSequentially(selfBalanceAngles, 100);
  delay(500);

  // Phase 2: Servo 11 smoothly from 90 to 160
  Serial.println("Phase 2: Servo 11 -> 160°");
  smoothMove(11, 90);
  delay(200);
  smoothMove(11, 160);
  delay(500);

  // Phase 3: Servo 14 smoothly from 90 to 0
  Serial.println("Phase 3: Servo 14 -> 0°");
  smoothMove(14, 90);
  delay(200);
  smoothMove(14, 0);
  delay(500);

  // Phase 4: Both 11 and 14 moving together smoothly (11 -> 160, 14 -> 0)
  Serial.println("Phase 4: Synchronized smooth wave on Ch 11 & Ch 14...");
  
  // First return both smoothly to 90°
  smoothMove(11, 90);
  smoothMove(14, 90);
  delay(300);

  // Smooth synchronized sweep: Ch 11 (90 -> 160 = +70 steps), Ch 14 (90 -> 0 = -90 steps)
  int start11 = 90, target11 = 160;
  int start14 = 90, target14 = 0;
  int maxSteps = 90; // Largest delta determines step count

  for (int step = 0; step <= maxSteps; step++) {
    int angle11 = map(step, 0, maxSteps, start11, target11);
    int angle14 = map(step, 0, maxSteps, start14, target14);
    
    writeServoPulse(11, angle11);
    writeServoPulse(14, angle14);
    delay(10); // Adjust step speed here
  }

  Serial.println("Wave sequence complete.");
}

void setup() {
  Serial.begin(115200);

  // ESP32 I2C Pins (SDA: GPIO 21, SCL: GPIO 22)
  Wire.begin(21, 22);

  // Initialize PCA9685
  pca.begin();
  pca.setPWMFreq(50);

  // Set initial motor states smoothly one by one at startup
  Serial.println("Initializing servos sequentially...");
  for (int i = 0; i < 16; i++) {
    smoothMove(i, 90);
    delay(100);
  }

  // Configure ESP32 Access Point
  WiFi.softAP(ssid, password);
  Serial.println("\nAccess Point Started");
  Serial.print("Connect to Wi-Fi SSID: ");
  Serial.println(ssid);
  Serial.print("IP Address: ");
  Serial.println(WiFi.softAPIP());

  // Register Web Routes
  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.on("/reset", handleReset);
  server.on("/balance", handleBalance);
  server.on("/wave", handleWave);

  server.begin();
  Serial.println("Web server running!");
}

void loop() {
  server.handleClient();
}
