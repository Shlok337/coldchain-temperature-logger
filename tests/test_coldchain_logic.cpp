// Unit tests for coldchain_logic.h:  g++ -std=c++17 -I../firmware/coldchain test_coldchain_logic.cpp
#include <cmath>
#include <cstdio>
#include "coldchain_logic.h"

static int passed = 0, failed = 0;
#define CHECK(cond) do { if (cond) passed++; else { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

void test_normal_fridge() {
  ColdChainMonitor m;
  CHECK(m.update(4.5f, 0) == TempStatus::OK);
  CHECK(m.update(5.0f, 10) == TempStatus::OK);
  CHECK(m.update(2.0f, 20) == TempStatus::OK);   // exactly 2.0 is allowed
  CHECK(m.update(8.0f, 30) == TempStatus::OK);   // exactly 8.0 is allowed
  CHECK(m.excursion_count == 0);
  CHECK(!m.buzzerOn());
}

void test_door_opened_briefly_no_alarm() {
  ColdChainMonitor m;
  m.update(5.0f, 0);
  CHECK(m.update(9.5f, 60) == TempStatus::EXCURSION_PENDING);   // door open: warm air
  CHECK(m.update(9.0f, 120) == TempStatus::EXCURSION_PENDING);
  CHECK(m.update(6.0f, 180) == TempStatus::OK);                 // door closed within 5 min
  CHECK(m.excursion_count == 1);
  CHECK(m.time_outside_s == 120);                               // from 60 s to 180 s
  CHECK(!m.buzzerOn());
}

void test_power_cut_long_excursion_alarm() {
  ColdChainMonitor m;
  m.update(5.0f, 0);
  m.update(8.5f, 100);
  CHECK(m.update(9.5f, 399) == TempStatus::EXCURSION_PENDING);   // 299 s outside
  CHECK(m.update(10.0f, 400) == TempStatus::ALARM);              // 300 s -> ALARM
  CHECK(m.buzzerOn());
  m.acknowledge();                                               // nurse presses the button
  CHECK(!m.buzzerOn());
  CHECK(m.status == TempStatus::ALARM);                          // still not safe
  CHECK(m.update(7.0f, 900) == TempStatus::OK);
  CHECK(m.max_c == 10.0f);
}

void test_too_cold_is_also_bad() {
  ColdChainMonitor m;
  m.update(1.0f, 0);   // freezing damages vaccines too
  CHECK(m.update(0.5f, 400) == TempStatus::ALARM);
  CHECK(m.min_c == 0.5f);
}

void test_acknowledge_resets_for_next_excursion() {
  ColdChainMonitor m;
  m.update(9.0f, 0);
  m.update(9.0f, 300);
  m.acknowledge();
  m.update(5.0f, 400);    // back to normal
  m.update(9.0f, 500);
  m.update(9.0f, 800);    // new long excursion
  CHECK(m.status == TempStatus::ALARM);
  CHECK(m.buzzerOn());    // the new alarm must sound again
  CHECK(m.excursion_count == 2);
}

void test_sensor_fault_after_3_bad_reads() {
  ColdChainMonitor m;
  m.update(5.0f, 0);
  CHECK(m.update(NAN, 10) == TempStatus::OK);     // one missed reading: ignore
  CHECK(m.update(NAN, 20) == TempStatus::OK);
  CHECK(m.update(NAN, 30) == TempStatus::SENSOR_FAULT);
  CHECK(m.buzzerOn());
  CHECK(m.update(5.0f, 40) == TempStatus::OK);    // sensor back
  CHECK(m.min_c == 5.0f && m.max_c == 5.0f);      // NAN never pollutes min/max
}

int main() {
  test_normal_fridge();
  test_door_opened_briefly_no_alarm();
  test_power_cut_long_excursion_alarm();
  test_too_cold_is_also_bad();
  test_acknowledge_resets_for_next_excursion();
  test_sensor_fault_after_3_bad_reads();
  printf("%d checks passed, %d failed\n", passed, failed);
  return failed ? 1 : 0;
}
