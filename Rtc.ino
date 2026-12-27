/*
  DS3231 battery-backed clock module (optional).

  Wiring: VCC to 3V3 (not 5V), GND to GND, SDA to GPIO 6, SCL to GPIO 7.
  It's looked for once at power-up; without one the clock works as before.

  At power-up the module gives the clock its time straight away, with no Wi-Fi needed.
  Internet time, or a time set from a phone, is written back to the module.
  While there's no internet time, the clock re-reads the module every hour.
  The module holds UTC, so time zones and daylight saving work as usual.
*/
const uint8_t RTC_ADDR = 0x68;
const uint8_t RTC_MARK1 = 0x42, RTC_MARK2 = 0x37;      // kept in the unused alarm registers: "this clock set the time"
const uint32_t RTC_REREAD_MS = 60UL * 60 * 1000;

constexpr long long utcToEpoch(int y, int m, int d, int hh, int mm, int ss) {
  int yy = m <= 2 ? y - 1 : y;                         // years start in March, so a leap day comes last
  long long days = 365LL * yy + yy / 4 - yy / 100 + yy / 400 + (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1 - 719468;
  return days * 86400 + hh * 3600L + mm * 60 + ss;
}
static_assert(utcToEpoch(2026, 12, 25, 0, 0, 0) == 1798156800LL, "date maths");
static_assert(utcToEpoch(2028, 2, 29, 23, 59, 58) == 1835481598LL, "leap year maths");

uint8_t toBcd(int v) { return (v / 10) << 4 | (v % 10); }
int fromBcd(uint8_t b) { return (b >> 4) * 10 + (b & 15); }

bool rtcReadRegs(uint8_t reg, uint8_t* buf, uint8_t n) {
  Wire.beginTransmission(RTC_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.requestFrom(RTC_ADDR, n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

// Read the module and set the clock from it. False if it doesn't answer or its time can't be trusted.
bool rtcToClock() {
  uint8_t r[9], status;
  rtcTimeOk = false;
  if (!rtcReadRegs(0x00, r, 9) || !rtcReadRegs(0x0F, &status, 1)) { Serial.println("DS3231: no answer"); return false; }
  if ((status & 0x80) || r[7] != RTC_MARK1 || r[8] != RTC_MARK2) {   // it stopped (flat battery), or was never set by this clock
    Serial.println("DS3231: found, but its time isn't set yet");
    return false;
  }
  time_t e = utcToEpoch(2000 + fromBcd(r[6]), fromBcd(r[5] & 0x1F), fromBcd(r[4] & 0x3F),
                        fromBcd(r[2] & 0x3F), fromBcd(r[1] & 0x7F), fromBcd(r[0] & 0x7F));
  if (e < 1700000000) { Serial.println("DS3231: bad time, ignored"); return false; }
  struct timeval tv = { e, 0 };
  settimeofday(&tv, nullptr);
  rtcTimeOk = true;
  markTimeGood();
  Serial.println("Time set from the DS3231");
  return true;
}

// Save the clock's time to the module.
bool clockToRtc() {
  struct timeval tv; gettimeofday(&tv, nullptr);
  time_t e = tv.tv_sec + (tv.tv_usec >= 500000 ? 1 : 0);
  struct tm u; gmtime_r(&e, &u);
  Wire.beginTransmission(RTC_ADDR);
  Wire.write(0x00);
  Wire.write(toBcd(u.tm_sec)); Wire.write(toBcd(u.tm_min)); Wire.write(toBcd(u.tm_hour));   // 24-hour mode
  Wire.write(u.tm_wday + 1);
  Wire.write(toBcd(u.tm_mday)); Wire.write(toBcd(u.tm_mon + 1)); Wire.write(toBcd(u.tm_year % 100));
  Wire.write(RTC_MARK1); Wire.write(RTC_MARK2);
  bool ok = Wire.endTransmission() == 0;
  uint8_t status;
  ok = ok && rtcReadRegs(0x0F, &status, 1);
  if (ok) {                                            // clear the "clock stopped" flag
    Wire.beginTransmission(RTC_ADDR); Wire.write(0x0F); Wire.write(status & ~0x80);
    ok = Wire.endTransmission() == 0;
  }
  rtcTimeOk = ok;
  Serial.println(ok ? "Time saved to the DS3231" : "DS3231: couldn't save the time");
  return ok;
}

void rtcBegin() {
  Wire.begin(RTC_SDA, RTC_SCL);
  Wire.setTimeOut(50);
  Wire.beginTransmission(RTC_ADDR);
  rtcFound = Wire.endTransmission() == 0;
  if (rtcFound) rtcToClock();
  else { Serial.println("No DS3231 module found (optional)"); Wire.end(); }
}

void rtcPoll() {
  static uint32_t lastRead = millis();
  if (!rtcFound) return;
  if (rtcSavePending) { rtcSavePending = false; clockToRtc(); lastRead = millis(); return; }
  if (millis() - lastRead > RTC_REREAD_MS && millis() - lastSyncMs > RTC_REREAD_MS) {   // no internet time lately
    lastRead = millis();
    rtcToClock();
  }
}
