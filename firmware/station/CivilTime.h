#pragma once

#include "StationConfig.h"

#include <stdint.h>
#include <time.h>

struct CivilClock {
  int hour;
  int minute;
  int second;
  bool valid;
};

// Heure civile Europe/Paris (CET/CEST). À appeler après setenv("TZ", ...) / tzset().
inline CivilClock franceCivil(uint32_t unix_utc) {
  CivilClock c;
  c.hour = 0;
  c.minute = 0;
  c.second = 0;
  c.valid = false;
  if (unix_utc < kMinValidUnix) {
    return c;
  }
  time_t t = static_cast<time_t>(unix_utc);
  struct tm tm_local;
  if (localtime_r(&t, &tm_local) == 0) {
    return c;
  }
  c.hour = tm_local.tm_hour;
  c.minute = tm_local.tm_min;
  c.second = tm_local.tm_sec;
  c.valid = true;
  return c;
}
