/*
  Word Clock - 16x16 WS2812B panel + ESP32-C6 SuperMini
  Face layout matches wordclock_face / wordclock_letters STLs.

  First boot: join the Wi-Fi network "WordClock-Setup" from your phone,
  pick your home Wi-Fi and enter its password there. It's remembered after that.

  Settings page: on the same Wi-Fi, open  http://wordclock.local
  (or the clock's IP address, printed on the Serial Monitor at 115200 baud).
  Everything on that page is saved on the clock and survives power cuts.

  No Wi-Fi or internet? The clock keeps running. If it starts up without the time
  (blue "IT IS"), join "WordClock-Setup", open http://192.168.4.1 and press
  "Set it to this phone's time". It goes back to internet time when Wi-Fi returns.

  With a DS3231 module fitted (optional), it knows the time at power-up without any of that.

  Tabs: WordClock (this one) - Animations - Rtc (DS3231) - WebUI (the settings page)
  Libraries (already installed): Adafruit NeoPixel, WiFiManager (tzapu)
*/
#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <time.h>
#include <esp_sntp.h>
#include <Wire.h>

#define DATA_PIN  3               // GPIO wired to the panel's DIN
#define RTC_SDA   6               // optional DS3231 module: SDA and SCL
#define RTC_SCL   7
#define HOSTNAME  "wordclock"     // the page is at http://wordclock.local

struct Word { uint8_t row, col, len; };   // a word on the face (defined early for Arduino's auto-prototypes)

#define EVERY_RANDOM 1                  // everyMin value meaning "every 5 to 15 minutes, at random"

// ---------- settings: these are only the defaults, change them on the web page ----------
struct Config {
  uint8_t  brightness;                    // 0-255. Keep low when powered from USB
  bool     serpentine, startRight, startBottom, columnMajor;   // panel wiring
  uint16_t rotate;                        // 0, 90, 180, 270 (clockwise)
  uint32_t colTime, colDate, colGreeting;
  bool     showGreeting, showDate;
  uint16_t everyMin;                      // animation every N minutes (0 = never, EVERY_RANDOM = every 5 to 15, at random)
  uint8_t  animSecs;                      // how long each runs
  uint8_t  quietFrom, quietTo;            // no animations between these hours (same = never quiet)
  bool     demo;                          // play every animation at power-up
  uint8_t  nBdays;
  uint8_t  bdays[12][2];                  // { month, day }
  char     tz[64];                        // POSIX time zone
  // added later: keep new fields at the END so saved settings from older versions still load
  float    lat, lon;                      // location, for sunrise / sunset
  bool     minuteDots;                    // light 1-4 letters of GOOD for the minutes past the 5-minute step
  uint32_t colMinute;
  bool     syncWarn;                      // light a corner LED when the clock has had no reliable time for 12 hours
};
Config cfg;

void setDefaults() {
  cfg = Config();
  cfg.brightness = 40;
  cfg.serpentine = true; cfg.startRight = false; cfg.startBottom = false; cfg.columnMajor = false;
  cfg.rotate = 0;
  cfg.colTime = 0xFFAA5A;      // warm white
  cfg.colDate = 0x5AA0FF;      // soft blue
  cfg.colGreeting = 0xFF781E;  // amber
  cfg.showGreeting = true; cfg.showDate = true;
  cfg.everyMin = EVERY_RANDOM; cfg.animSecs = 10; cfg.quietFrom = 23; cfg.quietTo = 7;
  cfg.demo = true;
  cfg.nBdays = 0;                              // add birthdays on the settings page
  strcpy(cfg.tz, "EST5EDT,M3.2.0,M11.1.0");    // Toronto
  cfg.lat = 43.65; cfg.lon = -79.38;           // Toronto
  cfg.minuteDots = true; cfg.colMinute = 0x28E650;   // green
  cfg.syncWarn = true;
}

const uint32_t CFG_VERSION = 1;
void loadConfig() {
  setDefaults();
  Preferences p; p.begin("clock", true);
  size_t len = p.getBytesLength("cfg");     // older saves are shorter: the newer fields keep their defaults
  if (p.getUInt("ver", 0) == CFG_VERSION && len > 0 && len <= sizeof(cfg)) p.getBytes("cfg", &cfg, sizeof(cfg));
  p.end();
  cfg.tz[sizeof(cfg.tz) - 1] = 0;
  if (cfg.nBdays > 12) cfg.nBdays = 0;
}
void saveConfig() {
  Preferences p; p.begin("clock", false);
  p.putUInt("ver", CFG_VERSION);
  p.putBytes("cfg", &cfg, sizeof(cfg));
  p.end();
}
// ------------------------------------------------------------------

// shared with the Animations and WebUI tabs
volatile bool animAbort = false;   // set by the web page to stop the running animation
volatile int  pendingAnim = -1;    // animation the web page asked for (-2 = all, -3 = test pattern)
bool needRedraw = false;           // the web page changed something: redraw the face
bool offlineAP = false;            // home Wi-Fi isn't there: the clock runs its own "WordClock-Setup" hotspot
bool haveSavedWifi = false;
const char* lastAnimName = nullptr;   // last automatic animation, shown on the settings page
time_t lastAnimAt = 0, nextAnimAt = 0;

bool timeKnown() { return time(nullptr) > 1700000000; }   // false until the internet, a phone or the DS3231 has set it
time_t lastSyncAt = 0;            // last time internet time (NTP) arrived; 0 = not since power-up
uint32_t lastGoodMs = 0;          // millis() of the last internet sync, or time set from a phone or the DS3231
bool haveGood = false;
volatile uint32_t lastSyncMs = 0; // millis() of the last internet sync
bool rtcFound = false;            // a DS3231 module answered at power-up
bool rtcTimeOk = false;           // ...and its time can be trusted
volatile bool rtcSavePending = false;   // new time to write to the module (done in loop, not in the network callback)
void markTimeGood() { lastGoodMs = millis(); haveGood = true; }
uint32_t msSinceGood() { return haveGood ? millis() - lastGoodMs : millis(); }
const uint32_t SYNC_EVERY_MS = 15UL * 60 * 1000;       // fetch internet time every 15 minutes
const uint32_t KICK_AFTER_MS = 2UL * 60 * 60 * 1000;   // no internet time for 2 hours: restart the time service
const uint32_t WARN_AFTER_MS = 12UL * 60 * 60 * 1000;  // no good time for 12 hours: warning LED
const uint8_t  WARN_ROW = 1, WARN_COL = 15;            // spare LED in the top-right corner (no word there)
void onTimeSync(struct timeval*) { lastSyncAt = time(nullptr); lastSyncMs = millis(); markTimeGood(); rtcSavePending = true; Serial.println("Internet time synced"); }

const int N = 16;
Adafruit_NeoPixel strip(N * N, DATA_PIN, NEO_GRB + NEO_KHZ800);

const Word W_GOOD = {0, 0, 4};
const Word W_MORNING = {0, 4, 7};
const Word W_NIGHT = {0, 11, 5};
const Word W_IT = {1, 0, 2};
const Word W_IS = {1, 3, 2};
const Word W_HALF = {2, 1, 4};
const Word W_M_TEN = {2, 7, 3};
const Word W_A = {3, 0, 1};
const Word W_QUARTER = {3, 2, 7};
const Word W_TWENTY = {4, 0, 6};
const Word W_M_FIVE = {4, 8, 4};
const Word W_MINUTES = {5, 4, 7};
const Word W_PAST = {6, 2, 4};
const Word W_TO = {6, 11, 2};
const Word W_ONE = {7, 0, 3};
const Word W_TWO = {7, 5, 3};
const Word W_THREE = {7, 10, 5};
const Word W_FOUR = {8, 1, 4};
const Word W_FIVE = {8, 6, 4};
const Word W_SIX = {8, 12, 3};
const Word W_SEVEN = {9, 0, 5};
const Word W_EIGHT = {9, 9, 5};
const Word W_NINE = {10, 2, 4};
const Word W_TEN = {10, 10, 3};
const Word W_ELEVEN = {11, 0, 6};
const Word W_TWELVE = {11, 9, 6};
const Word W_OCLOCK = {12, 1, 6};
const Word W_AM = {12, 9, 2};
const Word W_PM = {12, 13, 2};
const Word W_MON = {13, 0, 3};
const Word W_TUE = {13, 4, 3};
const Word W_WED = {13, 8, 3};
const Word W_THU = {13, 12, 3};
const Word W_FRI = {14, 2, 3};
const Word W_SAT = {14, 6, 3};
const Word W_SUN = {14, 10, 3};
const Word W_DAY_TENS_0 = {15, 0, 1};
const Word W_DAY_TENS_1 = {15, 1, 1};
const Word W_DAY_TENS_2 = {15, 2, 1};
const Word W_DAY_TENS_3 = {15, 3, 1};
const Word W_DAY_UNITS_0 = {15, 6, 1};
const Word W_DAY_UNITS_1 = {15, 7, 1};
const Word W_DAY_UNITS_2 = {15, 8, 1};
const Word W_DAY_UNITS_3 = {15, 9, 1};
const Word W_DAY_UNITS_4 = {15, 10, 1};
const Word W_DAY_UNITS_5 = {15, 11, 1};
const Word W_DAY_UNITS_6 = {15, 12, 1};
const Word W_DAY_UNITS_7 = {15, 13, 1};
const Word W_DAY_UNITS_8 = {15, 14, 1};
const Word W_DAY_UNITS_9 = {15, 15, 1};

const Word HOURS[12] = { W_TWELVE, W_ONE, W_TWO, W_THREE, W_FOUR, W_FIVE,
                         W_SIX, W_SEVEN, W_EIGHT, W_NINE, W_TEN, W_ELEVEN };
const Word WEEKDAYS[7] = { W_SUN, W_MON, W_TUE, W_WED, W_THU, W_FRI, W_SAT };
const Word DAY_TENS[4] = { W_DAY_TENS_0, W_DAY_TENS_1, W_DAY_TENS_2, W_DAY_TENS_3 };
const Word DAY_UNITS[10] = { W_DAY_UNITS_0, W_DAY_UNITS_1, W_DAY_UNITS_2, W_DAY_UNITS_3,
                             W_DAY_UNITS_4, W_DAY_UNITS_5, W_DAY_UNITS_6, W_DAY_UNITS_7,
                             W_DAY_UNITS_8, W_DAY_UNITS_9 };

// (row, col) as seen from the front -> LED index on the strip
uint16_t XY(int row, int col) {
  int pr = row, pc = col;                     // rotate first, then map to the wiring
  if (cfg.rotate == 90)  { pr = col;         pc = N - 1 - row; }
  if (cfg.rotate == 180) { pr = N - 1 - row; pc = N - 1 - col; }
  if (cfg.rotate == 270) { pr = N - 1 - col; pc = row; }
  int r = cfg.startBottom ? (N - 1 - pr) : pr;
  int c = cfg.startRight  ? (N - 1 - pc) : pc;
  if (cfg.columnMajor) { int t = r; r = c; c = t; }
  if (cfg.serpentine && (r & 1)) c = N - 1 - c;
  return r * N + c;
}

void light(const Word& w, uint32_t color) {
  for (int i = 0; i < w.len; i++) strip.setPixelColor(XY(w.row, w.col + i), color);
}

// Lights the TOP ROW left->right in red, then the LEFT COLUMN top->bottom in green.
void bootTest() {
  strip.clear();
  for (int c = 0; c < N; c++) { strip.setPixelColor(XY(0, c), strip.Color(255, 0, 0)); strip.show(); delay(60); }
  for (int r = 0; r < N; r++) { strip.setPixelColor(XY(r, 0), strip.Color(0, 255, 0)); strip.show(); delay(60); }
  delay(800);
  strip.clear(); strip.show();
}

// ---------- sunrise / sunset (standard almanac formula, accurate to a minute or two) ----------
// Minutes after midnight UTC of sunrise or sunset on day-of-year doy; -1 if the sun doesn't rise/set.
float sunEventUTC(int doy, float lat, float lon, bool rise) {
  const float D = PI / 180;
  float lngHour = lon / 15;
  float t = doy + ((rise ? 6 : 18) - lngHour) / 24;
  float M = 0.9856 * t - 3.289;
  float L = fmodf(M + 1.916 * sinf(M * D) + 0.020 * sinf(2 * M * D) + 282.634 + 720, 360);
  float RA = fmodf(atanf(0.91764 * tanf(L * D)) / D + 720, 360);
  RA = (RA + floorf(L / 90) * 90 - floorf(RA / 90) * 90) / 15;
  float sinDec = 0.39782 * sinf(L * D), cosDec = cosf(asinf(sinDec));
  float cosH = (cosf(90.833 * D) - sinDec * sinf(lat * D)) / (cosDec * cosf(lat * D));
  if (cosH > 1 || cosH < -1) return -1;
  float H = (rise ? 360 - acosf(cosH) / D : acosf(cosH) / D) / 15;
  float UT = fmodf(H + RA - 0.06571 * t - 6.622 - lngHour + 48, 24);
  return UT * 60;
}

// days since 1970-01-01 for a calendar date
long daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;
  long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

// Today's local sunrise and sunset in minutes after midnight. Cached per day.
bool sunTimes(const struct tm& t, int& rise, int& set) {
  static int cDay = -1, cYear = -1, cRise, cSet; static float cLat, cLon; static bool cOk;
  if (t.tm_yday != cDay || t.tm_year != cYear || cLat != cfg.lat || cLon != cfg.lon) {
    cDay = t.tm_yday; cYear = t.tm_year; cLat = cfg.lat; cLon = cfg.lon;
    float r = sunEventUTC(t.tm_yday + 1, cfg.lat, cfg.lon, true);
    float s = sunEventUTC(t.tm_yday + 1, cfg.lat, cfg.lon, false);
    cOk = r >= 0 && s >= 0;
    if (cOk) {
      time_t midnightUTC = (time_t)daysFromCivil(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) * 86400;
      int mins[2]; float ev[2] = { r, s };
      for (int i = 0; i < 2; i++) {
        time_t e = midnightUTC + (time_t)(ev[i] * 60);
        struct tm lt; localtime_r(&e, &lt);
        mins[i] = lt.tm_hour * 60 + lt.tm_min;
      }
      cRise = mins[0]; cSet = mins[1];
    }
  }
  rise = cRise; set = cSet;
  return cOk;
}

void showTime(const struct tm& t) {
  strip.clear();
  // With minute letters on, the words round DOWN and 1-4 green letters of GOOD add the rest
  // (8:37 = "twenty five to nine" + G O). Otherwise round to the nearest 5 minutes.
  int extra = cfg.minuteDots ? t.tm_min % 5 : 0;
  int rounded = cfg.minuteDots ? t.tm_hour * 60 + t.tm_min - extra
                               : (t.tm_hour * 60 + t.tm_min + 2) % (24 * 60);
  int rh = rounded / 60, m5 = (rounded % 60) / 5;
  int h = rh;

  light(W_IT, cfg.colTime); light(W_IS, cfg.colTime);
  switch (m5) {
    case 0:  light(W_OCLOCK, cfg.colTime); break;
    case 1:  case 11: light(W_M_FIVE, cfg.colTime);  light(W_MINUTES, cfg.colTime); break;
    case 2:  case 10: light(W_M_TEN, cfg.colTime);   light(W_MINUTES, cfg.colTime); break;
    case 3:  case 9:  light(W_A, cfg.colTime);       light(W_QUARTER, cfg.colTime); break;
    case 4:  case 8:  light(W_TWENTY, cfg.colTime);  light(W_MINUTES, cfg.colTime); break;
    case 5:  case 7:  light(W_TWENTY, cfg.colTime);  light(W_M_FIVE, cfg.colTime); light(W_MINUTES, cfg.colTime); break;
    case 6:  light(W_HALF, cfg.colTime); break;
  }
  if (m5 >= 1 && m5 <= 6) light(W_PAST, cfg.colTime);
  if (m5 >= 7) { light(W_TO, cfg.colTime); h++; }
  light(HOURS[h % 12], cfg.colTime);
  light(rh < 12 ? W_AM : W_PM, cfg.colTime);

  if (cfg.showGreeting) {   // GOOD MORNING midnight to noon, GOOD alone noon to sunset, GOOD NIGHT sunset to midnight
    int now = t.tm_hour * 60 + t.tm_min, rise, set;
    if (!sunTimes(t, rise, set)) set = 21 * 60;                      // no sunset (polar day/night): 9 pm
    light(W_GOOD, cfg.colGreeting);
    if (now < 12 * 60)   light(W_MORNING, cfg.colGreeting);
    else if (now >= set) light(W_NIGHT, cfg.colGreeting);
  }
  if (cfg.showDate) {
    light(WEEKDAYS[t.tm_wday], cfg.colDate);
    if (t.tm_mday >= 10) light(DAY_TENS[t.tm_mday / 10], cfg.colDate);
    light(DAY_UNITS[t.tm_mday % 10], cfg.colDate);
  }
  for (int i = 0; i < extra; i++) strip.setPixelColor(XY(W_GOOD.row, W_GOOD.col + i), cfg.colMinute);   // over the greeting
  if (cfg.syncWarn && msSinceGood() > WARN_AFTER_MS) strip.setPixelColor(XY(WARN_ROW, WARN_COL), 0x500000);   // dim red: time may be off
  strip.show();
}

void showSetupMode() {   // Wi-Fi setup / connecting: "IT IS" in blue
  strip.clear(); light(W_IT, 0x0050FF); light(W_IS, 0x0050FF); strip.show();
}
void onPortal(WiFiManager*) { showSetupMode(); }

void setup() {
  Serial.begin(115200);
  loadConfig();
  strip.begin();
  strip.setBrightness(cfg.brightness);
  rtcBegin();                                          // sets the time if a DS3231 is fitted
  bootTest();

  showSetupMode();
  WiFiManager wm;
  wm.setHostname(HOSTNAME);
  wm.setAPCallback(onPortal);
  wm.setConnectTimeout(20);
  haveSavedWifi = wm.getWiFiIsSaved();
  if (haveSavedWifi) wm.setEnableConfigPortal(false);   // home Wi-Fi is down: don't wait, run offline
  else wm.setConfigPortalTimeout(300);                  // first setup: give the phone 5 minutes
  if (!wm.autoConnect("WordClock-Setup")) startOfflineMode();

  webBegin();
  configTzTime(cfg.tz, "pool.ntp.org", "time.nist.gov");   // keeps trying in the background, then re-syncs every hour
  sntp_set_time_sync_notification_cb(onTimeSync);
  sntp_set_sync_interval(SYNC_EVERY_MS);
  sntp_restart();                                      // apply the 15-minute interval
  if (!offlineAP) {
    Serial.printf("Settings page: http://%s.local  or  http://%s\n", HOSTNAME, WiFi.localIP().toString().c_str());
    uint32_t t0 = millis();                             // give the internet time a moment, but don't wait forever
    while (!lastSyncAt && !rtcTimeOk && millis() - t0 < 20000) { webPoll(); delay(50); }   // a time kept over a restart can be stale
    if (!lastSyncAt) Serial.println(rtcTimeOk ? "No internet time yet: using the DS3231"
                              : timeKnown() ? "No internet time yet: using the time kept over the restart"
                                                : "No internet time yet: set it from the settings page");
  }

  if (cfg.demo) playAllAnimations(5000);
}

// No home Wi-Fi: open the clock's own hotspot so a phone can reach the settings page
// (http://192.168.4.1) and set the time. Home Wi-Fi is retried every few minutes.
void startOfflineMode() {
  offlineAP = true;
  WiFi.setAutoReconnect(false);          // a constant reconnect scan makes the hotspot drop out
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("WordClock-Setup");
  Serial.println("No Wi-Fi: join \"WordClock-Setup\" and open http://192.168.4.1 to set the time");
}

// Quietly restart the time service if internet time hasn't arrived for 2 hours (at most once every 2 hours).
void syncCheck() {
  static uint32_t lastKick = 0;
  if (WiFi.status() != WL_CONNECTED || millis() - lastSyncMs < KICK_AFTER_MS || millis() - lastKick < KICK_AFTER_MS) return;
  lastKick = millis();
  Serial.println("No internet time for 2 hours: restarting the time service");
  sntp_restart();
}

void offlinePoll() {
  if (!offlineAP) return;
  static uint32_t nextTry = millis() + 180000, tryStart = 0, joinedAt = 0;
  uint32_t now = millis();
  if (WiFi.status() == WL_CONNECTED) {
    tryStart = 0;
    if (!joinedAt) { joinedAt = now; Serial.printf("Back on Wi-Fi: http://%s\n", WiFi.localIP().toString().c_str()); }
    if (now - joinedAt > 120000 && timeKnown()) {   // settled: close the hotspot
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(true);
      offlineAP = false;
      Serial.println("Hotspot closed");
    }
    return;
  }
  joinedAt = 0;
  if (tryStart) {                                    // a retry is under way
    if (now - tryStart > 15000) { WiFi.disconnect(); tryStart = 0; nextTry = now + 180000; }
    return;
  }
  // retry home Wi-Fi every 3 minutes, but not while a phone is on the hotspot
  if (haveSavedWifi && (int32_t)(now - nextTry) >= 0 && WiFi.softAPgetStationNum() == 0) {
    WiFi.begin(); tryStart = now;
  }
}

void loop() {
  static int lastMin = -1;
  struct tm t;
  webPoll();
  offlinePoll();
  syncCheck();
  rtcPoll();
  if (handleSerialCommands()) lastMin = -1;         // redraw the face after a test animation
  if (pendingAnim != -1) {                            // the web page asked for something
    int a = pendingAnim; pendingAnim = -1; animAbort = false;
    if (a == -3) bootTest();
    else if (a == -2) playAllAnimations(cfg.animSecs * 1000UL);
    else playAnimation(a, cfg.animSecs * 1000UL);
    lastMin = -1;
  }
  if (needRedraw) { needRedraw = false; lastMin = -1; }
  if (!timeKnown()) {                                 // no time yet: blue "IT IS" until it's set
    if (lastMin != -2) { showSetupMode(); lastMin = -2; }
    delay(20);
    return;
  }
  if (getLocalTime(&t, 100) && t.tm_min != lastMin) {
    lastMin = t.tm_min;
    animAbort = false;                                // a "Stop" only stops the one that was playing
    if (animationDue(t) && playScheduledAnimation(t)) getLocalTime(&t, 1000);
    showTime(t);
    Serial.printf("%02d:%02d day %d\n", t.tm_hour, t.tm_min, t.tm_mday);
  }
  delay(20);
}
