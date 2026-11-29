#pragma once

// Carnet des capteurs entendus sur #germacrisepublic.
// Pas d'Arduino : les tests hôtes l'utilisent tel quel.

#include "LppEncoder.h"
#include "StationConfig.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static constexpr int kMeteoMetrics = 12;
static constexpr int kMeteoSensors = 6;
static constexpr int kMeteoHistory = 48;
static constexpr uint32_t kMeteoKeepS = 24u * 3600u;
static constexpr uint32_t kMeteoWindowS = 12u * 3600u;
static constexpr uint32_t kMeteoBindS = 45u;
static constexpr int kMeteoName = 28;

// complet : tableau actuel, avec la courbe. large : valeurs en gros, flèches, sans la courbe.
static constexpr int kLayoutFull = 0;
static constexpr int kLayoutLarge = 1;

static constexpr int kTrendNone = 0;
static constexpr int kTrendDown = 1;
static constexpr int kTrendFlat = 2;
static constexpr int kTrendUp = 3;

enum MeteoMetric : uint8_t {
  kMetricTemp = 0,
  kMetricHr,
  kMetricPressure,
  kMetricDew,
  kMetricFeels,
  kMetricGas,
  kMetricIaq,
  kMetricEco2,
  kMetricFrost,
  kMetricFire,
  kMetricSmoke,
  kMetricBatt,
};

struct MeteoSample {
  uint32_t unix_s;
  int32_t value[kMeteoMetrics];
  uint16_t mask;
};

struct MeteoSensor {
  char name[kMeteoName];
  uint8_t prefix[4];
  uint8_t prefix_len;
  uint8_t from_advert;
  int8_t snr4;
  MeteoSample latest;
  MeteoSample hist[kMeteoHistory];
  uint8_t hist_count;
  uint32_t last_unix;
};

struct MeteoPlot {
  int x;
  int y;
};

inline bool meteoHas(const MeteoSample& sample, int metric) {
  return metric >= 0 && metric < kMeteoMetrics && (sample.mask & (1u << metric)) != 0;
}

inline const char* meteoChip(int metric) {
  switch (metric) {
    case kMetricTemp:
      return "T";
    case kMetricHr:
      return "HR";
    case kMetricPressure:
      return "P";
    case kMetricDew:
      return "Rs";
    case kMetricFeels:
      return "Rf";
    case kMetricGas:
      return "Gz";
    case kMetricIaq:
      return "IQ";
    case kMetricEco2:
      return "CO";
    case kMetricFrost:
      return "Gl";
    case kMetricFire:
      return "Fe";
    case kMetricSmoke:
      return "Fu";
    case kMetricBatt:
      return "Bt";
    default:
      return "?";
  }
}

inline const char* meteoUnit(int metric) {
  switch (metric) {
    case kMetricTemp:
    case kMetricDew:
    case kMetricFeels:
      return "C";
    case kMetricHr:
      return "%";
    case kMetricPressure:
      return "hPa";
    default:
      return "";
  }
}

inline const char* meteoMetricName(int metric) {
  switch (metric) {
    case kMetricTemp:
      return "T";
    case kMetricHr:
      return "HR";
    case kMetricPressure:
      return "P";
    case kMetricDew:
      return "rosee";
    case kMetricFeels:
      return "ressenti";
    case kMetricGas:
      return "gaz";
    case kMetricIaq:
      return "IAQ";
    case kMetricEco2:
      return "eCO2";
    case kMetricFrost:
      return "gel";
    case kMetricFire:
      return "feu";
    case kMetricSmoke:
      return "fumee";
    case kMetricBatt:
      return "bat";
    default:
      return "?";
  }
}

inline int meteoFormatTenths(char* dst, int cap, int32_t tenths) {
  if (dst == nullptr || cap < 2) {
    return -1;
  }
  int neg = tenths < 0;
  int32_t v = neg ? -tenths : tenths;
  int n = snprintf(dst, static_cast<size_t>(cap), "%s%ld.%ld", neg ? "-" : "", static_cast<long>(v / 10),
                   static_cast<long>(v % 10));
  if (n < 0 || n >= cap) {
    return -1;
  }
  return n;
}

inline int meteoFormatValue(char* dst, int cap, int metric, int32_t value) {
  if (dst == nullptr || cap < 2) {
    return -1;
  }
  int n = -1;
  switch (metric) {
    case kMetricTemp:
    case kMetricDew:
    case kMetricFeels:
    case kMetricHr:
    case kMetricPressure:
      n = meteoFormatTenths(dst, cap, value);
      break;
    case kMetricGas:
      if (value >= 100000) {
        n = snprintf(dst, static_cast<size_t>(cap), "%ldk", static_cast<long>(value / 1000));
      } else {
        n = snprintf(dst, static_cast<size_t>(cap), "%ld", static_cast<long>(value));
      }
      break;
    case kMetricBatt: {
      int32_t v = value < 0 ? 0 : value;
      n = snprintf(dst, static_cast<size_t>(cap), "%ld.%02ld", static_cast<long>(v / 1000),
                   static_cast<long>((v % 1000) / 10));
      break;
    }
    default:
      n = snprintf(dst, static_cast<size_t>(cap), "%ld", static_cast<long>(value));
      break;
  }
  if (n < 0 || n >= cap) {
    return -1;
  }
  return n;
}

inline bool meteoDeltaFlat(int metric, int32_t older, int32_t newer) {
  int32_t d = newer - older;
  if (d < 0) {
    d = -d;
  }
  switch (metric) {
    case kMetricTemp:
    case kMetricDew:
    case kMetricFeels:
      return d < 3;
    case kMetricHr:
      return d < 20;
    case kMetricPressure:
      return d < 5;
    case kMetricGas:
      if (older < 0) {
        older = -older;
      }
      if (older < 1000) {
        return d < 1000;
      }
      return d * 20 < older;
    case kMetricIaq:
      return d < 5;
    case kMetricEco2:
      return d < 20;
    case kMetricFrost:
    case kMetricFire:
    case kMetricSmoke:
      return d < 2;
    case kMetricBatt:
      return d < 30;
    default:
      return d == 0;
  }
}

inline int meteoFormatDelta(char* dst, int cap, int metric, int32_t delta, bool flat) {
  if (dst == nullptr || cap < 2) {
    return -1;
  }
  if (flat) {
    if (cap < 2) {
      return -1;
    }
    dst[0] = '=';
    dst[1] = 0;
    return 1;
  }
  const char* sign = delta > 0 ? "+" : "";
  int n = -1;
  switch (metric) {
    case kMetricTemp:
    case kMetricDew:
    case kMetricFeels:
    case kMetricHr:
    case kMetricPressure:
      n = snprintf(dst, static_cast<size_t>(cap), "%s", sign);
      if (n < 0 || n >= cap) {
        return -1;
      }
      {
        int rest = meteoFormatTenths(dst + (delta > 0 ? n : 0), cap - (delta > 0 ? n : 0), delta);
        if (rest < 0) {
          return -1;
        }
        n = delta > 0 ? n + rest : rest;
      }
      break;
    default: {
      int32_t shown = delta;
      if (metric == kMetricGas && (shown >= 100000 || shown <= -100000)) {
        n = snprintf(dst, static_cast<size_t>(cap), "%s%ldk", sign, static_cast<long>(shown / 1000));
      } else if (metric == kMetricBatt) {
        int neg = shown < 0;
        int32_t v = neg ? -shown : shown;
        n = snprintf(dst, static_cast<size_t>(cap), "%s%ld.%02ld", neg ? "-" : sign, static_cast<long>(v / 1000),
                     static_cast<long>((v % 1000) / 10));
      } else {
        n = snprintf(dst, static_cast<size_t>(cap), "%s%ld", sign, static_cast<long>(shown));
      }
      break;
    }
  }
  if (n < 0 || n >= cap) {
    return -1;
  }
  return n;
}

inline int meteoDaysInMonth(int year, int month) {
  static const int kDays[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month == 2 && (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))) {
    return 29;
  }
  if (month < 1 || month > 12) {
    return 30;
  }
  return kDays[month];
}

inline int meteoCivilDays(int year, int month, int day) {
  int y = year - (month <= 2 ? 1 : 0);
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = static_cast<unsigned>(y - era * 400);
  unsigned doy = (153u * static_cast<unsigned>(month + (month > 2 ? -3 : 9)) + 2u) / 5u + static_cast<unsigned>(day) - 1u;
  unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097 + static_cast<int>(doe) - 719468;
}

inline void meteoCivilFromUnix(uint32_t unix_s, int* year, int* month, int* day, int* hour, int* minute) {
  int days = static_cast<int>(unix_s / 86400u);
  int sod = static_cast<int>(unix_s % 86400u);
  int z = days + 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = static_cast<unsigned>(z - era * 146097);
  unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
  int y = static_cast<int>(yoe) + era * 400;
  unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
  unsigned mp = (5u * doy + 2u) / 153u;
  unsigned d = doy - (153u * mp + 2u) / 5u + 1u;
  unsigned m = mp < 10u ? mp + 3u : mp - 9u;
  y += (m <= 2u) ? 1 : 0;
  if (year != nullptr) {
    *year = y;
  }
  if (month != nullptr) {
    *month = static_cast<int>(m);
  }
  if (day != nullptr) {
    *day = static_cast<int>(d);
  }
  if (hour != nullptr) {
    *hour = sod / 3600;
  }
  if (minute != nullptr) {
    *minute = (sod % 3600) / 60;
  }
}

inline int meteoLastSunday(int year, int month) {
  int day = meteoDaysInMonth(year, month);
  int weekday = (meteoCivilDays(year, month, day) + 4) % 7;
  if (weekday < 0) {
    weekday += 7;
  }
  return day - weekday;
}

// Heure murale Europe/Paris. L'horloge du compagnon reste en UTC.
inline int meteoParisOffsetS(uint32_t unix_utc) {
  int year = 1970;
  meteoCivilFromUnix(unix_utc, &year, nullptr, nullptr, nullptr, nullptr);
  uint32_t start = static_cast<uint32_t>(meteoCivilDays(year, 3, meteoLastSunday(year, 3))) * 86400u + 3600u;
  uint32_t end = static_cast<uint32_t>(meteoCivilDays(year, 10, meteoLastSunday(year, 10))) * 86400u + 3600u;
  if (unix_utc >= start && unix_utc < end) {
    return 2 * 3600;
  }
  return 3600;
}

// Date et heure de la réception, à la place du délai écoulé.
inline int meteoFormatReception(char* dst, int cap, uint32_t unix_s, bool with_year) {
  if (dst == nullptr || cap < 8) {
    return -1;
  }
  if (unix_s == 0 || unix_s < kMinValidUnix) {
    int n = snprintf(dst, static_cast<size_t>(cap), "attente");
    if (n < 0 || n >= cap) {
      return -1;
    }
    return n;
  }
  uint32_t local = unix_s + static_cast<uint32_t>(meteoParisOffsetS(unix_s));
  int year = 1970;
  int month = 1;
  int day = 1;
  int hour = 0;
  int minute = 0;
  meteoCivilFromUnix(local, &year, &month, &day, &hour, &minute);
  int n;
  if (with_year) {
    n = snprintf(dst, static_cast<size_t>(cap), "%02d/%02d/%04d %02d:%02d", day, month, year, hour, minute);
  } else {
    n = snprintf(dst, static_cast<size_t>(cap), "%02d/%02d %02d:%02d", day, month, hour, minute);
  }
  if (n < 0 || n >= cap) {
    return -1;
  }
  return n;
}

inline int meteoFormatAge(char* dst, int cap, uint32_t age_s) {
  if (dst == nullptr || cap < 4) {
    return -1;
  }
  int n;
  if (age_s < 60) {
    n = snprintf(dst, static_cast<size_t>(cap), "<1m");
  } else if (age_s < 3600) {
    n = snprintf(dst, static_cast<size_t>(cap), "%lum", static_cast<unsigned long>(age_s / 60));
  } else if (age_s < 86400) {
    n = snprintf(dst, static_cast<size_t>(cap), "%luh", static_cast<unsigned long>(age_s / 3600));
  } else {
    n = snprintf(dst, static_cast<size_t>(cap), "%luj", static_cast<unsigned long>(age_s / 86400));
  }
  if (n < 0 || n >= cap) {
    return -1;
  }
  return n;
}

// Secondes avant que le libellé d'âge change. Au moins 1.
inline uint32_t meteoAgeStepS(uint32_t age_s) {
  uint32_t step;
  if (age_s < 60) {
    step = 60 - age_s;
  } else if (age_s < 3600) {
    step = 60 - (age_s % 60);
  } else {
    step = 3600 - (age_s % 3600);
  }
  return step == 0 ? 1 : step;
}

inline int meteoLayoutSeries(const int32_t* values, int count, int x, int y, int w, int h, MeteoPlot* out) {
  if (values == nullptr || out == nullptr || count <= 0 || w < 2 || h < 2) {
    return 0;
  }
  int32_t lo = values[0];
  int32_t hi = values[0];
  for (int i = 1; i < count; ++i) {
    if (values[i] < lo) {
      lo = values[i];
    }
    if (values[i] > hi) {
      hi = values[i];
    }
  }
  if (hi == lo) {
    hi = lo + 1;
  }
  for (int i = 0; i < count; ++i) {
    int px = count == 1 ? x + w / 2 : x + static_cast<int>((static_cast<int64_t>(i) * (w - 1)) / (count - 1));
    int rel = static_cast<int>(((static_cast<int64_t>(values[i] - lo)) * (h - 1)) / (hi - lo));
    out[i].x = px;
    out[i].y = y + (h - 1) - rel;
  }
  return count;
}

class MeteoBook {
 public:
  MeteoBook() {
    clear();
    // L'écran suit la station tant que l'utilisateur n'en choisit pas une autre.
    seedStation();
  }

  void clear() {
    memset(sensors_, 0, sizeof(sensors_));
    count_ = 0;
    followed_ = -1;
    metric_ = kMetricTemp;
    layout_ = kLayoutLarge;
    dirty_ = false;
    pending_ = false;
    pending_name_[0] = 0;
    pending_until_ = 0;
  }

  int count() const { return count_; }
  int followed() const { return followed_; }
  int metric() const { return metric_; }
  int layout() const { return layout_; }

  void setLayout(int layout) {
    if (layout != kLayoutFull && layout != kLayoutLarge) {
      return;
    }
    if (layout == layout_) {
      return;
    }
    layout_ = layout;
    dirty_ = true;
  }

  // 12 h : monte, descend, ou stable. Aucun sens s'il n'y a pas de point plus ancien.
  int trendDir(int index, int metric) const {
    int32_t delta = 0;
    if (!trend(index, metric, &delta, nullptr)) {
      return kTrendNone;
    }
    const MeteoSensor* slot = sensor(index);
    if (slot == nullptr || !meteoHas(slot->latest, metric)) {
      return kTrendNone;
    }
    int32_t older = slot->latest.value[metric] - delta;
    if (meteoDeltaFlat(metric, older, slot->latest.value[metric])) {
      return kTrendFlat;
    }
    if (delta > 0) {
      return kTrendUp;
    }
    if (delta < 0) {
      return kTrendDown;
    }
    return kTrendFlat;
  }
  bool dirty() const { return dirty_; }
  void clearDirty() { dirty_ = false; }

  const MeteoSensor* sensor(int index) const {
    if (index < 0 || index >= count_) {
      return nullptr;
    }
    return &sensors_[index];
  }

  void setMetric(int metric) {
    if (metric < 0 || metric >= kMeteoMetrics || metric == metric_) {
      return;
    }
    metric_ = metric;
    dirty_ = true;
  }

  void cycleMetric(int dir) {
    int next = metric_ + (dir < 0 ? -1 : 1);
    if (next < 0) {
      next = kMeteoMetrics - 1;
    }
    if (next >= kMeteoMetrics) {
      next = 0;
    }
    metric_ = next;
    dirty_ = true;
  }

  void cycleFollowed(int dir) {
    if (count_ <= 0) {
      return;
    }
    int cur = followed_ < 0 ? 0 : followed_;
    int next = cur + (dir < 0 ? -1 : 1);
    if (next < 0) {
      next = count_ - 1;
    }
    if (next >= count_) {
      next = 0;
    }
    followed_ = next;
    dirty_ = true;
  }

  bool selectFollowed(int index) {
    if (index < 0 || index >= count_) {
      return false;
    }
    followed_ = index;
    dirty_ = true;
    return true;
  }

  int noteAdvert(const char* name, const uint8_t* pub, int pub_len, uint32_t now) {
    if (name == nullptr || name[0] == 0) {
      return -1;
    }
    int prefix_len = pub_len < 0 ? 0 : pub_len;
    if (prefix_len > 4) {
      prefix_len = 4;
    }
    int idx = -1;
    if (prefix_len > 0 && pub != nullptr) {
      idx = findPrefix(pub, prefix_len);
    }
    if (idx < 0) {
      idx = findName(name);
    }
    if (idx < 0) {
      idx = allocate(now);
    }
    if (idx < 0) {
      return -1;
    }
    MeteoSensor& slot = sensors_[idx];
    bool renamed = strcmp(slot.name, name) != 0;
    if (renamed) {
      copyName(slot.name, name);
    }
    bool prefix_new = false;
    if (prefix_len > 0 && pub != nullptr) {
      prefix_new = slot.prefix_len != static_cast<uint8_t>(prefix_len) ||
                   memcmp(slot.prefix, pub, static_cast<size_t>(prefix_len)) != 0;
      if (prefix_new) {
        memcpy(slot.prefix, pub, static_cast<size_t>(prefix_len));
        slot.prefix_len = static_cast<uint8_t>(prefix_len);
      }
    }
    if (renamed || prefix_new || !slot.from_advert) {
      dirty_ = true;
    }
    slot.from_advert = 1;
    ensureFollowed(idx);
    return idx;
  }

  // Texte « Nom: … ». Le préfixe de chemin, s'il existe, relie le nom au capteur.
  int noteText(const char* text, const uint8_t* origin, int origin_len, uint32_t now) {
    char name[kMeteoName];
    if (!splitSender(text, name, sizeof(name))) {
      return -1;
    }
    int prefix_len = origin_len < 0 ? 0 : origin_len;
    if (prefix_len > 4) {
      prefix_len = 4;
    }
    if (prefix_len > 0 && origin != nullptr) {
      int idx = findPrefix(origin, prefix_len);
      if (idx < 0) {
        idx = findName(name);
      }
      if (idx < 0) {
        idx = allocate(now);
      }
      if (idx < 0) {
        return -1;
      }
      MeteoSensor& slot = sensors_[idx];
      if (!slot.from_advert || synthetic(slot.name)) {
        copyName(slot.name, name);
      }
      memcpy(slot.prefix, origin, static_cast<size_t>(prefix_len));
      slot.prefix_len = static_cast<uint8_t>(prefix_len);
      dirty_ = true;
      ensureFollowed(idx);
      return idx;
    }
    copyName(pending_name_, name);
    pending_until_ = now + kMeteoBindS;
    pending_ = true;
    return -1;
  }

  // GRP_DATA 0xFF42. origin_len 0 : trame entendue en direct, sans hash d'émetteur.
  int noteLpp(const uint8_t* origin, int origin_len, const uint8_t* lpp, int lpp_len, uint32_t now, int snr4) {
    MeteoSample sample;
    if (!decodeSample(lpp, lpp_len, now, &sample)) {
      return -1;
    }
    int prefix_len = origin_len < 0 ? 0 : origin_len;
    if (prefix_len > 4) {
      prefix_len = 4;
    }
    int idx = -1;
    if (prefix_len > 0 && origin != nullptr) {
      idx = findPrefix(origin, prefix_len);
      if (idx < 0) {
        int home = findName(kNodeName);
        if (home >= 0 && sensors_[home].prefix_len == 0) {
          // Flood entendu avant l'annonce : c'est la station suivie, pas un second capteur.
          idx = home;
          memcpy(sensors_[idx].prefix, origin, static_cast<size_t>(prefix_len));
          sensors_[idx].prefix_len = static_cast<uint8_t>(prefix_len);
        } else {
          idx = allocate(now);
          if (idx < 0) {
            return -1;
          }
          hexName(sensors_[idx].name, origin, prefix_len);
          memcpy(sensors_[idx].prefix, origin, static_cast<size_t>(prefix_len));
          sensors_[idx].prefix_len = static_cast<uint8_t>(prefix_len);
        }
      }
    } else if (pending_ && now <= pending_until_ && pending_name_[0] != 0) {
      idx = findName(pending_name_);
      if (idx < 0) {
        idx = allocate(now);
        if (idx < 0) {
          return -1;
        }
        copyName(sensors_[idx].name, pending_name_);
      }
      pending_ = false;
    } else {
      // Trame sans préfixe : elle vient de la station entendue en direct.
      idx = findName(kNodeName);
      if (idx < 0) {
        idx = allocate(now);
        if (idx < 0) {
          return -1;
        }
        copyName(sensors_[idx].name, kNodeName);
      }
    }
    push(sensors_[idx], sample, now, snr4);
    ensureFollowed(idx);
    dirty_ = true;
    return idx;
  }

  bool trend(int index, int metric, int32_t* delta, uint32_t* span_s) const {
    const MeteoSensor* slot = sensor(index);
    if (slot == nullptr || !meteoHas(slot->latest, metric) || slot->latest.unix_s == 0) {
      return false;
    }
    uint32_t now = slot->latest.unix_s;
    const MeteoSample* older = nullptr;
    for (int i = 0; i < slot->hist_count; ++i) {
      const MeteoSample& item = slot->hist[i];
      if (!meteoHas(item, metric) || item.unix_s == 0 || item.unix_s > now) {
        continue;
      }
      if (now - item.unix_s > kMeteoWindowS) {
        continue;
      }
      if (item.unix_s == now) {
        continue;
      }
      if (older == nullptr || item.unix_s < older->unix_s) {
        older = &item;
      }
    }
    if (older == nullptr) {
      return false;
    }
    if (delta != nullptr) {
      *delta = slot->latest.value[metric] - older->value[metric];
    }
    if (span_s != nullptr) {
      *span_s = now - older->unix_s;
    }
    return true;
  }

  int series(int index, int metric, uint32_t now, int32_t* values, uint32_t* times, int max_n) const {
    const MeteoSensor* slot = sensor(index);
    if (slot == nullptr || values == nullptr || max_n <= 0) {
      return 0;
    }
    int n = 0;
    for (int i = 0; i < slot->hist_count && n < max_n; ++i) {
      const MeteoSample& item = slot->hist[i];
      if (!meteoHas(item, metric) || item.unix_s == 0 || item.unix_s > now) {
        continue;
      }
      if (now >= kMinValidUnix && item.unix_s >= kMinValidUnix && now - item.unix_s > kMeteoWindowS) {
        continue;
      }
      if ((now < kMinValidUnix || item.unix_s < kMinValidUnix) && now >= item.unix_s &&
          now - item.unix_s > kMeteoWindowS) {
        continue;
      }
      values[n] = item.value[metric];
      if (times != nullptr) {
        times[n] = item.unix_s;
      }
      ++n;
    }
    return n;
  }

  int exportState(uint8_t* dst, int cap) const {
    int need = 5 + count_ * (kMeteoName + 6 + kMeteoHistory * static_cast<int>(sizeof(MeteoSample)));
    if (dst == nullptr || cap < need) {
      return -1;
    }
    int o = 0;
    dst[o++] = 2;
    dst[o++] = static_cast<uint8_t>(count_);
    dst[o++] = static_cast<uint8_t>(followed_ < 0 ? 0xff : followed_);
    dst[o++] = static_cast<uint8_t>(metric_);
    dst[o++] = static_cast<uint8_t>(layout_);
    for (int i = 0; i < count_; ++i) {
      const MeteoSensor& slot = sensors_[i];
      memcpy(dst + o, slot.name, kMeteoName);
      o += kMeteoName;
      dst[o++] = slot.prefix_len;
      memcpy(dst + o, slot.prefix, 4);
      o += 4;
      dst[o++] = slot.hist_count;
      for (int h = 0; h < kMeteoHistory; ++h) {
        memcpy(dst + o, &slot.hist[h], sizeof(MeteoSample));
        o += static_cast<int>(sizeof(MeteoSample));
      }
    }
    return o;
  }

  bool importState(const uint8_t* src, int len) {
    if (src == nullptr || len < 4 || (src[0] != 1 && src[0] != 2)) {
      return false;
    }
    int count = src[1];
    if (count < 0 || count > kMeteoSensors) {
      return false;
    }
    int header = src[0] == 2 ? 5 : 4;
    int need = header + count * (kMeteoName + 6 + kMeteoHistory * static_cast<int>(sizeof(MeteoSample)));
    if (len < need) {
      return false;
    }
    clear();
    int o = 1;
    count_ = src[o++];
    followed_ = src[o] == 0xff ? -1 : src[o];
    o++;
    metric_ = src[o++];
    if (metric_ < 0 || metric_ >= kMeteoMetrics) {
      metric_ = kMetricTemp;
    }
    if (src[0] == 2) {
      layout_ = src[o++];
      if (layout_ != kLayoutFull && layout_ != kLayoutLarge) {
        layout_ = kLayoutLarge;
      }
    }
    for (int i = 0; i < count_; ++i) {
      MeteoSensor& slot = sensors_[i];
      memcpy(slot.name, src + o, kMeteoName);
      slot.name[kMeteoName - 1] = 0;
      o += kMeteoName;
      slot.prefix_len = src[o++];
      if (slot.prefix_len > 4) {
        slot.prefix_len = 4;
      }
      memcpy(slot.prefix, src + o, 4);
      o += 4;
      slot.hist_count = src[o++];
      if (slot.hist_count > kMeteoHistory) {
        slot.hist_count = kMeteoHistory;
      }
      for (int h = 0; h < kMeteoHistory; ++h) {
        memcpy(&slot.hist[h], src + o, sizeof(MeteoSample));
        o += static_cast<int>(sizeof(MeteoSample));
      }
      if (slot.hist_count > 0) {
        slot.latest = slot.hist[slot.hist_count - 1];
        slot.last_unix = slot.latest.unix_s;
      }
    }
    if (followed_ >= count_) {
      followed_ = count_ > 0 ? 0 : -1;
    }
    dirty_ = false;
    return true;
  }

 private:
  MeteoSensor sensors_[kMeteoSensors];
  int count_;
  int followed_;
  int metric_;
  int layout_;
  bool dirty_;
  bool pending_;
  char pending_name_[kMeteoName];
  uint32_t pending_until_;

  static void copyName(char* dst, const char* src) {
    int i = 0;
    while (src[i] != 0 && i < kMeteoName - 1) {
      dst[i] = src[i];
      ++i;
    }
    dst[i] = 0;
  }

  static bool synthetic(const char* name) {
    if (name == nullptr || name[0] == 0 || strcmp(name, "direct") == 0) {
      return true;
    }
    if (name[0] != 'h') {
      return false;
    }
    int n = 0;
    for (int i = 1; name[i] != 0; ++i) {
      char c = name[i];
      bool hex = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
      if (!hex) {
        return false;
      }
      ++n;
    }
    return n >= 2 && (n % 2) == 0;
  }

  static void hexName(char* dst, const uint8_t* prefix, int len) {
    static const char* kHex = "0123456789ABCDEF";
    dst[0] = 'h';
    int o = 1;
    for (int i = 0; i < len && o + 2 < kMeteoName; ++i) {
      dst[o++] = kHex[prefix[i] >> 4];
      dst[o++] = kHex[prefix[i] & 0x0f];
    }
    dst[o] = 0;
  }

  static bool splitSender(const char* text, char* name, int cap) {
    if (text == nullptr || name == nullptr || cap < 2) {
      return false;
    }
    const char* colon = strchr(text, ':');
    if (colon == nullptr || colon == text || colon[1] != ' ') {
      return false;
    }
    int n = static_cast<int>(colon - text);
    while (n > 0 && text[n - 1] == ' ') {
      --n;
    }
    if (n <= 0) {
      return false;
    }
    if (n >= cap) {
      n = cap - 1;
    }
    memcpy(name, text, static_cast<size_t>(n));
    name[n] = 0;
    return true;
  }

  static int32_t scaledTenths(float value) {
    return static_cast<int32_t>(lroundf(value * 10.0f));
  }

  static bool decodeSample(const uint8_t* lpp, int len, uint32_t now, MeteoSample* out) {
    if (lpp == nullptr || len <= 0 || out == nullptr) {
      return false;
    }
    memset(out, 0, sizeof(*out));
    out->unix_s = now;
    float value = 0;
    if (lppFind(lpp, len, kLppChBme, kLppTemperature, &value)) {
      out->value[kMetricTemp] = scaledTenths(value);
      out->mask |= 1u << kMetricTemp;
    }
    if (lppFind(lpp, len, kLppChBme, kLppHumidity, &value)) {
      out->value[kMetricHr] = scaledTenths(value);
      out->mask |= 1u << kMetricHr;
    }
    if (lppFind(lpp, len, kLppChBme, kLppPressure, &value)) {
      out->value[kMetricPressure] = scaledTenths(value);
      out->mask |= 1u << kMetricPressure;
    }
    if (lppFind(lpp, len, kLppChBme, kLppGeneric, &value)) {
      out->value[kMetricGas] = static_cast<int32_t>(lroundf(value));
      out->mask |= 1u << kMetricGas;
    }
    if (lppFind(lpp, len, kLppChBme, kLppConcentration, &value)) {
      out->value[kMetricEco2] = static_cast<int32_t>(lroundf(value));
      out->mask |= 1u << kMetricEco2;
    }
    if (lppFind(lpp, len, kLppChIaq, kLppGeneric, &value)) {
      out->value[kMetricIaq] = static_cast<int32_t>(lroundf(value));
      out->mask |= 1u << kMetricIaq;
    }
    if (lppFind(lpp, len, kLppChFrost, kLppPercentage, &value)) {
      out->value[kMetricFrost] = static_cast<int32_t>(lroundf(value));
      out->mask |= 1u << kMetricFrost;
    }
    if (lppFind(lpp, len, kLppChFire, kLppPercentage, &value)) {
      out->value[kMetricFire] = static_cast<int32_t>(lroundf(value));
      out->mask |= 1u << kMetricFire;
    }
    if (lppFind(lpp, len, kLppChSmoke, kLppPercentage, &value)) {
      out->value[kMetricSmoke] = static_cast<int32_t>(lroundf(value));
      out->mask |= 1u << kMetricSmoke;
    }
    if (lppFind(lpp, len, kLppChDew, kLppTemperature, &value)) {
      out->value[kMetricDew] = scaledTenths(value);
      out->mask |= 1u << kMetricDew;
    }
    if (lppFind(lpp, len, kLppChFeels, kLppTemperature, &value)) {
      out->value[kMetricFeels] = scaledTenths(value);
      out->mask |= 1u << kMetricFeels;
    }
    if (lppFind(lpp, len, kLppChNode, kLppVoltage, &value)) {
      out->value[kMetricBatt] = static_cast<int32_t>(lroundf(value * 1000.0f));
      out->mask |= 1u << kMetricBatt;
    }
    return out->mask != 0;
  }

  int findPrefix(const uint8_t* prefix, int len) const {
    int best = -1;
    int best_len = 0;
    for (int i = 0; i < count_; ++i) {
      int n = sensors_[i].prefix_len < len ? sensors_[i].prefix_len : len;
      if (n <= 0) {
        continue;
      }
      if (memcmp(sensors_[i].prefix, prefix, static_cast<size_t>(n)) != 0) {
        continue;
      }
      if (n > best_len) {
        best = i;
        best_len = n;
      }
    }
    return best;
  }

  int findName(const char* name) const {
    for (int i = 0; i < count_; ++i) {
      if (strcmp(sensors_[i].name, name) == 0) {
        return i;
      }
    }
    return -1;
  }

  void seedStation() {
    if (findName(kNodeName) >= 0) {
      return;
    }
    int idx = allocate(0);
    if (idx < 0) {
      return;
    }
    copyName(sensors_[idx].name, kNodeName);
    followed_ = idx;
  }

  int allocate(uint32_t now) {
    if (count_ < kMeteoSensors) {
      int idx = count_++;
      memset(&sensors_[idx], 0, sizeof(sensors_[idx]));
      return idx;
    }
    int victim = -1;
    uint32_t oldest = 0xffffffffu;
    for (int i = 0; i < count_; ++i) {
      if (i == followed_) {
        continue;
      }
      uint32_t stamp = sensors_[i].last_unix == 0 ? 0 : sensors_[i].last_unix;
      if (victim < 0 || stamp < oldest) {
        victim = i;
        oldest = stamp;
      }
    }
    if (victim < 0) {
      return -1;
    }
    memset(&sensors_[victim], 0, sizeof(sensors_[victim]));
    (void)now;
    return victim;
  }

  void ensureFollowed(int idx) {
    if (followed_ < 0 || followed_ >= count_) {
      followed_ = idx;
    }
  }

  static bool inFuture(uint32_t sample, uint32_t now) {
    if (sample <= now + 120) {
      return false;
    }
    if (now >= kMinValidUnix) {
      return true;
    }
    if (sample >= kMinValidUnix) {
      return false;
    }
    return true;
  }

  static bool tooOld(uint32_t sample, uint32_t now) {
    if (now < sample) {
      return false;
    }
    if (now < kMinValidUnix || sample < kMinValidUnix) {
      if (now >= kMinValidUnix && sample < kMinValidUnix) {
        return true;
      }
      return now - sample > kMeteoKeepS;
    }
    return now - sample > kMeteoKeepS;
  }

  static void push(MeteoSensor& slot, const MeteoSample& sample, uint32_t now, int snr4) {
    // Après un flash, l'horloge repart à 0 alors que l'historique SPIFFS est en 2026.
    // Un nouveau relevé serait classé comme le plus ancien et l'écran garderait l'ancien.
    if (now < kMinValidUnix) {
      slot.latest = sample;
      slot.last_unix = sample.unix_s;
      if (snr4 > -127 && snr4 < 127) {
        slot.snr4 = static_cast<int8_t>(snr4);
      }
      return;
    }
    MeteoSample kept[kMeteoHistory];
    int n = 0;
    for (int i = 0; i < slot.hist_count; ++i) {
      uint32_t stamp = slot.hist[i].unix_s;
      if (stamp == 0 || inFuture(stamp, now) || tooOld(stamp, now)) {
        continue;
      }
      kept[n++] = slot.hist[i];
    }
    int place = n;
    for (int i = 0; i < n; ++i) {
      if (sample.unix_s < kept[i].unix_s) {
        place = i;
        break;
      }
    }
    int merge = -1;
    if (place > 0 && sample.unix_s - kept[place - 1].unix_s < 30) {
      merge = place - 1;
    } else if (place < n && kept[place].unix_s - sample.unix_s < 30) {
      merge = place;
    }
    if (merge >= 0) {
      for (int m = 0; m < kMeteoMetrics; ++m) {
        if (sample.mask & (1u << m)) {
          kept[merge].value[m] = sample.value[m];
          kept[merge].mask |= static_cast<uint16_t>(1u << m);
        }
      }
      if (sample.unix_s > kept[merge].unix_s) {
        kept[merge].unix_s = sample.unix_s;
      }
    } else {
      if (n == kMeteoHistory) {
        if (place == 0) {
          return;
        }
        memmove(&kept[0], &kept[1], sizeof(MeteoSample) * static_cast<size_t>(n - 1));
        --n;
        --place;
      }
      memmove(&kept[place + 1], &kept[place], sizeof(MeteoSample) * static_cast<size_t>(n - place));
      kept[place] = sample;
      ++n;
    }
    memset(slot.hist, 0, sizeof(slot.hist));
    memcpy(slot.hist, kept, sizeof(MeteoSample) * static_cast<size_t>(n));
    slot.hist_count = static_cast<uint8_t>(n);
    slot.latest = kept[n - 1];
    slot.last_unix = kept[n - 1].unix_s;
    if (snr4 > -127 && snr4 < 127) {
      slot.snr4 = static_cast<int8_t>(snr4);
    }
  }
};
