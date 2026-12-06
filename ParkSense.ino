/* ParkSense single-slot ESP32 node
   Configure DEVICE_ID (1..4) and Wi-Fi credentials on each board.
   HC-SR04: TRIG GPIO5, ECHO GPIO18 via 1k/2k divider.
   Actuation assumption: GPIO2 status LED, GPIO4 buzzer (external; active HIGH).
   Compact embedded classifier is rule-based TinyML-style inference, NOT a trained model.
*/
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>

#define DEVICE_ID 1                  // change to 2, 3, or 4 on other boards
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* DATABASE_URL = "https://parksense-iot-cmt0515-default-rtdb.asia-southeast1.firebasedatabase.app";

const int TRIG_PIN = 5;
const int ECHO_PIN = 18;
const int STATUS_LED_PIN = 2;         // verify LED availability on your ESP32 board
const int BUZZER_PIN = 4;             // external active buzzer; remove if not installed
const float OCCUPIED_THRESHOLD_CM = 100.0;
const float AVAILABLE_THRESHOLD_CM = 110.0;
const uint32_t OCCUPANCY_CONFIRM_MS = 30000;
const uint32_t VACANCY_CONFIRM_MS = 10000;
const uint32_t SENSOR_INTERVAL_MS = 1000;
const uint32_t UPLOAD_INTERVAL_MS = 3000;
const uint32_t WIFI_RETRY_INTERVAL_MS = 10000;
const uint32_t PULSE_TIMEOUT_US = 30000;
const int WINDOW_SIZE = 8;

float windowDist[WINDOW_SIZE];
int windowCount = 0, windowIndex = 0;
float latestDistance = -1;
String mlDecision = "UNKNOWN";
float mlConfidence = 0;
String confirmedStatus = "AVAILABLE";
String detectionState = "IDLE";
bool confirmedOccupied = false;
uint64_t sessionStartMs = 0;
uint32_t pendingStartMs = 0;
uint32_t lastSensorMs = 0, lastUploadMs = 0, lastWifiAttemptMs = 0;
uint32_t lastActuationMs = 0;
bool timeSynced = false;

String uint64String(uint64_t value) { char buf[24]; snprintf(buf,sizeof(buf),"%llu",(unsigned long long)value); return String(buf); }

uint64_t epochMs() {
  time_t now = time(nullptr);
  if (now < 1700000000) return 0;
  return (uint64_t)now * 1000ULL;
}

float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long duration = pulseIn(ECHO_PIN, HIGH, PULSE_TIMEOUT_US);
  if (duration == 0) return -1;
  float d = duration * 0.0343f / 2.0f;
  if (d < 2.0f || d > 400.0f) return -1;
  return d;
}

void addSample(float d) {
  if (d < 0) return;
  windowDist[windowIndex] = d;
  windowIndex = (windowIndex + 1) % WINDOW_SIZE;
  if (windowCount < WINDOW_SIZE) windowCount++;
}

// Embedded small-model inference: features = mean distance, standard deviation,
// valid window fraction. Decision thresholds are hand-set for this prototype,
// not trained/validated ML weights. Replace with a trained model after collecting data.
void tinyInference() {
  if (windowCount < 4) { mlDecision = "WARMING"; mlConfidence = 0; return; }
  float mean = 0;
  for (int i=0;i<windowCount;i++) mean += windowDist[i];
  mean /= windowCount;
  float variance = 0;
  for (int i=0;i<windowCount;i++) variance += (windowDist[i]-mean)*(windowDist[i]-mean);
  float sd = sqrtf(variance/windowCount);
  float validFraction = (float)windowCount/WINDOW_SIZE;
  // Simple compact classifier with stability confidence.
  if (validFraction < 0.5f || sd > 25.0f) { mlDecision="UNCERTAIN"; mlConfidence=0.50; }
  else if (mean <= OCCUPIED_THRESHOLD_CM) { mlDecision="OCCUPIED"; mlConfidence= min(0.99f, 0.70f + (OCCUPIED_THRESHOLD_CM-mean)/200.0f); }
  else if (mean >= AVAILABLE_THRESHOLD_CM) { mlDecision="AVAILABLE"; mlConfidence= min(0.99f, 0.70f + (mean-AVAILABLE_THRESHOLD_CM)/200.0f); }
  else { mlDecision="UNCERTAIN"; mlConfidence=0.50; }
}

void actuateTransition(bool occupied) {
  digitalWrite(STATUS_LED_PIN, occupied ? HIGH : LOW);
  // Short audible confirmation only on confirmed transitions (not continuous alarm).
  digitalWrite(BUZZER_PIN, HIGH); delay(120); digitalWrite(BUZZER_PIN, LOW);
  lastActuationMs = millis();
}

void evaluateState() {
  if (mlDecision != "OCCUPIED" && mlDecision != "AVAILABLE") { detectionState="IDLE"; return; }
  bool candidateOccupied = (mlDecision == "OCCUPIED");
  if (candidateOccupied == confirmedOccupied) { detectionState="IDLE"; pendingStartMs=0; return; }
  if (pendingStartMs == 0) pendingStartMs=millis();
  detectionState="PENDING";
  uint32_t required = candidateOccupied ? OCCUPANCY_CONFIRM_MS : VACANCY_CONFIRM_MS;
  if (millis()-pendingStartMs >= required) {
    confirmedOccupied=candidateOccupied;
    confirmedStatus=confirmedOccupied ? "OCCUPIED" : "AVAILABLE";
    detectionState="CONFIRMED";
    if (confirmedOccupied) sessionStartMs=epochMs(); else sessionStartMs=0;
    actuateTransition(confirmedOccupied);
    pendingStartMs=0;
  }
}

void syncClock() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  for (int i=0;i<10;i++) { if (epochMs()>0) { timeSynced=true; return; } delay(500); }
  timeSynced=false;
}

void connectWifi() {
  WiFi.mode(WIFI_STA); WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiAttemptMs=millis();
}

void uploadFirebase() {
  if (WiFi.status()!=WL_CONNECTED || epochMs()==0) return;
  WiFiClientSecure client; client.setInsecure(); // prototype only; use certificate validation for production
  HTTPClient https;
  String url=String(DATABASE_URL)+"/devices/device"+String(DEVICE_ID)+".json";
  if (!https.begin(client,url)) return;
  https.addHeader("Content-Type","application/json");
  uint64_t now=epochMs();
  String payload="{\"device_id\":"+String(DEVICE_ID)+
    ",\"distance\":"+(latestDistance<0?String("null"):String(latestDistance,1))+
    ",\"status\":\""+confirmedStatus+"\",\"detection\":\""+detectionState+"\",\"confirmed_occupied\":"+(confirmedOccupied?"true":"false")+
    ",\"online\":true,\"last_seen\":"+uint64String(now)+
    ",\"session_start\":"+uint64String(confirmedOccupied?sessionStartMs:0)+
    ",\"ml_label\":\""+mlDecision+"\",\"ml_confidence\":"+String(mlConfidence,2)+"}";
  https.PUT(payload); https.end();
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN,OUTPUT); pinMode(ECHO_PIN,INPUT);
  pinMode(STATUS_LED_PIN,OUTPUT); pinMode(BUZZER_PIN,OUTPUT);
  digitalWrite(STATUS_LED_PIN,LOW); digitalWrite(BUZZER_PIN,LOW);
  connectWifi();
}

void loop() {
  uint32_t now=millis();
  if (WiFi.status()!=WL_CONNECTED && now-lastWifiAttemptMs>=WIFI_RETRY_INTERVAL_MS) connectWifi();
  if (WiFi.status()==WL_CONNECTED && !timeSynced) { syncClock(); }
  if (now-lastSensorMs>=SENSOR_INTERVAL_MS) {
    lastSensorMs=now; latestDistance=readDistanceCm(); addSample(latestDistance); tinyInference(); evaluateState();
    Serial.printf("Slot %d | distance %.1f | ML %s %.2f | state %s | %s\n",DEVICE_ID,latestDistance,mlDecision.c_str(),mlConfidence,confirmedStatus.c_str(),detectionState.c_str());
  }
  if (now-lastUploadMs>=UPLOAD_INTERVAL_MS) { lastUploadMs=now; uploadFirebase(); }
  delay(10);
}
