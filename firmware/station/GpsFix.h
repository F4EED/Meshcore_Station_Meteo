#pragma once

#include "StationConfig.h"

#include <math.h>
#include <stdint.h>

// Un fix GPS est « bon » quand le récepteur annonce une position valide, avec
// assez de satellites, une position non nulle et une date plausible, et que
// cela dure kGpsStableMs sans interruption. L'heure UTC et la position sont
// alors lues d'un même instant.
static constexpr long kGpsMinSatellites = 4;
static constexpr uint32_t kGpsStableMs = 3000;
// Une position déjà enregistrée n'est remplacée que si la station a bougé de plus que ça.
static constexpr double kGpsMoveMeters = 100.0;

struct GpsFix {
  bool valid = false;
  double lat = 0.0;
  double lon = 0.0;
  double alt_m = 0.0;
  uint32_t unix_utc = 0;
  long satellites = 0;
};

inline bool gpsSampleGood(bool provider_valid, long satellites, long lat_e6, long lon_e6, long unix_utc) {
  if (!provider_valid || satellites < kGpsMinSatellites) {
    return false;
  }
  if (lat_e6 == 0 && lon_e6 == 0) {
    return false;
  }
  return unix_utc >= static_cast<long>(kMinValidUnix);
}

// Exige que l'échantillon reste bon pendant kGpsStableMs.
struct GpsGate {
  bool streak = false;
  uint32_t since_ms = 0;

  void reset() { streak = false; }

  bool step(bool good, uint32_t now_ms) {
    if (!good) {
      streak = false;
      return false;
    }
    if (!streak) {
      streak = true;
      since_ms = now_ms;
    }
    return static_cast<uint32_t>(now_ms - since_ms) >= kGpsStableMs;
  }
};

inline double metersBetween(double lat1, double lon1, double lat2, double lon2) {
  const double kPi = 3.14159265358979323846;
  double dlat = (lat2 - lat1) * 111320.0;
  double dlon = (lon2 - lon1) * 111320.0 * cos(lat1 * kPi / 180.0);
  return sqrt(dlat * dlat + dlon * dlon);
}

// manual : la position vient d'un réglage manuel, on n'y touche jamais.
// have_saved : une position est déjà enregistrée (prefs ou fichier GPS).
inline bool shouldSavePosition(bool manual, bool have_saved, double saved_lat, double saved_lon, double lat,
                               double lon) {
  if (manual) {
    return false;
  }
  if (!have_saved) {
    return true;
  }
  return metersBetween(saved_lat, saved_lon, lat, lon) > kGpsMoveMeters;
}
