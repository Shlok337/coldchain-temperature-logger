// coldchain_logic.h - the "brain" of ColdChain Guard.
// No Arduino code here, so it runs on the ESP32 and in PC unit tests.
#pragma once
#include <math.h>
#include <stdint.h>

// Vaccines and many medicines (insulin, some antibiotics) must stay between
// 2 C and 8 C. Leaving that range is called an "excursion".
enum class TempStatus {
  OK,                 // inside 2..8 C
  EXCURSION_PENDING,  // outside, but only for a short time (e.g. fridge door opened)
  ALARM,              // outside for longer than the grace time: medicine may be spoiled
  SENSOR_FAULT        // sensor not answering (3 bad readings in a row)
};

struct ColdChainMonitor {
  // Settings
  float    low_c   = 2.0f;
  float    high_c  = 8.0f;
  uint32_t grace_s = 300;        // 5 minutes outside the range before ALARM
  int      max_bad_reads = 3;

  // Live state
  TempStatus status = TempStatus::OK;
  bool     outside = false;
  uint32_t outside_since_s = 0;
  uint32_t last_time_s = 0;
  int      bad_reads = 0;
  bool     acknowledged = false;

  // Statistics for the report
  float    min_c = 1000, max_c = -1000;
  uint32_t excursion_count = 0;      // how many times it left the range
  uint32_t time_outside_s = 0;       // total seconds spent outside the range

  // Call with every reading. temp_c = NAN means the sensor failed.
  TempStatus update(float temp_c, uint32_t now_s) {
    if (isnan(temp_c)) {
      if (++bad_reads >= max_bad_reads) status = TempStatus::SENSOR_FAULT;
      return status;   // keep the old status for 1-2 bad readings (DHT22 sometimes misses one)
    }
    bad_reads = 0;

    if (temp_c < min_c) min_c = temp_c;
    if (temp_c > max_c) max_c = temp_c;

    bool out_now = temp_c < low_c || temp_c > high_c;
    if (out_now) {
      if (!outside) {                 // just left the safe range
        outside = true;
        outside_since_s = now_s;
        excursion_count++;
      } else {
        time_outside_s += now_s - last_time_s;
      }
      status = (now_s - outside_since_s >= grace_s) ? TempStatus::ALARM
                                                    : TempStatus::EXCURSION_PENDING;
    } else {
      if (outside) time_outside_s += now_s - last_time_s;   // count up to the moment it came back
      outside = false;
      acknowledged = false;
      status = TempStatus::OK;
    }
    last_time_s = now_s;
    return status;
  }

  // Button pressed: silence the buzzer (the red LED stays on until it's safe again).
  void acknowledge() { acknowledged = true; }

  bool buzzerOn() const {
    return (status == TempStatus::ALARM && !acknowledged) || status == TempStatus::SENSOR_FAULT;
  }
};

inline const char* statusName(TempStatus s) {
  switch (s) {
    case TempStatus::OK: return "OK";
    case TempStatus::EXCURSION_PENDING: return "WARN";
    case TempStatus::ALARM: return "ALARM";
    case TempStatus::SENSOR_FAULT: return "SENSOR?";
  }
  return "?";
}
