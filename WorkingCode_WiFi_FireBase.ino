
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>

// ========== WIFI ==========
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

// ========== DEVICE ==========
// Change DEVICE_ID to 1/2/3/4 as you connect the microcontrollers
#define DEVICE_ID 1 

// ========== SENSOR ==========
#define TRIG_PIN 5
#define ECHO_PIN 18

// ========== THRESHOLDS ==========
const float OCCUPIED_DISTANCE = 100.0;
const float AVAILABLE_DISTANCE = 110.0;

// ========== TIMING ==========
const unsigned long OCCUPANCY_CONFIRM_MS = 30000;
const unsigned long VACANCY_CONFIRM_MS = 10000;
const unsigned long SENSOR_INTERVAL_MS = 1000;
const unsigned long UPLOAD_INTERVAL_MS = 3000;
const unsigned long WIFI_RECONNECT_MS = 10000;

// ========== FIREBASE ==========
String firebaseURL =
"https://parksense-iot-cmt0515-default-rtdb.asia-southeast1.firebasedatabase.app/devices/device"
+ String(DEVICE_ID) + ".json";

// ========== STATE ==========
String parkingStatus = "AVAILABLE";
String detectionState = "IDLE";

bool confirmedOccupied = false;
bool timeSynced = false;

unsigned long occupancyCandidateStart = 0;
unsigned long vacancyCandidateStart = 0;

unsigned long lastSensorRead = 0;
unsigned long lastUpload = 0;
unsigned long lastWiFiAttempt = 0;

float currentDistance = -1;

long long sessionStart = 0;

// ========== SENSOR ==========
float getDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(3);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);

  if (duration == 0) {
    return -1;
  }

  return duration * 0.0343 / 2.0;
}

// ========== TIME ==========
void syncTime() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");

  Serial.print("Syncing clock");

  time_t now = time(nullptr);

  int attempts = 0;

  while (now < 1700000000 && attempts < 20) {
    delay(500);
    Serial.print(".");
    now = time(nullptr);
    attempts++;
  }

  if (now >= 1700000000) {
    timeSynced = true;
    Serial.println("\nClock synchronized!");
  } else {
    timeSynced = false;
    Serial.println("\nClock sync failed.");
  }
}

// ========== OCCUPANCY LOGIC ==========
void processDistance(float distance) {

  if (distance < 0) {
    Serial.println("Invalid sensor reading.");
    return;
  }

  // Already confirmed occupied:
  if (confirmedOccupied) {

    if (distance >= AVAILABLE_DISTANCE) {

      if (vacancyCandidateStart == 0) {
        vacancyCandidateStart = millis();
        Serial.println("Vacancy confirmation started.");
      }

      if (millis() - vacancyCandidateStart >=
          VACANCY_CONFIRM_MS) {

        confirmedOccupied = false;
        parkingStatus = "AVAILABLE";
        detectionState = "IDLE";

        sessionStart = 0;
        occupancyCandidateStart = 0;
        vacancyCandidateStart = 0;

        Serial.println("Parking session ended.");
      }

    } else {
      // The vehicle is still within the occupied zone.
      vacancyCandidateStart = 0;
    }

    return;
  }

  // Not yet confirmed occupied:
  if (distance <= OCCUPIED_DISTANCE) {

    if (occupancyCandidateStart == 0) {
      occupancyCandidateStart = millis();
      detectionState = "PENDING";

      Serial.println("Occupancy confirmation started.");
    }

    if (timeSynced &&
        millis() - occupancyCandidateStart >=
        OCCUPANCY_CONFIRM_MS) {

      confirmedOccupied = true;
      parkingStatus = "OCCUPIED";
      detectionState = "CONFIRMED";

      time_t now = time(nullptr);
      sessionStart = (long long)now * 1000LL;

      Serial.println("OCCUPANCY CONFIRMED!");
      Serial.println("Parking session started.");
    }

  } else {

    // Object did not remain in the occupied zone.
    occupancyCandidateStart = 0;
    detectionState = "IDLE";
    parkingStatus = "AVAILABLE";
  }
}

// ========== FIREBASE ==========
void sendToFirebase() {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi unavailable. Upload skipped.");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure(); // Testing only

  HTTPClient https;
  https.setTimeout(5000);

  if (!https.begin(client, firebaseURL)) {
    Serial.println("Firebase connection failed.");
    return;
  }

  https.addHeader("Content-Type", "application/json");

  String distanceValue =
    (currentDistance >= 0)
    ? String(currentDistance, 1)
    : "null";

  String json = "{";

  json += "\"device_id\":" + String(DEVICE_ID) + ",";
  json += "\"distance\":" + distanceValue + ",";
  json += "\"status\":\"" + parkingStatus + "\",";
  json += "\"detection\":\"" + detectionState + "\",";
  json += "\"confirmed_occupied\":";
  json += confirmedOccupied ? "true," : "false,";
  json += "\"online\":true,";
  json += "\"session_start\":" + String(sessionStart);

  json += "}";

  int response = https.PUT(json);

  Serial.print("Firebase Response: ");
  Serial.println(response);

  if (response > 0) {
    Serial.println(https.getString());
  }

  https.end();
}

// ========== SETUP ==========
void setup() {

  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  digitalWrite(TRIG_PIN, LOW);

  Serial.println("\n===== PARKSENSE SESSION TEST =====");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");

  int attempts = 0;

  while (WiFi.status() != WL_CONNECTED &&
         attempts < 30) {

    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("\nWiFi connected!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());

    syncTime();
  }
}

// ========== LOOP ==========
void loop() {

  // WiFi reconnection
  if (WiFi.status() != WL_CONNECTED &&
      millis() - lastWiFiAttempt >= WIFI_RECONNECT_MS) {

    Serial.println("Reconnecting WiFi...");
    WiFi.disconnect();
    WiFi.begin(ssid, password);

    lastWiFiAttempt = millis();
  }

  // Synchronize clock after reconnecting
  if (WiFi.status() == WL_CONNECTED &&
      !timeSynced) {

    syncTime();
  }

  // Read sensor
  if (millis() - lastSensorRead >= SENSOR_INTERVAL_MS) {

    lastSensorRead = millis();

    currentDistance = getDistance();
    processDistance(currentDistance);

    Serial.println("--------------------------");

    Serial.print("Device ID: ");
    Serial.println(DEVICE_ID);

    Serial.print("Distance: ");
    Serial.print(currentDistance);
    Serial.println(" cm");

    Serial.print("Status: ");
    Serial.println(parkingStatus);

    Serial.print("Detection: ");
    Serial.println(detectionState);

    Serial.print("Confirmed Occupied: ");
    Serial.println(confirmedOccupied);

    if (occupancyCandidateStart != 0 &&
        !confirmedOccupied) {

      Serial.print("Confirmation seconds: ");
      Serial.println(
        (millis() - occupancyCandidateStart) / 1000
      );
    }

    if (confirmedOccupied && sessionStart > 0) {
      Serial.print("Session start (epoch ms): ");
      Serial.println(sessionStart);
    }
  }

  // Firebase upload
  if (millis() - lastUpload >= UPLOAD_INTERVAL_MS) {

    lastUpload = millis();
    sendToFirebase();
  }
}
