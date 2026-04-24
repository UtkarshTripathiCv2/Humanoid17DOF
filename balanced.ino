#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <ESP32Servo.h>

/* * HUMANOID MASTER CONTROL v4.6 - BALANCED STAND UPDATE
 * --------------------------------------------
 * Fixed: "All 90" Force-Update Logic
 * Fixed: I2C Bus Stability for Channels 1, 10, 11
 * Added: Balanced Stand (CH 11-16 specific angles)
 */

// --- Configuration ---
#define HEAD_PIN 13           
#define PCA_FREQ 50           
const int MIN_PULSE = 150;    
const int MAX_PULSE = 600;    

// --- Motion State ---
float currentAngles[17];      
int targetAngles[17];         
int lastSentAngles[17];       
float SERVO_SPEED = 0.8; // Speed for smooth transitions

// --- WiFi Credentials ---
const char* ssid = "Humanoid_Master_Bot";
const char* password = "password123";

Adafruit_PWMServoDriver pca = Adafruit_PWMServoDriver();
Servo headServo;
WebServer server(80);

// --- HTML Dashboard ---
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Humanoid Master OS</title>
    <style>
        body { font-family: sans-serif; background: #0f172a; color: #f8fafc; text-align: center; padding: 0; margin: 0; }
        .header { position: sticky; top: 0; background: #0f172a; padding: 15px; border-bottom: 2px solid #1e293b; z-index: 100; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
        .container { max-width: 500px; margin: auto; padding: 10px 10px 120px 10px; }
        .card { background: #1e293b; padding: 15px; border-radius: 12px; margin-bottom: 12px; border: 1px solid #334155; }
        .row { display: flex; justify-content: space-between; align-items: center; margin-bottom: 10px; }
        .controls-row { display: flex; align-items: center; gap: 8px; }
        .slider { flex-grow: 1; height: 32px; cursor: pointer; accent-color: #38bdf8; }
        .step-btn { background: #334155; color: white; border: none; width: 45px; height: 45px; border-radius: 10px; font-size: 24px; font-weight: bold; cursor: pointer; }
        button.main-btn { width: 48%; padding: 15px; margin: 5px 1%; font-size: 15px; font-weight: bold; border-radius: 10px; border: none; cursor: pointer; }
        .btn-green { background: #16a34a; color: white; }
        .btn-blue { background: #2563eb; color: white; width: 98% !important; margin: 10px 1% !important; }
        .btn-red { background: #dc2626; color: white; }
        .btn-orange { background: #ea580c; color: white; width: 98% !important; margin: 10px 1% !important; }
        #code-output { background: #000; color: #4ade80; padding: 15px; border-radius: 10px; font-family: monospace; text-align: left; font-size: 13px; white-space: pre; margin-top: 15px; display: none; }
        .val { color: #38bdf8; font-family: monospace; font-size: 22px; min-width: 65px; text-align: right; }
    </style>
</head>
<body>
    <div class="header">
        <h2 style="margin:0 0 10px 0;">Humanoid Master OS</h2>
        <div style="display:flex; flex-wrap: wrap;">
            <button class="btn-blue main-btn" onclick="trigger('/setBalanced')">BALANCED STAND</button>
            <button class="btn-green main-btn" onclick="trigger('/set90')">FORCE 90° ALL</button>
            <button class="btn-red main-btn" onclick="trigger('/relax')">RELAX MOTORS</button>
            <button class="btn-orange main-btn" onclick="generateCode()">CAPTURE POSE CODE</button>
        </div>
        <div id="code-output"></div>
    </div>
    <div class="container" id="controls"></div>
    <script>
        const container = document.getElementById('controls');
        let vals = new Array(17).fill(90);

        for (let i = 0; i <= 16; i++) {
            container.innerHTML += `
                <div class="card">
                    <div class="row"><span>CHANNEL ${i}</span><span class="val" id="v${i}">90°</span></div>
                    <div class="controls-row">
                        <button class="step-btn" onclick="step(${i}, -1)">−</button>
                        <input type="range" min="0" max="180" value="90" class="slider" id="s${i}" 
                            oninput="updateUI(${i}, this.value)"
                            onchange="updateServo(${i}, this.value)">
                        <button class="step-btn" onclick="step(${i}, 1)">+</button>
                    </div>
                </div>`;
        }

        function updateUI(id, val) {
            document.getElementById('v' + id).innerText = val + '°';
            document.getElementById('s' + id).value = val;
            vals[id] = val;
        }

        function step(id, delta) {
            let el = document.getElementById('s' + id);
            let val = parseInt(el.value) + delta;
            if (val >= 0 && val <= 180) { updateUI(id, val); updateServo(id, val); }
        }

        function updateServo(id, val) { fetch(`/set?id=${id}&val=${val}`); }

        function trigger(path) { 
            fetch(path).then(() => { 
                if(path.includes('set90')) {
                    for(let i=0; i<=16; i++) updateUI(i, 90);
                } else if(path.includes('setBalanced')) {
                    // Update UI to match Balanced Pose angles
                    const balanced = [90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 178, 10, 90, 168, 90, 26];
                    for(let i=0; i<=16; i++) updateUI(i, balanced[i]);
                }
            }); 
        }

        function generateCode() {
            let code = "int pose[] = {" + vals.join(", ") + "};";
            let box = document.getElementById('code-output');
            box.innerText = "// Captured Frame:\n" + code;
            box.style.display = "block";
            window.scrollTo(0,0);
        }
    </script>
</body>
</html>
)rawliteral";

// --- Hardware Control Logic ---

void writeToHardware(int id, int angle) {
    if (angle < 0) angle = 0;
    if (angle > 180) angle = 180;

    if (id < 16) {
        int pulse = map(angle, 0, 180, MIN_PULSE, MAX_PULSE);
        pca.setPWM(id, 0, pulse);
    } else {
        headServo.write(angle);
    }
    lastSentAngles[id] = angle;
}

void handleSet() {
    if (server.hasArg("id") && server.hasArg("val")) {
        int id = server.arg("id").toInt();
        int val = server.arg("val").toInt();
        if (id >= 0 && id <= 16) {
            targetAngles[id] = val;
        }
        server.send(200, "text/plain", "OK");
    }
}

void handleSet90() {
    Serial.println("FORCE 90 TRIGGERED");
    for (int i = 0; i <= 16; i++) {
        targetAngles[i] = 90;
        currentAngles[i] = 90.0;
        lastSentAngles[i] = -1; // Force rewrite
        writeToHardware(i, 90);
        delay(20); 
    }
    server.send(200, "text/plain", "OK");
}

void handleSetBalanced() {
    Serial.println("BALANCED STAND TRIGGERED");
    // User requested: CH 0-10 = 90, CH 11-16 specific values
    int balancedAngles[] = {90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 90, 34, 135, 90, 62, 90, 180};
    
    for (int i = 0; i <= 16; i++) {
        int angle = balancedAngles[i];
        targetAngles[i] = angle;
        currentAngles[i] = (float)angle;
        lastSentAngles[i] = -1; // Force rewrite
        writeToHardware(i, angle);
        delay(20);
    }
    server.send(200, "text/plain", "OK");
}

void handleRelax() {
    Serial.println("RELAX TRIGGERED");
    for (int i = 0; i < 16; i++) {
        pca.setPWM(i, 4096, 0); 
        lastSentAngles[i] = -1; 
    }
    server.send(200, "text/plain", "OK");
}

void setup() {
    Serial.begin(115200);
    
    Wire.begin();
    Wire.setClock(400000); 

    pca.begin();
    pca.setOscillatorFrequency(27000000); 
    pca.setPWMFreq(PCA_FREQ);
    
    headServo.attach(HEAD_PIN);

    for(int i=0; i<=16; i++) {
        currentAngles[i] = 90.0;
        targetAngles[i] = 90;
        lastSentAngles[i] = -1;
    }

    WiFi.softAP(ssid, password);
    server.on("/", []() { server.send_P(200, "text/html", index_html); });
    server.on("/set", handleSet);
    server.on("/set90", handleSet90);
    server.on("/setBalanced", handleSetBalanced);
    server.on("/relax", handleRelax);
    server.begin();
    
    Serial.println("System Ready - IP: 192.168.4.1");
}

void loop() {
    server.handleClient();
    
    static unsigned long lastUpdate = 0;
    if (millis() - lastUpdate >= 20) { 
        lastUpdate = millis();
        
        for (int i = 0; i <= 16; i++) {
            float diff = targetAngles[i] - currentAngles[i];
            
            if (abs(diff) > 0.1) {
                if (diff > 0) {
                    currentAngles[i] += SERVO_SPEED;
                    if (currentAngles[i] > targetAngles[i]) currentAngles[i] = (float)targetAngles[i];
                } else {
                    currentAngles[i] -= SERVO_SPEED;
                    if (currentAngles[i] < targetAngles[i]) currentAngles[i] = (float)targetAngles[i];
                }
                
                if ((int)round(currentAngles[i]) != lastSentAngles[i]) {
                    writeToHardware(i, (int)round(currentAngles[i]));
                }
            }
        }
    }
}
