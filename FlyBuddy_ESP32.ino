/*
 *  Description:
 *  FlyBuddy - AI飞行陪伴机器人 (ESP32-S3 固件)
 *  基于 PRD V1 需求整理，适配气球飞行控制
 *
 *  核心功能：
 *  1. WiFi 无线通信（HTTP + WebSocket）
 *  2. 飞行控制（推进电机 + 方向舵机）
 *  3. AI语音交互（百度 STT/TTS + Coze LLM）
 *  4. 状态回传与指令解析
 *
 *  Hardware Pinout (硬件接线速查表):
 *  --------------------------------------------------------------------------------------
 *  1. 推进电机 (Motor A/B - 控制前进/后退):
 *     MotorA: IN1->GPIO 42, IN2->GPIO 41, PWM->GPIO 40
 *     MotorB: IN1->GPIO 39, IN2->GPIO 38, PWM->GPIO 48
 *
 *  2. 方向舵机 (Servo - 控制左右转向):
 *     SIG -> GPIO 15
 *
 *  3. 麦克风 (INMP441 - I2S0):
 *     SCK -> GPIO 4
 *     WS  -> GPIO 5
 *     SD  -> GPIO 6
 *
 *  4. 功放 (MAX98357A - I2S1):
 *     BCLK -> GPIO 8
 *     LRC  -> GPIO 16
 *     DIN  -> GPIO 7
 *
 *  5. LED状态灯:
 *     RED   -> GPIO 2
 *     GREEN -> GPIO 3
 *  ======================================================================================
 */

#include <string.h>
#include <driver/i2s.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include <UrlEncode.h>

// =============================================================
//               PART 1: 用户配置区域 (User Configuration)
// =============================================================

// [WiFi 设置]
const char* ssid     = "realme GT Neo2";
const char* password = "88888888";

// [网络配置]
#define HTTP_PORT      80
#define WEBSOCKET_PORT 81

// [百度智能云 API 配置]
// 用于语音识别(STT)和语音合成(TTS)
// 获取地址: `https://console.bce.baidu.com/ai/`
const char* baidu_api_key    = "IykhTIfxx3G00Faw3C6rosp2";
const char* baidu_secret_key = "DUmuE3SKrTN5JlYp49rkErX4mGbagrBR";
String baidu_access_token = "";

// [Coze (扣子) API 配置]
// 用于大模型对话逻辑
// 获取地址: `https://www.coze.cn/`
const String coze_apiKey = "pat_p03yOJtVpoouFuuKYEZGzqzubh3EEh41Xf5ZgHCFc1S2suuOcjKgpclUjkqeCQ1i";
const String botId       = "7611992398851391507";

// =============================================================
//               PART 2: 硬件引脚定义 (Hardware Pins)
// =============================================================

// --- 推进电机 (TB6612) ---
#define PIN_MOTORA_IN1 42
#define PIN_MOTORA_IN2 41
#define PIN_MOTORA_PWM 40

#define PIN_MOTORB_IN1 39
#define PIN_MOTORB_IN2 38
#define PIN_MOTORB_PWM 48

// --- 方向舵机 ---
#define PIN_SERVO      15

// --- 麦克风 (I2S Input) ---
#define INMP441_WS  5
#define INMP441_SCK 4
#define INMP441_SD  6

// --- 功放 (I2S Output) ---
#define MAX98357_LRC  16
#define MAX98357_BCLK 8
#define MAX98357_DIN  7

// --- 状态LED ---
#define LED_RED   2
#define LED_GREEN 3

// =============================================================
//               PART 3: 全局变量与系统参数
// =============================================================

// 网络服务对象
WebServer server(HTTP_PORT);
WebSocketsServer webSocket = WebSocketsServer(WEBSOCKET_PORT);

// 系统运行状态机
enum SystemMode {
  MODE_IDLE,        // 待机状态
  MODE_REMOTE_CTRL, // 远程遥控模式
  MODE_VOICE_AI     // AI语音交互模式
};
SystemMode currentMode = MODE_IDLE;

// -------- 飞行控制变量 --------
struct FlightControl {
  float throttle;       // 油门 (-1.0 ~ 1.0, 负=后退, 正=前进)
  float steering;       // 转向 (-1.0 ~ 1.0, 负=左, 正=右)
  bool  isHovering;     // 悬停标记
};
FlightControl flightCmd = {0, 0, false};

// 缓启动/缓停止参数
float currentThrottle = 0;
float currentSteering = 0;
#define RAMP_INTERVAL    10    // 更新周期 (ms)
#define RAMP_THROTTLE_STEP 0.05  // 油门变化步进
#define RAMP_STEERING_STEP 0.1   // 转向变化步进

unsigned long lastRampTime = 0;

// -------- AI对话变量 --------
bool voiceTrigger = false;
String lastUserInput = "";
String aiResponse = "";

// -------- 系统状态 --------
bool wifiConnected = false;
unsigned long lastHeartbeat = 0;
#define HEARTBEAT_INTERVAL 1000  // 心跳间隔 (ms)

// =============================================================
//               PART 4: 函数声明
// =============================================================

void initHardware();
void initWiFi();
void initWebServer();
void initWebSocket();
void handleWebSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length);

void updateFlightControl();
void setMotorSpeed(int in1Pin, int in2Pin, int pwmPin, float speed);
void setServoAngle(float angle);

void processCommand(String cmd);
void sendStatus();

String getBaiduToken();
String baiduSTT(String audioData);
String baiduTTS(String text);
String cozeChat(String message);

void blinkLED(int pin, int times, int delayMs);

// =============================================================
//               PART 5: 初始化函数
// =============================================================

void setup() {
  Serial.begin(115200);
  Serial.println("\n\n=== FlyBuddy AI Flight Robot Starting ===");

  initHardware();
  initWiFi();
  initWebServer();
  initWebSocket();

  getBaiduToken();

  currentMode = MODE_IDLE;
  blinkLED(LED_GREEN, 3, 200);

  Serial.println("[System] Ready! Waiting for commands...");
}

void initHardware() {
  Serial.println("[HW] Initializing hardware...");

  // 电机引脚
  pinMode(PIN_MOTORA_IN1, OUTPUT);
  pinMode(PIN_MOTORA_IN2, OUTPUT);
  pinMode(PIN_MOTORA_PWM, OUTPUT);

  pinMode(PIN_MOTORB_IN1, OUTPUT);
  pinMode(PIN_MOTORB_IN2, OUTPUT);
  pinMode(PIN_MOTORB_PWM, OUTPUT);

  // 舵机引脚
  pinMode(PIN_SERVO, OUTPUT);

  // LED引脚
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);

  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, HIGH);

  // 初始化所有电机停止
  setMotorSpeed(PIN_MOTORA_IN1, PIN_MOTORA_IN2, PIN_MOTORA_PWM, 0);
  setMotorSpeed(PIN_MOTORB_IN1, PIN_MOTORB_IN2, PIN_MOTORB_PWM, 0);
  setServoAngle(0);  // 舵机归中

  Serial.println("[HW] Hardware initialized OK");
}

void initWiFi() {
  Serial.printf("[WiFi] Connecting to %s ...\n", ssid);

  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
    blinkLED(LED_RED, 1, 100);
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
    digitalWrite(LED_RED, LOW);
  } else {
    Serial.println("\n[WiFi] Failed to connect!");
    digitalWrite(LED_RED, HIGH);
  }
}

void initWebServer() {
  server.on("/", HTTP_GET, []() {
    String html = "<html><head><title>FlyBuddy Control</title></head><body>"
                  "<h1>FlyBuddy AI Robot</h1>"
                  "<p>Mode: " + String(currentMode == MODE_IDLE ? "IDLE" : currentMode == MODE_REMOTE_CTRL ? "REMOTE" : "VOICE_AI") + "</p>"
                  "<button onclick=\"fetch('/cmd?forward')\">Forward</button>"
                  "<button onclick=\"fetch('/cmd?backward')\">Backward</button>"
                  "<button onclick=\"fetch('/cmd?left')\">Left</button>"
                  "<button onclick=\"fetch('/cmd?right')\">Right</button>"
                  "<button onclick=\"fetch('/cmd?hover')\">Hover</button>"
                  "<button onclick=\"fetch('/cmd?stop')\">Stop</button>"
                  "<button onclick=\"fetch('/cmd?voice')\">Voice Mode</button>"
                  "</body></html>";
    server.send(200, "text/html", html);
  });

  server.on("/cmd", HTTP_GET, []() {
    if (server.hasArg("forward")) processCommand("forward");
    else if (server.hasArg("backward")) processCommand("backward");
    else if (server.hasArg("left")) processCommand("left");
    else if (server.hasArg("right")) processCommand("right");
    else if (server.hasArg("hover")) processCommand("hover");
    else if (server.hasArg("stop")) processCommand("stop");
    else if (server.hasArg("voice")) processCommand("voice");
    server.send(200, "text/plain", "OK");
  });

  server.on("/status", HTTP_GET, []() {
    StaticJsonDocument<256> doc;
    doc["mode"] = currentMode;
    doc["throttle"] = flightCmd.throttle;
    doc["steering"] = flightCmd.steering;
    doc["wifi"] = wifiConnected;
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  });

  server.begin();
  Serial.printf("[HTTP] Server started on port %d\n", HTTP_PORT);
}

void initWebSocket() {
  webSocket.begin();
  webSocket.onEvent(handleWebSocketEvent);
  Serial.printf("[WS] WebSocket server started on port %d\n", WEBSOCKET_PORT);
}

// =============================================================
//               PART 6: 主循环
// =============================================================

void loop() {
  server.handleClient();
  webSocket.loop();

  if (millis() - lastRampTime >= RAMP_INTERVAL) {
    updateFlightControl();
    lastRampTime = millis();
  }

  if (millis() - lastHeartbeat >= HEARTBEAT_INTERVAL) {
    sendStatus();
    lastHeartbeat = millis();
  }
}

// =============================================================
//               PART 7: 飞行控制核心
// =============================================================

void updateFlightControl() {
  // 油门缓变
  if (currentThrottle < flightCmd.throttle) {
    currentThrottle = min(currentThrottle + RAMP_THROTTLE_STEP, flightCmd.throttle);
  } else if (currentThrottle > flightCmd.throttle) {
    currentThrottle = max(currentThrottle - RAMP_THROTTLE_STEP, flightCmd.throttle);
  }

  // 转向缓变
  if (currentSteering < flightCmd.steering) {
    currentSteering = min(currentSteering + RAMP_STEERING_STEP, flightCmd.steering);
  } else if (currentSteering > flightCmd.steering) {
    currentSteering = max(currentSteering - RAMP_STEERING_STEP, flightCmd.steering);
  }

  // 应用到硬件
  if (flightCmd.isHovering || (fabs(currentThrottle) < 0.01 && fabs(currentSteering) < 0.01)) {
    setMotorSpeed(PIN_MOTORA_IN1, PIN_MOTORA_IN2, PIN_MOTORA_PWM, 0);
    setMotorSpeed(PIN_MOTORB_IN1, PIN_MOTORB_IN2, PIN_MOTORB_PWM, 0);
    setServoAngle(0);
  } else {
    // 差速转向逻辑
    float leftMotor  = currentThrottle - currentSteering * 0.5;
    float rightMotor = currentThrottle + currentSteering * 0.5;

    // 限幅
    leftMotor = constrain(leftMotor, -1.0, 1.0);
    rightMotor = constrain(rightMotor, -1.0, 1.0);

    setMotorSpeed(PIN_MOTORA_IN1, PIN_MOTORA_IN2, PIN_MOTORA_PWM, leftMotor);
    setMotorSpeed(PIN_MOTORB_IN1, PIN_MOTORB_IN2, PIN_MOTORB_PWM, rightMotor);
    setServoAngle(currentSteering * 90);  // -90 ~ +90 度
  }
}

void setMotorSpeed(int in1Pin, int in2Pin, int pwmPin, float speed) {
  speed = constrain(speed, -1.0, 1.0);

  if (speed > 0.01) {
    digitalWrite(in1Pin, HIGH);
    digitalWrite(in2Pin, LOW);
    analogWrite(pwmPin, (int)(speed * 255));
  } else if (speed < -0.01) {
    digitalWrite(in1Pin, LOW);
    digitalWrite(in2Pin, HIGH);
    analogWrite(pwmPin, (int)(-speed * 255));
  } else {
    digitalWrite(in1Pin, LOW);
    digitalWrite(in2Pin, LOW);
    analogWrite(pwmPin, 0);
  }
}

void setServoAngle(float angle) {
  angle = constrain(angle, -90, 90);
  int pulseWidth = map(angle, -90, 90, 1000, 2000);  // SG90舵机脉宽
  // TODO: 使用 ESP32Servo 库或手动 PWM 实现
  // servo.writeMicroseconds(pulseWidth);
}

// =============================================================
//               PART 8: 指令处理与通信
// =============================================================

void processCommand(String cmd) {
  Serial.printf("[CMD] Received: %s\n", cmd.c_str());

  if (cmd == "forward") {
    flightCmd.throttle = 0.6;
    flightCmd.steering = 0;
    flightCmd.isHovering = false;
    currentMode = MODE_REMOTE_CTRL;
  }
  else if (cmd == "backward") {
    flightCmd.throttle = -0.4;
    flightCmd.steering = 0;
    flightCmd.isHovering = false;
    currentMode = MODE_REMOTE_CTRL;
  }
  else if (cmd == "left") {
    flightCmd.throttle = 0.3;
    flightCmd.steering = -0.8;
    flightCmd.isHovering = false;
    currentMode = MODE_REMOTE_CTRL;
  }
  else if (cmd == "right") {
    flightCmd.throttle = 0.3;
    flightCmd.steering = 0.8;
    flightCmd.isHovering = false;
    currentMode = MODE_REMOTE_CTRL;
  }
  else if (cmd == "hover") {
    flightCmd.throttle = 0;
    flightCmd.steering = 0;
    flightCmd.isHovering = true;
    currentMode = MODE_REMOTE_CTRL;
  }
  else if (cmd == "stop") {
    flightCmd.throttle = 0;
    flightCmd.steering = 0;
    flightCmd.isHovering = false;
    currentMode = MODE_IDLE;
  }
  else if (cmd == "voice") {
    currentMode = MODE_VOICE_AI;
    voiceTrigger = true;
  }

  StaticJsonDocument<128> doc;
  doc["cmd"] = cmd;
  doc["status"] = "OK";
  String response;
  serializeJson(doc, response);
  webSocket.broadcastTXT(response);
}

void handleWebSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  switch(type) {
    case WStype_DISCONNECTED:
      Serial.printf("[WS] Client #%u disconnected\n", num);
      break;

    case WStype_CONNECTED: {
      IPAddress ip = webSocket.remoteIP(num);
      Serial.printf("[WS] Client #%u connected from %d.%d.%d.%d\n",
                    ip[0], ip[1], ip[2], ip[3]);
      sendStatus();
      break;
    }

    case WStype_TEXT: {
      String message = (char*)payload;
      Serial.printf("[WS] Client #%u: %s\n", num, message.c_str());

      StaticJsonDocument<256> doc;
      DeserializationError error = deserializeJson(doc, message);

      if (!error) {
        String cmd = doc["cmd"] | "";
        if (cmd.length() > 0) {
          if (doc.containsKey("throttle")) {
            flightCmd.throttle = doc["throttle"].as<float>();
            flightCmd.steering = doc["steering"] | 0.0f;
            flightCmd.isHovering = false;
            currentMode = MODE_REMOTE_CTRL;
          } else {
            processCommand(cmd);
          }
        }
      }
      break;
    }

    default:
      break;
  }
}

void sendStatus() {
  StaticJsonDocument<256> doc;
  doc["type"] = "status";
  doc["mode"] = currentMode;
  doc["throttle"] = currentThrottle;
  doc["steering"] = currentSteering;
  doc["hover"] = flightCmd.isHovering;
  doc["uptime"] = millis() / 1000;

  String response;
  serializeJson(doc, response);
  webSocket.broadcastTXT(response);
}

// =============================================================
//               PART 9: AI 服务集成
// =============================================================

String getBaiduToken() {
  HTTPClient http;
  String url = "https://aip.baidubce.com/oauth/2.0/token?grant_type=client_credentials"
               "&client_id=" + String(baidu_api_key) +
               "&client_secret=" + String(baidu_secret_key);

  http.begin(url);
  http.setTimeout(5000);
  int httpCode = http.GET();

  if (httpCode == 200) {
    String payload = http.getString();
    StaticJsonDocument<512> doc;
    deserializeJson(doc, payload);
    baidu_access_token = doc["access_token"].as<String>();
    Serial.println("[BAIDU] Token obtained OK");
  } else {
    Serial.printf("[BAIDU] Token error: %d\n", httpCode);
  }

  http.end();
  return baidu_access_token;
}

String baiduSTT(String audioData) {
  // TODO: 实现语音识别逻辑
  // 参考: https://ai.baidu.com/tech/speech/asr
  return "";
}

String baiduTTS(String text) {
  if (baidu_access_token.length() == 0) {
    getBaiduToken();
  }

  HTTPClient http;
  String url = "https://tsn.baidu.com/text2audio?tex=" + urlEncode(text) +
               "&tok=" + baidu_access_token +
               "&cuid=FlyBuddy&ctp=1&lan=zh&spd=5&pit=5&vol=5&per=0";

  http.begin(url);
  int httpCode = http.GET();

  if (httpCode == 200) {
    WiFiClient *stream = http.getStreamPtr();
    // TODO: 通过 I2S 输出音频到功放
  }

  http.end();
  return "";
}

String cozeChat(String message) {
  HTTPClient http;
  String url = "https://api.coze.cn/v3/chat";

  String jsonPayload = "{\"bot_id\":" + botId +
                       ",\"user_id\":\"flybuddy_user\"" +
                       ",\"stream\":false" +
                       ",\"messages\":[{\"role\":\"user\",\"content\":\"" + message + "\"}]}";

  http.begin(url);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", "Bearer " + coze_apiKey);

  int httpCode = http.POST(jsonPayload);

  if (httpCode == 200) {
    String payload = http.getString();
    StaticJsonDocument<2048> doc;
    deserializeJson(doc, payload);

    String response = doc["msg"];
    Serial.printf("[COZE] AI: %s\n", response.c_str());
    return response;
  } else {
    Serial.printf("[COZE] Error: %d\n", httpCode);
    return "";
  }

  http.end();
}

// =============================================================
//               PART 10: 辅助功能
// =============================================================

void blinkLED(int pin, int times, int delayMs) {
  for (int i = 0; i < times; i++) {
    digitalWrite(pin, HIGH);
    delay(delayMs);
    digitalWrite(pin, LOW);
    delay(delayMs);
  }
}
