#pragma once

#include "StationConfig.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Bandes STMET Gaulix (mean / low / high / veryLow / warnLow / warnHigh / veryHigh).
// Hors plage = en dehors de [low, high]. Les autres bornes servent aux pastilles client.

struct Band {
  float mean;
  float low;
  float high;
  float very_low;
  float warn_low;
  float warn_high;
  float very_high;
};

enum class BandId : uint8_t {
  Temp = 0,
  Humidity,
  Pressure,
  Gas,
  Iaq,
  Co2,
  Frost,
  Fire,
  Smoke,
  Count
};

struct StationBands {
  Band band[static_cast<int>(BandId::Count)];
};

inline Band makeBand(float mean, float low, float high, float very_low, float warn_low, float warn_high,
                     float very_high) {
  Band b;
  b.mean = mean;
  b.low = low;
  b.high = high;
  b.very_low = very_low;
  b.warn_low = warn_low;
  b.warn_high = warn_high;
  b.very_high = very_high;
  return b;
}

inline const char* bandName(BandId id) {
  switch (id) {
    case BandId::Temp:
      return "temp";
    case BandId::Humidity:
      return "humidity";
    case BandId::Pressure:
      return "pressure";
    case BandId::Gas:
      return "gas";
    case BandId::Iaq:
      return "iaq";
    case BandId::Co2:
      return "co2";
    case BandId::Frost:
      return "frost";
    case BandId::Fire:
      return "fire";
    case BandId::Smoke:
      return "smoke";
    default:
      return "";
  }
}

inline bool bandFromName(const char* name, BandId* id) {
  for (int i = 0; i < static_cast<int>(BandId::Count); ++i) {
    BandId candidate = static_cast<BandId>(i);
    if (strcmp(name, bandName(candidate)) == 0) {
      *id = candidate;
      return true;
    }
  }
  return false;
}

inline StationBands defaultBands() {
  StationBands s;
  // Chiffres du firmware Gaulix 0.1.2 (y compris les bornes d'affichage).
  s.band[static_cast<int>(BandId::Temp)] = makeBand(15.f, -10.f, 40.f, -20.f, 0.f, 35.f, 45.f);
  s.band[static_cast<int>(BandId::Humidity)] = makeBand(55.f, 20.f, 90.f, 10.f, 30.f, 80.f, 95.f);
  s.band[static_cast<int>(BandId::Pressure)] = makeBand(1013.f, 980.f, 1040.f, 960.f, 990.f, 1030.f, 1050.f);
  s.band[static_cast<int>(BandId::Gas)] = makeBand(50000.f, 5000.f, 1.0e7f, 1000.f, 10000.f, 5.0e6f, 2.0e7f);
  s.band[static_cast<int>(BandId::Iaq)] = makeBand(50.f, 0.f, 150.f, 0.f, 25.f, 100.f, 200.f);
  s.band[static_cast<int>(BandId::Co2)] = makeBand(600.f, 400.f, 1500.f, 350.f, 500.f, 1000.f, 2000.f);
  // Indices 0–100. Les bandes servent à l'affichage et à la commande bands.
  s.band[static_cast<int>(BandId::Frost)] = makeBand(0.f, 0.f, 40.f, 0.f, 0.f, 25.f, 70.f);
  s.band[static_cast<int>(BandId::Fire)] = makeBand(0.f, 0.f, 40.f, 0.f, 0.f, 25.f, 70.f);
  s.band[static_cast<int>(BandId::Smoke)] = makeBand(0.f, 0.f, 40.f, 0.f, 0.f, 25.f, 70.f);
  return s;
}

inline const Band& bandOf(const StationBands& s, BandId id) {
  return s.band[static_cast<int>(id)];
}

inline bool finiteValue(float x) {
  return x - x == 0.0f;  // faux pour NaN et pour l'infini
}

// Une bande est cohérente si tous ses nombres sont finis et rangés ainsi :
// veryLow <= low <= warnLow <= warnHigh <= high <= veryHigh, avec low < high.
// La moyenne est une valeur de référence, elle n'est pas contrainte.
inline bool bandIsValid(const Band& b) {
  if (!finiteValue(b.mean) || !finiteValue(b.low) || !finiteValue(b.high) || !finiteValue(b.very_low) ||
      !finiteValue(b.warn_low) || !finiteValue(b.warn_high) || !finiteValue(b.very_high)) {
    return false;
  }
  return b.very_low <= b.low && b.low <= b.warn_low && b.warn_low <= b.warn_high && b.warn_high <= b.high &&
         b.high <= b.very_high && b.low < b.high;
}

inline bool outsideBand(const Band& b, float value) {
  return value < b.low || value > b.high;
}

// Une ligne « nom mean low high veryLow warnLow warnHigh veryHigh ».
// Renvoie false si la ligne n'est pas une bande (nombres manquants, bornes
// incohérentes) ; la bande n'est alors pas modifiée. Une ligne vide ou un
// commentaire renvoie true sans rien changer.
// Les nombres sont lus avec strtof : sscanf("%f") n'existe pas dans la
// bibliothèque C allégée (newlib-nano) du nRF52 sans option d'édition de liens.
inline bool parseBandLine(const char* line, StationBands* bands) {
  while (*line == ' ' || *line == '\t') {
    ++line;
  }
  if (*line == '\0' || *line == '#' || *line == '\n' || *line == '\r') {
    return true;
  }
  char name[16];
  size_t k = 0;
  while (*line != '\0' && *line != ' ' && *line != '\t' && *line != '\r' && *line != '\n') {
    if (k >= sizeof(name) - 1) {
      return false;
    }
    name[k++] = *line++;
  }
  name[k] = '\0';
  float v[7];
  for (int i = 0; i < 7; ++i) {
    while (*line == ' ' || *line == '\t') {
      ++line;
    }
    if (*line == '\0' || *line == '\r' || *line == '\n') {
      return false;
    }
    char* end = nullptr;
    v[i] = strtof(line, &end);
    if (end == line) {
      return false;
    }
    line = end;
  }
  BandId id;
  if (!bandFromName(name, &id)) {
    return false;
  }
  Band candidate = makeBand(v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
  if (!bandIsValid(candidate)) {
    return false;
  }
  bands->band[static_cast<int>(id)] = candidate;
  return true;
}

// Bandes de départ de cette station : les bandes d'usine, avec la bande de
// pression remplacée si STATION_PRESSURE_BAND est définie à la compilation
// (platformio.ini). La pression mesurée est celle de l'altitude de la station,
// pas ramenée au niveau de la mer. Une valeur incohérente est ignorée.
inline StationBands factoryBands() {
  StationBands b = defaultBands();
#ifdef STATION_PRESSURE_BAND
  parseBandLine("pressure " STATION_PRESSURE_BAND, &b);
#endif
  return b;
}

inline int formatBands(const StationBands& bands, char* dest, int dest_len) {
  int used = 0;
  for (int i = 0; i < static_cast<int>(BandId::Count); ++i) {
    const Band& b = bands.band[i];
    int n = snprintf(dest + used, dest_len > used ? static_cast<size_t>(dest_len - used) : 0,
                     "%s %.9g %.9g %.9g %.9g %.9g %.9g %.9g\n", bandName(static_cast<BandId>(i)), b.mean, b.low,
                     b.high, b.very_low, b.warn_low, b.warn_high, b.very_high);
    if (n < 0) {
      return -1;
    }
    used += n;
  }
  return used;
}
