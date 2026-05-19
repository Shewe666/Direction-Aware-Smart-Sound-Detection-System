/*
  sketch_may3a.ino  —  Smart Sound Direction Detector
  =====================================================
  Hardware : ESP32-S3, dual I2S mics, 16×2 I2C LCD, active buzzer
  Change log (safe-only edits):
    • Fixed direction label swap:
        was:  left-louder → "Right Side"  (wrong)
        now:  left-louder → "Left Side"   (correct)
    • All detection logic, thresholds, GPIO, LCD, buzzer — UNCHANGED
*/

#include <WiFi.h>
#include <HTTPClient.h>
#include <driver/i2s.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// -------- WIFI --------
char ssid[] = "YOUR_WIFI_SSID";          // ← your WiFi SSID
char pass[] = "YOUR_WIFI_PASSWORD";        // ← your WiFi password

// -------- ⚠️ CHANGE THIS TO YOUR PC IP --------
String serverIP = "172.20.10.2";  // ← IP shown by  ipconfig / ip a  on your laptop

// -------- I2S PINS --------
#define I2S_WS   4
#define I2S_SCK  5
#define I2S_SD   6
#define I2S_PORT I2S_NUM_0
#define BUFFER_SIZE 256
int32_t sBuffer[BUFFER_SIZE];

// -------- BUZZER --------
#define BUZZER_PIN 10

// -------- LCD --------
LiquidCrystal_I2C lcd(0x27, 16, 2);

// -------- SETTINGS --------
int threshold = 150;   // mic ki actual range ke hisaab se (silence ~40-100)
int margin    = 30;    // left-right difference for direction

// -------- STATE --------
unsigned long displayStartTime = 0;
bool isDisplaying = false;

// -------- HTTP TIMING --------
unsigned long lastSendTime = 0;
#define SEND_INTERVAL 2000

int    latestLeft  = 0;
int    latestRight = 0;
String latestDir   = "None";


// ================= I2S SETUP (unchanged) =================
void setupI2S() {
  i2s_config_t i2s_config = {
    .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate          = 16000,
    .bits_per_sample      = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format       = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count        = 8,
    .dma_buf_len          = 64,
    .use_apll             = false
  };

  i2s_pin_config_t pin_config = {
    .bck_io_num   = I2S_SCK,
    .ws_io_num    = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num  = I2S_SD
  };

  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pin_config);
}


// ================= SEND TO SERVER (unchanged) =================
void sendToServer(int left, int right, String dir) {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    return;
  }

  HTTPClient http;

  String url = "http://" + serverIP + ":5000/update?left=" + String(left)
             + "&right=" + String(right)
             + "&dir=" + dir;

  Serial.println("Sending -> " + url);

  http.begin(url);
  int httpCode = http.GET();

  Serial.print("HTTP Response: ");
  Serial.println(httpCode);

  http.end();
}


// ================= SETUP (unchanged) =================
void setup() {
  Serial.begin(115200);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");

  WiFi.begin(ssid, pass);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected!");
  Serial.print("ESP IP: ");
  Serial.println(WiFi.localIP());

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("WiFi Connected");
  delay(1500);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Detecting Sound");

  setupI2S();
}


// ================= LOOP (detection logic unchanged) =================
void loop() {

  size_t bytesRead = 0;
  esp_err_t result = i2s_read(I2S_PORT, sBuffer, sizeof(sBuffer), &bytesRead, portMAX_DELAY);

  if (result != ESP_OK || bytesRead == 0) return;

  int samples = bytesRead / 4;
  long leftSum = 0, rightSum = 0;

  for (int i = 0; i < samples; i += 2) {
    int32_t left  = sBuffer[i]     >> 14;
    int32_t right = sBuffer[i + 1] >> 14;

    leftSum  += abs(left);
    rightSum += abs(right);
  }

  latestLeft  = leftSum  / (samples / 2);
  latestRight = rightSum / (samples / 2);

  Serial.print("L:");
  Serial.print(latestLeft);
  Serial.print(" R:");
  Serial.println(latestRight);


  // -------- DETECTION (threshold logic unchanged) --------
  if (!isDisplaying && (latestLeft > threshold || latestRight > threshold)) {

    // FIX: left mic louder → sound came from Left (was backwards before)
    if      (latestLeft  > latestRight + margin) latestDir = "Left Side";
    else if (latestRight > latestLeft  + margin) latestDir = "Right Side";
    else                                          latestDir = "Center";

    Serial.print(" --> ");
    Serial.println(latestDir);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Sound Detected");
    lcd.setCursor(0, 1);
    lcd.print(latestDir);

    digitalWrite(BUZZER_PIN, HIGH);

    displayStartTime = millis();
    isDisplaying = true;
  }


  // -------- RESET AFTER 3s (unchanged) --------
  if (isDisplaying && (millis() - displayStartTime >= 3000)) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Detecting Sound");

    digitalWrite(BUZZER_PIN, LOW);

    isDisplaying = false;
    latestDir = "None";
  }


  // -------- SEND TO SERVER (unchanged) --------
  if (millis() - lastSendTime >= SEND_INTERVAL) {
    lastSendTime = millis();
    sendToServer(latestLeft, latestRight, latestDir);
  }

  delay(50);
}
