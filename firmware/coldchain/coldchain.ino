// ColdChain Guard - medicine / vaccine fridge temperature logger
//
// Reads a DHT22 every 10 s, shows it on an LCD, raises an alarm if the
// temperature stays outside 2-8 C for more than 5 minutes, and saves a
// timestamped log (from a DS3231 real-time clock) in the ESP32's flash memory.
// Serial commands: d = dump log, s = summary, c = clear log.
//
// Board: ESP32 Dev Module. Libraries: DHT sensor library, Adafruit Unified Sensor,
// RTClib, LiquidCrystal I2C. LittleFS is built into the ESP32 core.

#include <Wire.h>
#include <DHT.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <LittleFS.h>
#include "coldchain_logic.h"

// ---------------- Pins & settings ----------------
const int PIN_DHT       = 4;
const int PIN_GREEN_LED = 25;
const int PIN_RED_LED   = 26;
const int PIN_BUZZER    = 27;
const int PIN_BUTTON    = 14;            // acknowledge alarm (to GND)

const unsigned long READ_EVERY_MS = 10000;   // read sensor every 10 s
const int LOG_EVERY_N_READS = 6;             // save to flash every 6 reads = 1 minute
const char* LOG_FILE = "/templog.csv";

DHT dht(PIN_DHT, DHT22);
RTC_DS3231 rtc;
LiquidCrystal_I2C lcd(0x27, 16, 2);
ColdChainMonitor monitor;

unsigned long lastReadMs = 0;
int readsSinceLog = 0;
bool rtcOk = false;

uint32_t nowSeconds() {
  // Use real clock time if the RTC works, otherwise seconds since power-on.
  return rtcOk ? rtc.now().unixtime() : millis() / 1000;
}

void timestamp(char *out, size_t len) {
  if (rtcOk) {
    DateTime t = rtc.now();
    snprintf(out, len, "%04d-%02d-%02d %02d:%02d:%02d", t.year(), t.month(), t.day(),
             t.hour(), t.minute(), t.second());
  } else {
    snprintf(out, len, "uptime+%lus", millis() / 1000);
  }
}

void appendLog(float tempC, TempStatus st) {
  File f = LittleFS.open(LOG_FILE, FILE_APPEND);
  if (!f) return;
  char ts[24];
  timestamp(ts, sizeof ts);
  f.printf("%s,%.1f,%s\n", ts, tempC, statusName(st));
  f.close();
}

void handleSerial() {
  if (!Serial.available()) return;
  char c = Serial.read();
  if (c == 'd') {                                  // dump the whole log as CSV
    File f = LittleFS.open(LOG_FILE, FILE_READ);
    Serial.println("time,temp_c,status");
    while (f && f.available()) Serial.write(f.read());
    if (f) f.close();
  } else if (c == 's') {                           // summary report
    Serial.printf("min %.1f C, max %.1f C, excursions %lu, time outside %lu s\n",
                  monitor.min_c, monitor.max_c, (unsigned long)monitor.excursion_count,
                  (unsigned long)monitor.time_outside_s);
  } else if (c == 'c') {
    LittleFS.remove(LOG_FILE);
    Serial.println("log cleared");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_GREEN_LED, OUTPUT);
  pinMode(PIN_RED_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  dht.begin();

  rtcOk = rtc.begin();
  if (rtcOk && rtc.lostPower()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));   // set clock once
  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");

  lcd.print("ColdChain Guard");
  lcd.setCursor(0, 1);
  lcd.print(rtcOk ? "RTC OK" : "RTC missing");
  lastReadMs = millis() - READ_EVERY_MS;   // take the first reading straight away
}

void loop() {
  handleSerial();
  if (digitalRead(PIN_BUTTON) == LOW) monitor.acknowledge();

  if (millis() - lastReadMs >= READ_EVERY_MS) {
    lastReadMs = millis();
    float t = dht.readTemperature();           // NAN if the sensor did not answer
    TempStatus st = monitor.update(t, nowSeconds());

    lcd.clear();
    if (isnan(t)) lcd.print("T: --.-C ");
    else lcd.printf("T:%5.1fC ", t);
    lcd.print(statusName(st));
    lcd.setCursor(0, 1);
    lcd.printf("Lo%4.1f Hi%4.1f", monitor.min_c, monitor.max_c);

    Serial.printf("temp=%.1f status=%s\n", t, statusName(st));
    if (++readsSinceLog >= LOG_EVERY_N_READS || st != TempStatus::OK) {   // log faster when there's trouble
      appendLog(t, st);
      readsSinceLog = 0;
    }
  }

  bool blink = (millis() / 300) % 2;
  digitalWrite(PIN_GREEN_LED, monitor.status == TempStatus::OK);
  digitalWrite(PIN_RED_LED, monitor.status == TempStatus::ALARM || monitor.status == TempStatus::SENSOR_FAULT ||
                            (monitor.status == TempStatus::EXCURSION_PENDING && blink));
  digitalWrite(PIN_BUZZER, monitor.buzzerOn() && blink);
}
