
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include <DHT.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

// =====================================================
// LEA ACTIVITY 7
// DHT11 + PIR + TWO INDEPENDENT LEDs
// FIREBASE EMAIL/PASSWORD AUTHENTICATION
// WIFI MANAGER + LITTLEFS WEB SERVER
// =====================================================

// ---------------- FIREBASE CONFIG ----------------

#define API_KEY "AIzaSyDwL0Xf3YArAz_bW1ntZV7xWzgsxxyO82g"

#define DATABASE_URL \
"https://leaa-16562-default-rtdb.europe-west1.firebasedatabase.app"

#define USER_EMAIL "leacanomahilum@gmail.com"
#define USER_PASSWORD "Lea12345.@"


// ---------------- HARDWARE PINS ----------------

#define DHT_PIN 4
#define DHT_TYPE DHT11

#define PIR_PIN 27
#define LED1_PIN 25
#define LED2_PIN 26

// Direct LEDs: HIGH = ON, LOW = OFF
#define LED_ON HIGH
#define LED_OFF LOW

#define PIR_ACTIVE HIGH


// ---------------- WIFI MANAGER ----------------

#define AP_NAME "lea esp"

Preferences preferences;
WebServer server(80);
DHT dht(DHT_PIN, DHT_TYPE);

String savedSSID = "";
String savedPassword = "";

bool wifiPortalStarted = false;
bool webServerStarted = false;


// ---------------- FIREBASE ----------------

WiFiClientSecure ssl_client;

using AsyncClient = AsyncClientClass;

AsyncClient aClient(ssl_client);

UserAuth user_auth(
  API_KEY,
  USER_EMAIL,
  USER_PASSWORD,
  3000
);

FirebaseApp app;
RealtimeDatabase Database;

bool firebaseInitialized = false;


// ---------------- SENSOR VALUES ----------------

float temperature = 0;
float humidity = 0;


// ---------------- PIR VARIABLES ----------------

bool motionDetected = false;


// ---------------- LED VARIABLES ----------------

bool manualLED1 = false;
bool manualLED2 = false;

bool actualLED1 = false;
bool actualLED2 = false;

bool previousLED1Status = false;
bool previousLED2Status = false;

bool led1StatusUploaded = false;
bool led2StatusUploaded = false;


// ---------------- TIMERS ----------------

unsigned long lastSensorUpload = 0;
unsigned long lastFirebaseCheck = 0;

const unsigned long SENSOR_INTERVAL = 10000;
const unsigned long FIREBASE_INTERVAL = 1000;


// =====================================================
// CONTENT TYPE
// =====================================================

String getContentType(String filename) {

  if (filename.endsWith(".html")) return "text/html";
  if (filename.endsWith(".css")) return "text/css";
  if (filename.endsWith(".js")) return "application/javascript";
  if (filename.endsWith(".json")) return "application/json";
  if (filename.endsWith(".png")) return "image/png";
  if (filename.endsWith(".jpg")) return "image/jpeg";
  if (filename.endsWith(".ico")) return "image/x-icon";

  return "text/plain";
}


// =====================================================
// SERVE LITTLEFS FILES
// =====================================================

void serveFile(String path) {

  if (path == "/") {
    path = "/index.html";
  }

  if (!LittleFS.exists(path)) {

    server.send(
      404,
      "text/plain",
      "File not found: " + path
    );

    return;
  }

  File file = LittleFS.open(path, "r");

  if (!file) {

    server.send(
      500,
      "text/plain",
      "Unable to open file."
    );

    return;
  }

  server.streamFile(file, getContentType(path));
  file.close();
}


// =====================================================
// START WEB SERVER ONLY ONCE
// =====================================================

void startServer() {

  if (webServerStarted) return;

  server.begin();
  webServerStarted = true;

  Serial.println("[WEB SERVER] Started.");
}


// =====================================================
// SAVE WIFI CREDENTIALS
// =====================================================

void saveWiFiCredentials() {

  String newSSID = server.arg("ssid");

  // Accept both "password" and "pass"
  String newPassword = "";

  if (server.hasArg("password")) {
    newPassword = server.arg("password");
  } else if (server.hasArg("pass")) {
    newPassword = server.arg("pass");
  }

  newSSID.trim();

  if (newSSID.length() == 0) {

    server.send(
      400,
      "text/plain",
      "WiFi name cannot be empty."
    );

    return;
  }

  Serial.println();
  Serial.println("[WIFI MANAGER] Saving credentials...");

  preferences.begin("lea-wifi", false);

  preferences.putString("ssid", newSSID);
  preferences.putString("password", newPassword);

  preferences.end();

  server.send(
    200,
    "text/html",
    "<!DOCTYPE html>"
    "<html><head>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>WiFi Saved</title>"
    "<style>"
    "body{background:#0b1220;color:#eaf2ff;font-family:Arial;"
    "display:flex;justify-content:center;align-items:center;"
    "min-height:100vh;text-align:center;padding:20px}"
    ".box{background:#111d31;padding:30px;border-radius:18px}"
    "h2{color:#5ee7ff}"
    "</style></head><body>"
    "<div class='box'>"
    "<h2>WiFi Saved Successfully!</h2>"
    "<p>ESP32 is restarting and connecting to your WiFi.</p>"
    "<p>Please wait, then check the Arduino Serial Monitor "
    "for the new IP address.</p>"
    "</div></body></html>"
  );

  Serial.println("[WIFI MANAGER] Credentials saved.");
  Serial.println("[SYSTEM] Restarting ESP32...");

  delay(2000);
  ESP.restart();
}


// =====================================================
// WIFI PORTAL SERVER
// AP MODE ONLY
// =====================================================

void setupWiFiPortalServer() {

  server.on("/", HTTP_GET, []() {
    serveFile("/wifi.html");
  });

  server.on("/wifi.html", HTTP_GET, []() {
    serveFile("/wifi.html");
  });

  server.on("/save", HTTP_POST, []() {
    saveWiFiCredentials();
  });

  server.on("/favicon.ico", HTTP_GET, []() {
    server.send(204, "text/plain", "");
  });

  server.onNotFound([]() {

    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
  });

  startServer();

  Serial.println("[WIFI MANAGER] Configuration page ready.");
}


// =====================================================
// MAIN WEBSITE SERVER
// STA MODE ONLY
// =====================================================

void setupWebServer() {

  server.on("/", HTTP_GET, []() {
    serveFile("/index.html");
  });

  server.on("/index.html", HTTP_GET, []() {
    serveFile("/index.html");
  });

  server.on("/style.css", HTTP_GET, []() {
    serveFile("/style.css");
  });

  server.on("/app.js", HTTP_GET, []() {
    serveFile("/app.js");
  });

  server.on("/change-wifi", HTTP_GET, []() {
    serveFile("/wifi.html");
  });

  server.on("/wifi.html", HTTP_GET, []() {
    serveFile("/wifi.html");
  });

  server.on("/save", HTTP_POST, []() {
    saveWiFiCredentials();
  });

  // Current motion and LED status
  server.on("/led-status", HTTP_GET, []() {

    String json = "{";

    json += "\"motionDetected\":";
    json += motionDetected ? "true" : "false";

    json += ",\"LED1\":";
    json += actualLED1 ? "true" : "false";

    json += ",\"LED2\":";
    json += actualLED2 ? "true" : "false";

    json += "}";

    server.send(
      200,
      "application/json",
      json
    );
  });

  server.on("/favicon.ico", HTTP_GET, []() {
    server.send(204, "text/plain", "");
  });

  server.onNotFound([]() {

    String path = server.uri();

    if (LittleFS.exists(path)) {
      serveFile(path);
    } else {
      server.send(404, "text/plain", "Page not found.");
    }
  });

  startServer();
}


// =====================================================
// START WIFI MANAGER ACCESS POINT
// =====================================================

void startWiFiPortal() {

  if (wifiPortalStarted) return;

  wifiPortalStarted = true;

  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);

  // Open WiFi AP without password
  bool apStarted = WiFi.softAP(AP_NAME);

  Serial.println();
  Serial.println("==================================");
  Serial.println("[WIFI MANAGER] ACCESS POINT MODE");
  Serial.println("==================================");

  if (apStarted) {

    Serial.println("[WIFI MANAGER] AP started.");

    Serial.print("[WIFI MANAGER] WiFi name: ");
    Serial.println(AP_NAME);

    Serial.println("[WIFI MANAGER] Password: NONE");

    Serial.print("[WIFI MANAGER] Open Chrome: http://");
    Serial.println(WiFi.softAPIP());

  } else {

    Serial.println("[WIFI MANAGER] AP start failed.");
  }

  setupWiFiPortalServer();
}


// =====================================================
// CONNECT TO SAVED WIFI
// =====================================================

bool connectToSavedWiFi() {

  preferences.begin("lea-wifi", true);

  savedSSID = preferences.getString("ssid", "");
  savedPassword = preferences.getString("password", "");

  preferences.end();

  if (savedSSID.length() == 0) {

    Serial.println("[WIFI] No saved WiFi credentials.");

    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);

  WiFi.begin(
    savedSSID.c_str(),
    savedPassword.c_str()
  );

  Serial.println();
  Serial.print("[WIFI] Connecting to: ");
  Serial.println(savedSSID);

  unsigned long startAttempt = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startAttempt < 20000
  ) {

    delay(500);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("[WIFI] Connected successfully!");

    Serial.print("[WIFI] New ESP32 IP Address: ");
    Serial.println(WiFi.localIP());

    return true;
  }

  Serial.println("[WIFI] Connection failed.");

  return false;
}


// =====================================================
// FIREBASE INITIALIZATION
// =====================================================

void initializeFirebase() {

  if (firebaseInitialized) return;

  if (WiFi.status() != WL_CONNECTED) return;

  ssl_client.setInsecure();

  Serial.println();
  Serial.println("[FIREBASE] Initializing authentication...");

  initializeApp(
    aClient,
    app,
    getAuth(user_auth)
  );

  app.getApp<RealtimeDatabase>(Database);

  Database.url(DATABASE_URL);

  firebaseInitialized = true;

  Serial.println("[FIREBASE] Initialization submitted.");
}


// =====================================================
// FIREBASE BOOLEAN WRITE
// =====================================================

bool writeFirebaseBool(String path, bool value) {

  if (!app.ready()) return false;

  bool result = Database.set<bool>(
    aClient,
    path,
    value
  );

  if (result) {

    Serial.print("[FIREBASE WRITE] ");
    Serial.print(path);
    Serial.print(" = ");
    Serial.println(value ? "true" : "false");

    return true;
  }

  Serial.print("[FIREBASE WRITE ERROR] ");
  Serial.print(path);
  Serial.print(" | ");

  Serial.println(aClient.lastError().message());

  return false;
}


// =====================================================
// FIREBASE BOOLEAN READ
// =====================================================

bool readFirebaseBool(String path, bool &value) {

  if (!app.ready()) return false;

  bool result = Database.get<bool>(
    aClient,
    path
  );

  if (aClient.lastError().code() != 0) {

    Serial.print("[FIREBASE READ ERROR] ");
    Serial.print(path);
    Serial.print(" | ");

    Serial.println(aClient.lastError().message());

    return false;
  }

  value = result;

  return true;
}


// =====================================================
// LED OUTPUT LOGIC
// =====================================================

void applyLedOutputs() {

  // Motion forces BOTH LEDs ON.
  // Without motion, manual controls are independent.

  actualLED1 = motionDetected || manualLED1;
  actualLED2 = motionDetected || manualLED2;

  digitalWrite(
    LED1_PIN,
    actualLED1 ? LED_ON : LED_OFF
  );

  digitalWrite(
    LED2_PIN,
    actualLED2 ? LED_ON : LED_OFF
  );

  if (!app.ready()) return;

  // Upload LED1 status when changed
  if (
    !led1StatusUploaded ||
    previousLED1Status != actualLED1
  ) {

    if (
      writeFirebaseBool(
        "/LED_Status/LED1",
        actualLED1
      )
    ) {

      previousLED1Status = actualLED1;
      led1StatusUploaded = true;
    }
  }

  // Upload LED2 status when changed
  if (
    !led2StatusUploaded ||
    previousLED2Status != actualLED2
  ) {

    if (
      writeFirebaseBool(
        "/LED_Status/LED2",
        actualLED2
      )
    ) {

      previousLED2Status = actualLED2;
      led2StatusUploaded = true;
    }
  }
}


// =====================================================
// PIR MOTION DETECTION
// DIRECT READING LIKE KIM
// NO EXTRA SOFTWARE WARM-UP OR STABILITY DELAY
// =====================================================

void readPirSensor() {

  bool currentMotion =
    (digitalRead(PIR_PIN) == PIR_ACTIVE);

  // Process only when the PIR state changes
  if (currentMotion != motionDetected) {

    motionDetected = currentMotion;

    Serial.println();

    if (motionDetected) {

      Serial.println("[PIR] MOTION DETECTED!");
      Serial.println("[PIR] Both LEDs will turn ON.");

    } else {

      Serial.println("[PIR] NO MOTION.");
      Serial.println("[PIR] Returning to manual LED settings.");
    }

    // Apply LED outputs immediately
    applyLedOutputs();

    // Update Firebase motion status
    if (app.ready()) {

      writeFirebaseBool(
        "/Motion_Status/detected",
        motionDetected
      );
    }
  }
}


// =====================================================
// FIREBASE MANUAL LED COMMANDS
// =====================================================

void checkFirebaseLedCommands() {

  if (!app.ready()) return;

  bool receivedLED1;
  bool receivedLED2;

  bool led1Read = readFirebaseBool(
    "/LED_Control/LED1",
    receivedLED1
  );

  bool led2Read = readFirebaseBool(
    "/LED_Control/LED2",
    receivedLED2
  );

  bool changed = false;

  if (led1Read && receivedLED1 != manualLED1) {

    manualLED1 = receivedLED1;
    changed = true;

    Serial.print("[MANUAL LED1] ");
    Serial.println(manualLED1 ? "ON" : "OFF");
  }

  if (led2Read && receivedLED2 != manualLED2) {

    manualLED2 = receivedLED2;
    changed = true;

    Serial.print("[MANUAL LED2] ");
    Serial.println(manualLED2 ? "ON" : "OFF");
  }

  if (changed) {
    applyLedOutputs();
  }
}


// =====================================================
// GET DATE AND TIME
// =====================================================

String getDateTimePath() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 1000)) {

    Serial.println("[TIME] Waiting for NTP time.");

    return "";
  }

  char dateBuffer[12];
  char timeBuffer[12];

  strftime(
    dateBuffer,
    sizeof(dateBuffer),
    "%Y-%m-%d",
    &timeinfo
  );

  strftime(
    timeBuffer,
    sizeof(timeBuffer),
    "%H:%M:%S",
    &timeinfo
  );

  return String(dateBuffer) + "/" + String(timeBuffer);
}


// =====================================================
// UPLOAD DHT11 DATA
// =====================================================

void uploadToFirebase() {

  if (!app.ready()) return;

  float newHumidity = dht.readHumidity();
  float newTemperature = dht.readTemperature();

  if (
    isnan(newHumidity) ||
    isnan(newTemperature)
  ) {

    Serial.println("[DHT11] Failed to read sensor.");

    return;
  }

  humidity = newHumidity;
  temperature = newTemperature;

  String dateTimePath = getDateTimePath();

  if (dateTimePath.length() == 0) return;

  String firebasePath =
    "/ESP32_Data/" + dateTimePath;

  object_t json;
  object_t tempObject;
  object_t humidityObject;

  JsonWriter writer;

  writer.create(
    tempObject,
    "temperature",
    temperature
  );

  writer.create(
    humidityObject,
    "humidity",
    humidity
  );

  writer.join(
    json,
    2,
    tempObject,
    humidityObject
  );

  bool result = Database.set<object_t>(
    aClient,
    firebasePath,
    json
  );

  if (result) {

    Serial.println();
    Serial.println("[FIREBASE] Sensor data uploaded.");

    Serial.print("Temperature: ");
    Serial.println(temperature);

    Serial.print("Humidity: ");
    Serial.println(humidity);

    Serial.print("Path: ");
    Serial.println(firebasePath);

  } else {

    Serial.print("[FIREBASE] Sensor upload failed: ");
    Serial.println(aClient.lastError().message());
  }
}


// =====================================================
// SETUP
// =====================================================

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("==================================");
  Serial.println(" LEA ACTIVITY 7");
  Serial.println(" DHT11 + PIR + TWO LEDs");
  Serial.println(" FIREBASE AUTHENTICATION");
  Serial.println(" WIFI MANAGER");
  Serial.println("==================================");

  // Hardware initialization
  pinMode(PIR_PIN, INPUT);

  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);

  digitalWrite(LED1_PIN, LED_OFF);
  digitalWrite(LED2_PIN, LED_OFF);

  dht.begin();

  // Initialize LittleFS
  if (!LittleFS.begin(true)) {

    Serial.println("[LITTLEFS] Mount failed.");

  } else {

    Serial.println("[LITTLEFS] Mounted successfully.");
  }

  // Initial PIR state
  motionDetected = false;

  // Connect to saved WiFi
  bool wifiConnected = connectToSavedWiFi();

  if (wifiConnected) {

    // Start monitoring website
    setupWebServer();

    // Philippines UTC+8
    configTime(
      8 * 3600,
      0,
      "pool.ntp.org",
      "time.google.com"
    );

    Serial.println("[TIME] NTP configured.");

    // Initialize Firebase
    initializeFirebase();

    // Print website address
    Serial.println();
    Serial.println("==================================");
    Serial.println("[SYSTEM] MONITORING WEBSITE READY");
    Serial.print("[SYSTEM] Open: http://");
    Serial.println(WiFi.localIP());
    Serial.println("==================================");

  } else {

    // No saved WiFi or connection failed
    startWiFiPortal();
  }

  // Initial LED output
  applyLedOutputs();

  Serial.println("[SYSTEM] Setup complete.");
}


// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

  // Handle web requests
  server.handleClient();

  // Firebase connection and authentication
  if (WiFi.status() == WL_CONNECTED) {

    if (!firebaseInitialized) {
      initializeFirebase();
    }

    if (firebaseInitialized) {
      app.loop();
    }
  }

  // Read PIR continuously
  // No additional software delay
  readPirSensor();

  // Firebase operations
  if (app.ready()) {

    unsigned long currentMillis = millis();

    // Manual LED commands every second
    if (
      currentMillis - lastFirebaseCheck >=
      FIREBASE_INTERVAL
    ) {

      lastFirebaseCheck = currentMillis;

      checkFirebaseLedCommands();
    }

    // DHT11 upload every 10 seconds
    if (
      currentMillis - lastSensorUpload >=
      SENSOR_INTERVAL
    ) {

      lastSensorUpload = currentMillis;

      uploadToFirebase();
    }
  }

  delay(10);
}
