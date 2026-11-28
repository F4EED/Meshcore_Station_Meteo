#pragma once

#include "CivilTime.h"
#include "DerivedIndices.h"
#include "StationBands.h"
#include "StationConfig.h"

#include <math.h>
#include <stdint.h>

// ---------------------------------------------------------------------------
// Cadence d'envoi de production (README, section « Cadence »).
// Ordre fixe : choc > hors plage > rythme calme (06:00, 12:00, 18:00 Paris).
// Les durées ci-dessous sont en secondes d'horloge civile (heure UNIX).
// ---------------------------------------------------------------------------

static constexpr uint32_t kShockIntervalS = 300;       // choc : 5 min
static constexpr uint32_t kOutOfRangeIntervalS = 3600; // hors plage : 1 h
static constexpr uint32_t kNoClockIntervalS = 21600;   // horloge pas fiable : 6 h
static constexpr uint32_t kMinIntervalS = 60;          // plancher du créneau calme

// Seuils de choc : écart au dernier envoi.
static constexpr float kShockTempC = 3.0f;
static constexpr float kShockRhPts = 15.0f;
static constexpr float kShockPressureHpa = 5.0f;
static constexpr float kShockGasRatio = 0.30f;  // 30 % de la valeur précédente
static constexpr float kShockIaq = 50.0f;
static constexpr float kShockEco2Ppm = 200.0f;
static constexpr float kShockIndexPts = 25.0f;  // gel, feu, fumée

enum class TxMode : uint8_t { Normal = 0, OutOfRange = 1, Shock = 2 };

struct Cadence {
  TxMode mode;
  uint32_t interval_s;
};

inline bool readingJumped(const Reading& cur, const Reading& prev, float delta) {
  return cur.present && prev.present && fabsf(cur.value - prev.value) >= delta;
}

inline bool readingOutside(const Reading& r, const Band& b) {
  return r.present && outsideBand(b, r.value);
}

inline bool isShock(const WeatherSample& cur, const WeatherSample& prev) {
  if (readingJumped(cur.temp_c, prev.temp_c, kShockTempC) || readingJumped(cur.rh, prev.rh, kShockRhPts) ||
      readingJumped(cur.pressure_hpa, prev.pressure_hpa, kShockPressureHpa) ||
      readingJumped(cur.iaq, prev.iaq, kShockIaq) || readingJumped(cur.eco2_ppm, prev.eco2_ppm, kShockEco2Ppm) ||
      readingJumped(cur.frost, prev.frost, kShockIndexPts) || readingJumped(cur.fire, prev.fire, kShockIndexPts) ||
      readingJumped(cur.smoke, prev.smoke, kShockIndexPts)) {
    return true;
  }
  // Gaz : variation relative à lui-même.
  if (cur.gas_ohm.present && prev.gas_ohm.present && prev.gas_ohm.value > 0.0f) {
    float ratio = fabsf(cur.gas_ohm.value - prev.gas_ohm.value) / prev.gas_ohm.value;
    if (ratio >= kShockGasRatio) {
      return true;
    }
  }
  return false;
}

inline bool isOutOfRange(const WeatherSample& s, const StationBands& bands) {
  return readingOutside(s.temp_c, bandOf(bands, BandId::Temp)) || readingOutside(s.rh, bandOf(bands, BandId::Humidity)) ||
         readingOutside(s.pressure_hpa, bandOf(bands, BandId::Pressure)) ||
         readingOutside(s.gas_ohm, bandOf(bands, BandId::Gas)) || readingOutside(s.iaq, bandOf(bands, BandId::Iaq)) ||
         readingOutside(s.eco2_ppm, bandOf(bands, BandId::Co2)) ||
         readingOutside(s.frost, bandOf(bands, BandId::Frost)) || readingOutside(s.fire, bandOf(bands, BandId::Fire)) ||
         readingOutside(s.smoke, bandOf(bands, BandId::Smoke));
}

// Secondes jusqu'au prochain créneau 06:00 / 12:00 / 18:00 (heure de Paris),
// strictement après ref_unix, avec un plancher de 60 s. Horloge invalide : 6 h.
inline uint32_t calmIntervalS(uint32_t ref_unix) {
  CivilClock c = franceCivil(ref_unix);
  if (!c.valid) {
    return kNoClockIntervalS;
  }
  static const uint32_t kSlots[3] = {6u * 3600u, 12u * 3600u, 18u * 3600u};
  uint32_t sod = static_cast<uint32_t>(c.hour) * 3600u + static_cast<uint32_t>(c.minute) * 60u +
                 static_cast<uint32_t>(c.second);
  uint32_t next = 24u * 3600u + kSlots[0];
  for (int i = 0; i < 3; ++i) {
    if (kSlots[i] > sod) {
      next = kSlots[i];
      break;
    }
  }
  uint32_t wait = next - sod;
  return wait < kMinIntervalS ? kMinIntervalS : wait;
}

// ref_unix : instant du dernier envoi (ou « maintenant » avant le premier).
// L'intervalle renvoyé se compte à partir de cet instant.
inline Cadence evaluateCadence(const WeatherSample& cur, bool have_prev, const WeatherSample& prev,
                               const StationBands& bands, uint32_t ref_unix) {
  Cadence c;
  if (have_prev && isShock(cur, prev)) {
    c.mode = TxMode::Shock;
    c.interval_s = kShockIntervalS;
  } else if (isOutOfRange(cur, bands)) {
    c.mode = TxMode::OutOfRange;
    c.interval_s = kOutOfRangeIntervalS;
  } else {
    c.mode = TxMode::Normal;
    c.interval_s = calmIntervalS(ref_unix);
  }
#if defined(STATION_TEST_TX)
  // Phase d'essai : texte et données partent toutes les 30 min, quel que soit le mode.
  c.interval_s = STATION_TEST_INTERVAL_S;
#endif
  return c;
}

inline bool txDue(bool ever_sent, uint32_t now_unix, uint32_t last_unix, uint32_t interval_s) {
  if (!ever_sent) {
    return true;
  }
  return now_unix >= last_unix && (now_unix - last_unix) >= interval_s;
}
