// PLC_Alarm_Notifier.ino
// MicroLogix 1100 relay output O:0/2 -> PC817 opto -> ESP32 -> buzzer + ntfy push
//
// Wiring (ESP32 side of the PC817 board ONLY - never tie PLC 0V to ESP32 GND):
//   PC817 U1  -> ESP32 GPIO4
//   PC817 G   -> ESP32 GND   (output-side G)
//   Alarm indicator: onboard blue LED (GPIO2) for now
//   (later: Buzzer + -> GPIO23, Buzzer - -> GND, and set BUZZER_PIN = 23)
//
// FIRST RUN: open Serial Monitor at 115200 and toggle the PLC output.
// Watch the "Opto pin = 0/1" lines. If the alarm fires backwards
// (alarm when output is OFF), flip ALARM_ACTIVE_LEVEL below.

#include <WiFi.h>
#include <HTTPClient.h>

// ---------- SETTINGS ----------
const char* WIFI_SSID     = "YOUR_WIFI_NAME";      // 2.4 GHz only
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* NTFY_URL      = "https://YOUR_NTFY_SERVER/YOUR_TOPIC";

const char* ALARM_TEXT    = "Vessel High Level Alarm";
const char* CLEAR_TEXT    = "Vessel High Level - acknowledged / cleared";

const int OPTO_PIN   = 4;    // from PC817 U1
const int BUZZER_PIN = 2;    // onboard blue LED (change to 23 when a buzzer is added)

// PC817 boards usually pull U1 LOW when the input side is energized.
const int ALARM_ACTIVE_LEVEL = LOW;

const unsigned long DEBOUNCE_MS = 100;
// ------------------------------

bool alarmState = false;          // debounced alarm state
int  lastRaw = -1;
unsigned long rawChangedAt = 0;

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.print("Connecting to WiFi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print(" Connected! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println(" FAILED (will retry)");
  }
}

bool sendNtfy(const char* title, const char* message, const char* priority, const char* tags) {
  connectWiFi();
  if (WiFi.status() != WL_CONNECTED) return false;

  for (int attempt = 1; attempt <= 3; attempt++) {
    HTTPClient http;
    http.begin(NTFY_URL);
    http.addHeader("Title", title);
    http.addHeader("Priority", priority);
    http.addHeader("Tags", tags);
    int code = http.POST(message);
    http.end();
    Serial.printf("ntfy attempt %d -> HTTP %d\n", attempt, code);
    if (code == 200) return true;
    delay(1000);
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(OPTO_PIN, INPUT_PULLUP);   // pull-up stops the floating/false-trigger problem
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  connectWiFi();
  Serial.println("System ready - waiting for PLC alarm output");

  // Start in whatever state the PLC is in now (no false alarm on reboot)
  lastRaw = digitalRead(OPTO_PIN);
  alarmState = (lastRaw == ALARM_ACTIVE_LEVEL);
  digitalWrite(BUZZER_PIN, alarmState ? HIGH : LOW);
  Serial.printf("Opto pin = %d at boot, alarm = %s\n", lastRaw, alarmState ? "ON" : "OFF");
}

void loop() {
  int raw = digitalRead(OPTO_PIN);

  if (raw != lastRaw) {
    lastRaw = raw;
    rawChangedAt = millis();
    Serial.printf("Opto pin = %d\n", raw);
  }

  // Only accept a change after it has been steady for DEBOUNCE_MS
  bool newAlarm = (lastRaw == ALARM_ACTIVE_LEVEL);
  if (newAlarm != alarmState && millis() - rawChangedAt >= DEBOUNCE_MS) {
    alarmState = newAlarm;

    if (alarmState) {
      Serial.println(">>> ALARM ON");
      digitalWrite(BUZZER_PIN, HIGH);
      sendNtfy("ENGINE ROOM ALARM", ALARM_TEXT, "urgent", "rotating_light");
    } else {
      Serial.println(">>> ALARM OFF");
      digitalWrite(BUZZER_PIN, LOW);
      sendNtfy("Engine Room", CLEAR_TEXT, "default", "white_check_mark");
    }
  }

  // Keep WiFi alive
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck > 30000) {
    lastCheck = millis();
    connectWiFi();
  }

  delay(10);
}
