#pragma once

// Texte de mesure pour le GRP_TXT.
// Pas de printf flottant : le nRF en newlib-nano n'a pas %f.

#include "DerivedIndices.h"
#include "StationConfig.h"

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Le texte ne doit pas empêcher le GRP_DATA. S'il ne reste de budget que
// pour une trame, seule la data part.
struct DutyPlan {
  bool send_data;
  bool send_text;
};

inline DutyPlan planDutyTx(uint32_t budget_ms, uint32_t data_ms, uint32_t text_ms, bool want_text) {
  DutyPlan plan;
  plan.send_data = false;
  plan.send_text = false;
  if (budget_ms < data_ms) {
    return plan;
  }
  plan.send_data = true;
  if (want_text && text_ms <= budget_ms - data_ms) {
    plan.send_text = true;
  }
  return plan;
}

inline int appendSep(char* dest, int cap, int used) {
  if (used < 0 || used >= cap - 1) {
    return -1;
  }
  if (used > 0) {
    dest[used++] = ' ';
    dest[used] = 0;
  }
  return used;
}

inline int appendTenths(char* dest, int cap, int used, const char* label, float value) {
  used = appendSep(dest, cap, used);
  if (used < 0) {
    return -1;
  }
  int scaled = static_cast<int>(lroundf(value * 10.0f));
  int neg = scaled < 0;
  if (neg) {
    scaled = -scaled;
  }
  int whole = scaled / 10;
  int frac = scaled % 10;
  int n = snprintf(dest + used, static_cast<size_t>(cap - used), "%s%s%d.%d", label, neg ? "-" : "", whole, frac);
  if (n < 0 || used + n >= cap) {
    return -1;
  }
  return used + n;
}

inline int appendInt(char* dest, int cap, int used, const char* label, int value) {
  used = appendSep(dest, cap, used);
  if (used < 0) {
    return -1;
  }
  int n = snprintf(dest + used, static_cast<size_t>(cap - used), "%s%d", label, value);
  if (n < 0 || used + n >= cap) {
    return -1;
  }
  return used + n;
}

// Ligne courte : grandeurs présentes, dont rosée, ressenti et indices.
inline int formatMeteoLine(const WeatherSample& sample, char* dest, int cap) {
  if (dest == nullptr || cap < 8) {
    return -1;
  }
  dest[0] = 0;
  int used = 0;
  if (sample.temp_c.present) {
    used = appendTenths(dest, cap, used, "T ", sample.temp_c.value);
  }
  if (sample.rh.present) {
    used = appendTenths(dest, cap, used, "HR ", sample.rh.value);
  }
  if (sample.pressure_hpa.present) {
    used = appendTenths(dest, cap, used, "P ", sample.pressure_hpa.value);
  }
  if (sample.dew_c.present) {
    used = appendTenths(dest, cap, used, "rosée ", sample.dew_c.value);
  }
  if (sample.feels_c.present) {
    used = appendTenths(dest, cap, used, "ressenti ", sample.feels_c.value);
  }
  if (sample.frost.present) {
    used = appendInt(dest, cap, used, "gel ", static_cast<int>(lroundf(sample.frost.value)));
  }
  if (sample.fire.present) {
    used = appendInt(dest, cap, used, "feu ", static_cast<int>(lroundf(sample.fire.value)));
  }
  if (sample.smoke.present) {
    used = appendInt(dest, cap, used, "fumée ", static_cast<int>(lroundf(sample.smoke.value)));
  }
  if (used <= 0) {
    return -1;
  }
  return used;
}

// Message de démarrage, lisible par tout compagnon réglé sur le canal.
// Renvoie la longueur écrite, ou -1 si le texte ne tient pas dans cap.
inline int formatBootText(const char* node_name, char* dest, int cap) {
  if (dest == nullptr || cap <= 0) {
    return -1;
  }
  int n = snprintf(dest, static_cast<size_t>(cap), "Station météo %s allumée", node_name);
  if (n < 0 || n >= cap) {
    return -1;
  }
  return n;
}
