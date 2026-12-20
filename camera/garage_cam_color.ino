/*
  ESP32-CAM — كشف ألوان للجراج الذكي v15 — إصلاح اتصال الواي فاي
  v15: WiFi.begin مرة واحدة، وإعادة المحاولة كل 20 ثانية بس (مش كل 3 ثواني)
  عشان ما تظهرش رسالة cannot set config، والاتصال على شبكة SmartGarage بتاعة البورد التانية.
  بدل QR: كارت ملون قدام الكاميرا = عربية
  أحمر=A1  أخضر=A2  أزرق=A3  أصفر=A4  برتقالي=A5
  بيبعت GET /scan?code=A1 زي الاختبار اليدوي اللي فتح السيرفو.
  السيريال بيطبع قيم R G B كل ثانية عشان نظبط العتبات على إضاءتك.
*/
#include <WiFi.h>
#include <HTTPClient.h>
#include "esp_camera.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

const char* ssid     = "SmartGarage";
const char* password = "CHANGE_ME";
const char* scanBase = "http://192.168.4.1/scan?code=";

#define PWDN_GPIO_NUM 32
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

String lastCode = "";
bool camReady = false;
int camAttempt = 0;
unsigned long lastCamTry = 0;
unsigned long lastSentAt = 0, lastSeenAt = 0;
unsigned long lastWifiTry = 0;

bool tryCamera() {
  camAttempt++;
  pinMode(PWDN_GPIO_NUM, OUTPUT);
  digitalWrite(PWDN_GPIO_NUM, HIGH); delay(100);
  digitalWrite(PWDN_GPIO_NUM, LOW);  delay(100);

  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM; config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM; config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM; config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM; config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM; config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM; config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA;
  config.fb_count = 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;

  esp_err_t err = esp_camera_init(&config);
  Serial.printf("محاولة تشغيل الكاميرا %d: 0x%x\n", camAttempt, err);
  if (err != ESP_OK) {
    esp_camera_deinit();
    return false;
  }
  camReady = true;
  Serial.println("الكاميرا جاهزة. قرّب كارت ملون قدامها.");
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  lastWifiTry = millis();
  WiFi.begin(ssid, password);
  Serial.println("بيتصل بشبكة SmartGarage...");
  return true;
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== كشف ألوان v15 ===");
  lastCamTry = millis();
  tryCamera();
}

String classify(int r, int g, int b) {
  int mx = max(r, max(g, b));
  int mn = min(r, min(g, b));
  if (mx < 60 || mx - mn < 45) return "";                    // ضلمة أو لون باهت/أبيض/رمادي
  if (min(r, g) - b > 50 && abs(r - g) < 0.35 * mx) return "A4"; // أصفر: R وG قريبين وعاليين عن B
  if (r == mx && g - b > 35 && g > 0.32 * r && g < 0.78 * r) return "A5"; // برتقالي
  if (r == mx && r - g > 60 && r - b > 60) return "A1";      // أحمر
  if (g == mx && g - r > 35 && g - b > 35) return "A2";      // أخضر
  if (b == mx && b - r > 35 && b - g > 20) return "A3";      // أزرق
  return "";
}

void loop() {
  if (!camReady) {
    if (millis() - lastCamTry >= 2000) { lastCamTry = millis(); tryCamera(); }
    delay(50);
    return;
  }
  static bool ipPrinted = false;
  if (WiFi.status() == WL_CONNECTED && !ipPrinted) {
    ipPrinted = true;
    Serial.print("الكاميرا اتوصلت. IP "); Serial.println(WiFi.localIP());
  }
  if (WiFi.status() != WL_CONNECTED && millis() - lastWifiTry > 20000) {
    lastWifiTry = millis();
    Serial.printf("لسه مش متصل (status=%d)، إعادة محاولة...\n", (int)WiFi.status());
    WiFi.disconnect();
    delay(100);
    WiFi.begin(ssid, password);
  }

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { delay(50); return; }

  // متوسط لون منطقة النص (80x60) عشان الخلفية ما تلخبطناش
  long sr = 0, sg = 0, sb = 0; int n = 0;
  for (int y = 90; y < 150; y += 2) {
    for (int x = 120; x < 200; x += 2) {
      int i = (y * 320 + x) * 2;
      uint16_t px = (fb->buf[i] << 8) | fb->buf[i + 1];
      sr += ((px >> 11) & 0x1F) << 3;
      sg += ((px >> 5) & 0x3F) << 2;
      sb += (px & 0x1F) << 3;
      n++;
    }
  }
  esp_camera_fb_return(fb);
  int r = sr / n, g = sg / n, b = sb / n;

  static unsigned long lastStat = 0;
  if (millis() - lastStat > 1000) {
    lastStat = millis();
    Serial.printf("R=%d G=%d B=%d\n", r, g, b);
  }

  String code = classify(r, g, b);
  if (code.length()) {
    lastSeenAt = millis();
    bool fresh = (code != lastCode) || (millis() - lastSentAt > 15000);
    lastCode = code;
    if (fresh && WiFi.status() == WL_CONNECTED) {
      lastSentAt = millis();
      Serial.print("لون اتكشف: "); Serial.println(code);
      HTTPClient http;
      http.setConnectTimeout(2000); http.setTimeout(3000);
      http.begin(String(scanBase) + code);
      int httpCode = http.GET();
      Serial.print("رد الـ ESP32: ");
      Serial.println(httpCode > 0 ? http.getString() : String(httpCode));
      http.end();
    }
  } else if (lastCode.length() && millis() - lastSeenAt > 1500) {
    lastCode = "";
  }
  delay(30);
}
