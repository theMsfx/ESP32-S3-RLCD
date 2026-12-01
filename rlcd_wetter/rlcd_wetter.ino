// Uhrzeit + Wetter + Vorhersage auf dem Waveshare ESP32-S3-RLCD-4.2 (400x300, ST7305)
// Zeit: NTP | Standort: IP-Geolocation (ipwho.is) | Wetter: Open-Meteo (ohne API-Key)
// Benötigt ST7305_U8g2.h/.cpp aus dem Waveshare-Beispiel 10_U8G2_Test (im Sketch-Ordner).
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include "ST7305_U8g2.h"
#include "secrets.h"

#define FW_VERSION "1.0.0"  // Semantic Versioning (MAJOR.MINOR.PATCH)

#define LCD_WIDTH 400
#define LCD_HEIGHT 300
#define RLCD_SCK_PIN 11
#define RLCD_MOSI_PIN 12
#define RLCD_DC_PIN 5
#define RLCD_CS_PIN 40
#define RLCD_RST_PIN 41

static ST7305_U8g2 lcd(RLCD_SCK_PIN, RLCD_MOSI_PIN, RLCD_DC_PIN, RLCD_CS_PIN, RLCD_RST_PIN);
static U8G2 *u8g2 = nullptr;

static const uint32_t WEATHER_INTERVAL_MS = 30UL * 60UL * 1000UL;
static const int DAYS = 4;  // Vorhersage-Tage (ab morgen)

struct Day { char date[11]; int code; float tmax, tmin; int pop; };
struct Weather {
  bool valid = false;
  char city[40] = "";
  float lat = 0, lon = 0;
  float temp = 0, wind = 0; int hum = 0, code = 0;
  Day day[DAYS + 1];  // [0] = heute
  long utcOffset = 0;
} wx;

static const char *wmoText(int c) {
  if (c == 0) return "Klar";
  if (c == 1) return "Überw. klar";
  if (c == 2) return "Teils bewölkt";
  if (c == 3) return "Bedeckt";
  if (c == 45 || c == 48) return "Nebel";
  if (c >= 51 && c <= 57) return "Nieselregen";
  if (c >= 61 && c <= 67) return "Regen";
  if (c >= 71 && c <= 77) return "Schnee";
  if (c >= 80 && c <= 82) return "Schauer";
  if (c == 85 || c == 86) return "Schneeschauer";
  if (c >= 95) return "Gewitter";
  return "?";
}

static const char *wmoShort(int c) {
  if (c == 0 || c == 1) return "Sonne";
  if (c == 2) return "Wolkig";
  if (c == 3) return "Bedeckt";
  if (c == 45 || c == 48) return "Nebel";
  if (c >= 51 && c <= 67) return "Regen";
  if (c >= 71 && c <= 77) return "Schnee";
  if (c >= 80 && c <= 86) return "Schauer";
  if (c >= 95) return "Gewitter";
  return "?";
}

// Wochentag aus "YYYY-MM-DD" (0 = Sonntag)
static int weekdayOf(const char *s) {
  int y = atoi(s), m = atoi(s + 5), d = atoi(s + 8);
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y -= 1;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}
static const char *WT[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
static const char *WT_LANG[] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};
static const char *MON[] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"};

static bool connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  return WiFi.status() == WL_CONNECTED;
}

static bool httpGetJson(const String &url, JsonDocument &doc) {
  WiFiClientSecure client;
  client.setInsecure();  // nur öffentliche Wetterdaten, keine Zugangsdaten
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  bool ok = false;
  if (code == 200) {
    String body = http.getString();
    DeserializationError err = deserializeJson(doc, body);
    ok = !err;
    if (err) Serial.printf("JSON-Fehler: %s (Länge %u)\n", err.c_str(), (unsigned)body.length());
  } else {
    Serial.printf("HTTP %d (%s) für %s\n", code, HTTPClient::errorToString(code).c_str(), url.c_str());
  }
  http.end();
  return ok;
}

static bool locateByIp() {
  JsonDocument doc;
  if (!httpGetJson("https://ipwho.is/?fields=success,city,latitude,longitude", doc)) return false;
  if (!(doc["success"] | false)) { Serial.println("ipwho.is: success=false"); return false; }
  Serial.printf("Standort: %s\n", (const char *)(doc["city"] | "?"));
  wx.lat = doc["latitude"];
  wx.lon = doc["longitude"];
  strlcpy(wx.city, doc["city"] | "Unbekannt", sizeof(wx.city));
  return true;
}

static bool fetchWeather() {
  if (wx.lat == 0 && wx.lon == 0 && !locateByIp()) return false;
  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(wx.lat, 3) + "&longitude=" + String(wx.lon, 3) +
               "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
               "&timezone=auto&forecast_days=" + String(DAYS + 1);
  JsonDocument doc;
  if (!httpGetJson(url, doc)) return false;
  Serial.println("Wetter geladen");
  wx.temp = doc["current"]["temperature_2m"];
  wx.hum = doc["current"]["relative_humidity_2m"];
  wx.code = doc["current"]["weather_code"];
  wx.wind = doc["current"]["wind_speed_10m"];
  wx.utcOffset = doc["utc_offset_seconds"] | 0L;
  for (int i = 0; i <= DAYS; i++) {
    strlcpy(wx.day[i].date, doc["daily"]["time"][i] | "2000-01-01", sizeof(wx.day[i].date));
    wx.day[i].code = doc["daily"]["weather_code"][i];
    wx.day[i].tmax = doc["daily"]["temperature_2m_max"][i];
    wx.day[i].tmin = doc["daily"]["temperature_2m_min"][i];
    wx.day[i].pop = doc["daily"]["precipitation_probability_max"][i] | 0;
  }
  wx.valid = true;
  configTime(wx.utcOffset, 0, "pool.ntp.org", "time.nist.gov");  // Offset inkl. Sommerzeit
  return true;
}

static void centerUtf8(int cx, int y, const char *s) {
  u8g2->drawUTF8(cx - u8g2->getUTF8Width(s) / 2, y, s);
}

static const bool INVERT_DISPLAY = true;

static void sendInverted() {
  if (INVERT_DISPLAY) {
    uint8_t *buf = u8g2->getBufferPtr();
    size_t n = (size_t)u8g2->getBufferTileWidth() * u8g2->getBufferTileHeight() * 8;
    for (size_t i = 0; i < n; i++) buf[i] ^= 0xFF;
  }
  u8g2->sendBuffer();
}

static void drawScreen(const char *status) {
  struct tm t;
  bool haveTime = getLocalTime(&t, 50) && t.tm_year > 120;
  char buf[48];
  u8g2->clearBuffer();
  u8g2->setDrawColor(1);
  u8g2->enableUTF8Print();

  // --- Kopf: Uhrzeit + Datum ---
  u8g2->setFont(u8g2_font_logisoso50_tn);
  if (haveTime) snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
  else strcpy(buf, "--:--");
  u8g2->drawStr(12, 62, buf);

  u8g2->setFont(u8g2_font_helvB14_tf);
  if (haveTime) {
    snprintf(buf, sizeof(buf), "%s", WT_LANG[t.tm_wday]);
    u8g2->drawUTF8(200, 30, buf);
    snprintf(buf, sizeof(buf), "%d. %s %d", t.tm_mday, MON[t.tm_mon], t.tm_year + 1900);
    u8g2->drawUTF8(200, 54, buf);
  }
  u8g2->drawHLine(8, 74, LCD_WIDTH - 16);

  if (!wx.valid) {
    u8g2->setFont(u8g2_font_helvB14_tf);
    u8g2->drawUTF8(12, 130, status);
    sendInverted();
    return;
  }

  // --- Aktuelles Wetter ---
  u8g2->setFont(u8g2_font_logisoso38_tf);
  snprintf(buf, sizeof(buf), "%.0f°C", wx.temp);
  u8g2->drawUTF8(12, 128, buf);
  u8g2->setFont(u8g2_font_helvB14_tf);
  u8g2->drawUTF8(200, 100, wmoText(wx.code));
  u8g2->setFont(u8g2_font_helvR12_tf);
  snprintf(buf, sizeof(buf), "Feuchte %d %%  Wind %.0f km/h", wx.hum, wx.wind);
  u8g2->drawUTF8(200, 120, buf);
  u8g2->drawUTF8(200, 138, wx.city);
  u8g2->drawHLine(8, 150, LCD_WIDTH - 16);

  // --- Vorhersage (ab morgen) ---
  const int colW = (LCD_WIDTH - 16) / DAYS;
  for (int i = 0; i < DAYS; i++) {
    const Day &d = wx.day[i + 1];
    int cx = 8 + colW * i + colW / 2;
    if (i > 0) u8g2->drawVLine(8 + colW * i, 160, 125);
    u8g2->setFont(u8g2_font_helvB14_tf);
    centerUtf8(cx, 182, WT[weekdayOf(d.date)]);
    u8g2->setFont(u8g2_font_helvR12_tf);
    centerUtf8(cx, 204, wmoShort(d.code));
    u8g2->setFont(u8g2_font_helvB14_tf);
    snprintf(buf, sizeof(buf), "%.0f°", d.tmax);
    centerUtf8(cx, 232, buf);
    u8g2->setFont(u8g2_font_helvR12_tf);
    snprintf(buf, sizeof(buf), "%.0f°", d.tmin);
    centerUtf8(cx, 252, buf);
    snprintf(buf, sizeof(buf), "%d %% Regen", d.pop);
    centerUtf8(cx, 276, buf);
  }
  if (status && status[0]) {
    u8g2->setFont(u8g2_font_5x7_tf);
    u8g2->drawUTF8(8, 297, status);
  }
  sendInverted();
}

static uint32_t lastWeather = 0;
static int lastMinute = -1;

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("rlcd_wetter v" FW_VERSION);
  lcd.begin(0, U8G2_R1);
  u8g2 = lcd.getU8g2();
  drawScreen("Verbinde mit WLAN ...");
  bool wifiOk = connectWifi();
  Serial.printf("WLAN: %s, IP %s, RSSI %d\n", wifiOk ? "ok" : "FEHLER", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  if (!wifiOk) { drawScreen("WLAN fehlgeschlagen - secrets.h prüfen"); return; }
  drawScreen("Lade Wetter ...");
  if (fetchWeather()) lastWeather = millis();
  else drawScreen("Wetter konnte nicht geladen werden");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) { WiFi.reconnect(); delay(2000); }
  if (millis() - lastWeather > (wx.valid ? WEATHER_INTERVAL_MS : 60000UL) && WiFi.status() == WL_CONNECTED) {
    lastWeather = millis();
    if (fetchWeather()) lastMinute = -1;
  }
  struct tm t;
  if (getLocalTime(&t, 50) && t.tm_min != lastMinute) {
    lastMinute = t.tm_min;
    drawScreen("");
  }
  delay(1000);
}
