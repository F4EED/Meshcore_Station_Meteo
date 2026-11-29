#include "MeteoUi.h"

#include "MyMesh.h"
#include "UITask.h"
#include "target.h"

#include <helpers/AdvertDataHelpers.h>
#include <helpers/TransportKeyStore.h>
#include <helpers/ui/MomentaryButton.h>

#include <Arduino.h>
#include <SPIFFS.h>
#include <stdio.h>
#include <string.h>

extern MyMesh the_mesh;

static MeteoBook book;
static bool refresh_pending = false;
static const char kBookPath[] = "/meteo.book";
static const uint8_t kChannelSecret[16] = {0x81, 0xf9, 0x37, 0xfd, 0xec, 0x56, 0xc4, 0x00,
                                            0x5a, 0x9f, 0x78, 0xc0, 0x5f, 0x72, 0x3d, 0x05};

static void requestRefresh() { refresh_pending = true; }

bool meteoConsumeRefresh() {
  bool pending = refresh_pending;
  refresh_pending = false;
  return pending;
}

static int packetOrigin(const mesh::Packet* pkt, uint8_t* dest, int cap) {
  if (pkt == nullptr || dest == nullptr || cap <= 0 || !pkt->isRouteFlood()) {
    return 0;
  }
  int count = pkt->getPathHashCount();
  int size = pkt->getPathHashSize();
  if (count <= 0 || size <= 0 || size > cap) {
    return 0;
  }
  memcpy(dest, pkt->path, static_cast<size_t>(size));
  return size;
}

static void persistBook() {
  if (!book.dirty()) {
    return;
  }
  static uint8_t blob[20 * 1024];
  int n = book.exportState(blob, static_cast<int>(sizeof(blob)));
  if (n <= 0) {
    return;
  }
  File file = SPIFFS.open(kBookPath, "w");
  if (!file) {
    return;
  }
  file.write(blob, static_cast<size_t>(n));
  file.close();
  book.clearDirty();
}

static void loadBook() {
  File file = SPIFFS.open(kBookPath, "r");
  if (!file) {
    return;
  }
  static uint8_t blob[20 * 1024];
  int n = file.read(blob, sizeof(blob));
  file.close();
  if (n > 0) {
    book.importState(blob, n);
  }
}

void meteoPreparePower() {
  // WiFi.mode(WIFI_OFF) initialise le PHY puis le coupe. Sur cet ESP32-S3,
  // BLEDevice::init attend ensuite ce PHY et ne revient pas : l'e-ink reste
  // sur « Loading... ». Le Wi-Fi n'est pas dans ce firmware, il reste éteint.
  // setCpuFrequencyMhz avant l'USB, le SPI et le BLE décale les horloges du S3R8.
}

bool meteoHandleCli(const char* text, char* reply) {
  if (text == nullptr || reply == nullptr) {
    return false;
  }
  // L'appli de la station lit ces commandes dès la connexion. Sans réponse
  // exploitable, elle affiche « Unknown command » et rompt le lien.
  const NodePrefs* prefs = the_mesh.getNodePrefs();
  if (strcmp(text, "get lat") == 0) {
    snprintf(reply, 48, "> %.6f", prefs->node_lat);
    return true;
  }
  if (strcmp(text, "get lon") == 0) {
    snprintf(reply, 48, "> %.6f", prefs->node_lon);
    return true;
  }
  if (strcmp(text, "get advert.interval") == 0 || strcmp(text, "get flood.advert.interval") == 0) {
    // Le compagnon n'émet pas : ces intervalles n'existent pas ici.
    strcpy(reply, "> 0");
    return true;
  }
  if (strcmp(text, "gps") == 0) {
    strcpy(reply, prefs->gps_enabled ? "on" : "off");
    return true;
  }
  if (strncmp(text, "bands ", 6) == 0) {
    char name[16];
    name[0] = 0;
    sscanf(text + 6, "%15s", name);
    if (name[0] == 0) {
      strcpy(reply, "> 0 0 0 0 0 0 0");
    } else {
      snprintf(reply, 64, "> %s 0 0 0 0 0 0 0", name);
    }
    return true;
  }
  int layout = -1;
  if (strcmp(text, "affiche") == 0) {
    layout = book.layout();
  } else if (strcmp(text, "affiche large") == 0 || strcmp(text, "set affiche large") == 0) {
    book.setLayout(kLayoutLarge);
    layout = kLayoutLarge;
  } else if (strcmp(text, "affiche complet") == 0 || strcmp(text, "set affiche complet") == 0) {
    book.setLayout(kLayoutFull);
    layout = kLayoutFull;
  } else {
    return false;
  }
  strcpy(reply, layout == kLayoutLarge ? "large" : "complet");
  if (book.dirty()) {
    persistBook();
    requestRefresh();
  }
  return true;
}

void meteoBootNote(const char* stage) {
  Serial.println(stage);
  Serial.flush();
#ifdef DISPLAY_CLASS
  if (display.begin()) {
    display.startFrame();
    display.setTextSize(2);
    display.drawTextCentered(display.width() / 2, 48, stage);
    display.endFrame();
  }
#endif
}

static bool nearFloat(float got, float want, float tol) {
  float d = got - want;
  if (d < 0) {
    d = -d;
  }
  return d <= tol;
}

void meteoApplyStationRadio(MyMesh& mesh) {
  NodePrefs* prefs = mesh.getNodePrefs();
  bool changed = false;
  if (!nearFloat(prefs->freq, 869.618f, 0.001f)) {
    prefs->freq = 869.618f;
    changed = true;
  }
  if (!nearFloat(prefs->bw, 62.5f, 0.05f)) {
    prefs->bw = 62.5f;
    changed = true;
  }
  if (prefs->sf != 8) {
    prefs->sf = 8;
    changed = true;
  }
  if (prefs->cr != 8) {
    prefs->cr = 8;
    changed = true;
  }
  if (prefs->tx_power_dbm != 22) {
    prefs->tx_power_dbm = 22;
    changed = true;
  }
  if (!nearFloat(prefs->airtime_factor, 9.0f, 0.01f)) {
    prefs->airtime_factor = 9.0f;
    changed = true;
  }
  if (prefs->path_hash_mode != 1) {
    prefs->path_hash_mode = 1;
    changed = true;
  }
  if (prefs->cad_enabled != 0) {
    prefs->cad_enabled = 0;
    changed = true;
  }
  if (prefs->interference_threshold != 0) {
    prefs->interference_threshold = 0;
    changed = true;
  }
  if (prefs->rx_boosted_gain != 1) {
    prefs->rx_boosted_gain = 1;
    changed = true;
  }
  if (prefs->isRepeatEn()) {
    prefs->setRepeatEn(false);
    changed = true;
  }
  if (strcmp(prefs->default_scope_name, "fr-42") != 0) {
    strncpy(prefs->default_scope_name, "fr-42", sizeof(prefs->default_scope_name) - 1);
    prefs->default_scope_name[sizeof(prefs->default_scope_name) - 1] = 0;
    changed = true;
  }
  TransportKeyStore keys;
  TransportKey key;
  keys.getAutoKeyFor(0, "#fr-42", key);
  if (memcmp(prefs->default_scope_key, key.key, sizeof(key.key)) != 0) {
    memcpy(prefs->default_scope_key, key.key, sizeof(key.key));
    changed = true;
  }

  radio_driver.setParams(prefs->freq, prefs->bw, prefs->sf, prefs->cr);
  radio_driver.setTxPower(prefs->tx_power_dbm);
  radio_driver.setRxBoostedGainMode(true);
  radio_driver.setCADEnabled(false);

  int empty = -1;
  int slot = -1;
  bool channel_changed = false;
  for (int i = 0; i < MAX_GROUP_CHANNELS; ++i) {
    ChannelDetails existing;
    if (!mesh.getChannel(i, existing)) {
      break;
    }
    bool same_secret = memcmp(existing.channel.secret, kChannelSecret, 16) == 0;
    bool same_name = strcmp(existing.name, kChannelName) == 0;
    if (same_secret || same_name) {
      slot = i;
      channel_changed = !same_secret || !same_name;
      break;
    }
    if (empty < 0 && existing.name[0] == 0) {
      empty = i;
    }
  }
  if (slot < 0) {
    slot = empty >= 0 ? empty : 1;
    channel_changed = true;
  }
  if (channel_changed) {
    ChannelDetails ch;
    memset(&ch, 0, sizeof(ch));
    strncpy(ch.name, kChannelName, sizeof(ch.name) - 1);
    memcpy(ch.channel.secret, kChannelSecret, 16);
    mesh.setChannel(slot, ch);
    mesh.persistChannels();
  }
  if (changed) {
    mesh.savePrefs();
  }

  loadBook();
  Serial.print("radio ");
  Serial.print(prefs->freq, 3);
  Serial.print(" bw ");
  Serial.print(prefs->bw, 1);
  Serial.print(" sf ");
  Serial.print(prefs->sf);
  Serial.print(" cr ");
  Serial.print(prefs->cr);
  Serial.println(" fr-42 #germacrisepublic");
}

void meteoNoteText(const char* text, const mesh::Packet* pkt) {
  uint8_t origin[4];
  int n = packetOrigin(pkt, origin, static_cast<int>(sizeof(origin)));
  book.noteText(text, n > 0 ? origin : nullptr, n, rtc_clock.getCurrentTime());
  if (book.dirty()) {
    persistBook();
    requestRefresh();
  }
}

void meteoNoteData(const mesh::GroupChannel& channel, const mesh::Packet* pkt, uint16_t data_type,
                   const uint8_t* data, size_t len) {
  if (data_type != kStmetDataType || channel.hash[0] != kChannelAirHash || data == nullptr || len == 0) {
    return;
  }
  uint8_t origin[4];
  int n = packetOrigin(pkt, origin, static_cast<int>(sizeof(origin)));
  int snr4 = 0;
  if (pkt != nullptr) {
    snr4 = static_cast<int>(pkt->getSNR() * 4.0f);
  }
  int idx = book.noteLpp(n > 0 ? origin : nullptr, n, data, static_cast<int>(len), rtc_clock.getCurrentTime(), snr4);
  if (idx < 0) {
    Serial.println("meteo data ignore");
    return;
  }
  Serial.println("meteo data maj");
  persistBook();
  requestRefresh();
}

void meteoNoteContact(const char* name, const uint8_t* pub, int pub_len, uint8_t type) {
  if (type != ADV_TYPE_SENSOR || name == nullptr || name[0] == 0) {
    return;
  }
  int keep = pub_len > 2 ? 2 : pub_len;
  if (book.noteAdvert(name, pub, keep, rtc_clock.getCurrentTime()) >= 0) {
    persistBook();
    requestRefresh();
  }
}

MeteoScreen::MeteoScreen(UITask* task) : task_(task), page_(0), cursor_(0), bt_known_(false), bt_on_(false) {}

uint32_t MeteoScreen::nowUnix() const { return rtc_clock.getCurrentTime(); }

static void paintChips(DisplayDriver& display, int metric) {
  int y = display.height() - 13;
  int cw = display.width() / kMeteoMetrics;
  for (int i = 0; i < kMeteoMetrics; ++i) {
    int x = i * cw;
    if (i == metric) {
      display.setColor(BLACK);
      display.fillRect(x, y, cw, 13);
      display.setColor(WHITE);
    } else {
      display.setColor(BLACK);
    }
    display.setTextSize(1);
    display.drawTextCentered(x + cw / 2, y + 3, meteoChip(i));
  }
  display.setColor(BLACK);
}

static void paintSpark(DisplayDriver& display, const MeteoBook& src, int index, int metric, uint32_t now, int x,
                        int y, int w, int h) {
  int32_t values[kMeteoHistory];
  int n = src.series(index, metric, now, values, nullptr, kMeteoHistory);
  display.setTextSize(1);
  display.setColor(BLACK);
  char caption[24];
  char delta[16];
  delta[0] = 0;
  int32_t diff = 0;
  uint32_t span = 0;
  if (src.trend(index, metric, &diff, &span)) {
    const MeteoSensor* slot = src.sensor(index);
    int32_t older = slot->latest.value[metric] - diff;
    bool flat = meteoDeltaFlat(metric, older, slot->latest.value[metric]);
    meteoFormatDelta(delta, static_cast<int>(sizeof(delta)), metric, diff, flat);
  }
  if (delta[0] != 0) {
    snprintf(caption, sizeof(caption), "12h %s", delta);
  } else {
    snprintf(caption, sizeof(caption), "12h");
  }
  display.drawTextLeftAlign(x, y, caption);
  if (n <= 0) {
    display.drawTextRightAlign(x + w, y, "attente");
    display.drawRect(x, y + 12, w, h - 12);
    return;
  }
  int32_t lo = values[0];
  int32_t hi = values[0];
  for (int i = 1; i < n; ++i) {
    if (values[i] < lo) {
      lo = values[i];
    }
    if (values[i] > hi) {
      hi = values[i];
    }
  }
  char bound[16];
  if (meteoFormatValue(bound, static_cast<int>(sizeof(bound)), metric, hi) > 0) {
    display.drawTextRightAlign(x + w, y, bound);
  }
  int plot_y = y + 11;
  int plot_h = h - 11;
  if (plot_h < 8) {
    plot_h = 8;
  }
  MeteoPlot pts[kMeteoHistory];
  meteoLayoutSeries(values, n, x, plot_y, w, plot_h, pts);
  int slot_w = w / n;
  if (slot_w < 1) {
    slot_w = 1;
  }
  int base = plot_y + plot_h - 1;
  for (int i = 0; i < n; ++i) {
    int left = x + i * slot_w;
    int bw = slot_w > 1 ? slot_w - 1 : 1;
    int top = pts[i].y;
    int bh = base - top;
    if (bh < 1) {
      bh = 1;
    }
    display.fillRect(left, top, bw, bh);
  }
  if (meteoFormatValue(bound, static_cast<int>(sizeof(bound)), metric, lo) > 0) {
    display.drawTextLeftAlign(x, base - 8, bound);
  }
}

static void paintArrow(DisplayDriver& display, int x, int y, int h, int dir) {
  if (dir == kTrendNone || h < 8) {
    return;
  }
  int w = h;
  if (w > 16) {
    w = 16;
  }
  if (dir == kTrendFlat) {
    int bar = 2;
    int block = bar * 2 + 2;
    int yy = y + (h - block) / 2;
    display.fillRect(x, yy, w, bar);
    display.fillRect(x, yy + bar + 2, w, bar);
    return;
  }
  int head = (h * 3) / 5;
  if (head < 4) {
    head = 4;
  }
  int stem_w = w / 3;
  if (stem_w < 2) {
    stem_w = 2;
  }
  bool up = dir == kTrendUp;
  int steps = head > 1 ? head - 1 : 1;
  for (int row = 0; row < head; ++row) {
    int span = 2 + (row * (w - 2)) / steps;
    int yy = up ? y + row : y + h - 1 - row;
    display.fillRect(x + (w - span) / 2, yy, span, 1);
  }
  int stem_h = h - head;
  if (stem_h < 1) {
    stem_h = 1;
  }
  int sy = up ? y + head : y;
  display.fillRect(x + (w - stem_w) / 2, sy, stem_w, stem_h);
}

int MeteoScreen::renderLarge(DisplayDriver& display) {
  uint32_t now = nowUnix();
  const MeteoSensor* slot = book.sensor(book.followed());
  display.setColor(BLACK);

  char stamp[24];
  uint32_t stamp_unix = slot != nullptr ? slot->last_unix : 0;
  meteoFormatReception(stamp, static_cast<int>(sizeof(stamp)), stamp_unix, true);
  display.setTextSize(2);
  display.drawTextRightAlign(display.width() - 1, 0, stamp);
  display.fillRect(0, 15, display.width(), 1);

  static const int kShow[] = {kMetricTemp, kMetricHr, kMetricPressure, kMetricDew, kMetricFeels};
  static const char* kLabel[] = {"Temp.", "Humid.", "Pression", "Rosee", "Ressenti"};
  int header = 16;
  int rows = 5;
  int row_h = (display.height() - header) / rows;
  int arrow_w = row_h - 4;
  if (arrow_w > 22) {
    arrow_w = 22;
  }
  for (int i = 0; i < rows; ++i) {
    int metric = kShow[i];
    int y = header + i * row_h;
    char value[12];
    value[0] = '-';
    value[1] = '-';
    value[2] = 0;
    if (slot != nullptr && meteoHas(slot->latest, metric)) {
      meteoFormatValue(value, static_cast<int>(sizeof(value)), metric, slot->latest.value[metric]);
    }
    const char* unit = meteoUnit(metric);
    display.setTextSize(2);
    int label_w = display.getTextWidth(kLabel[i]);
    char unit_text[8];
    snprintf(unit_text, sizeof(unit_text), " %s", unit);
    int unit_w = display.getTextWidth(unit_text);
    int value_size = row_h >= 24 ? 3 : 2;
    display.setTextSize(value_size);
    int value_w = display.getTextWidth(value);
    int arrow_x = display.width() - arrow_w - 1;
    int value_x = arrow_x - 6 - unit_w - value_w;
    int min_x = label_w + 6;
    if (value_x < min_x) {
      value_x = min_x;
    }
    display.setTextSize(2);
    display.setCursor(0, y + (row_h - 16) / 2);
    display.print(kLabel[i]);
    display.setTextSize(value_size);
    display.setCursor(value_x, y + (row_h - value_size * 8) / 2);
    display.print(value);
    display.setTextSize(2);
    display.setCursor(value_x + value_w + 2, y + (row_h - 16) / 2);
    display.print(unit_text);
    int dir = slot == nullptr ? kTrendNone : book.trendDir(book.followed(), metric);
    paintArrow(display, arrow_x, y + (row_h - arrow_w) / 2, arrow_w, dir);
  }

  (void)now;
  return 120000;
}

int MeteoScreen::renderDash(DisplayDriver& display) {
  uint32_t now = nowUnix();
  const MeteoSensor* slot = book.sensor(book.followed());
  display.setTextSize(1);
  display.setColor(BLACK);
  const char* name = slot != nullptr && slot->name[0] != 0 ? slot->name : "aucun capteur";
  char age[24];
  meteoFormatReception(age, static_cast<int>(sizeof(age)), slot != nullptr ? slot->last_unix : 0, true);
  uint16_t mv = task_->getBattMilliVolts();
  int pct = 0;
  if (mv > 3000) {
    pct = (static_cast<int>(mv) - 3000) * 100 / 1200;
    if (pct > 100) {
      pct = 100;
    }
  }
  char cluster[40];
  if (slot != nullptr && slot->hist_count > 0) {
    snprintf(cluster, sizeof(cluster), "%s %d%% %d", age, pct, slot->snr4 / 4);
  } else {
    snprintf(cluster, sizeof(cluster), "%s %d%%", age, pct);
  }
  int cluster_w = display.getTextWidth(cluster);
  display.drawTextEllipsized(0, 0, display.width() - cluster_w - 6, name);
  display.drawTextRightAlign(display.width() - 1, 0, cluster);
  display.fillRect(0, 10, display.width(), 1);

  int metric = book.metric();
  char big[16];
  big[0] = '-';
  big[1] = '-';
  big[2] = 0;
  if (slot != nullptr && meteoHas(slot->latest, metric)) {
    meteoFormatValue(big, static_cast<int>(sizeof(big)), metric, slot->latest.value[metric]);
  }
  int big_size = static_cast<int>(strlen(big)) > 5 ? 2 : 3;
  display.setTextSize(big_size);
  display.setCursor(0, 16);
  display.print(big);
  int big_w = display.getTextWidth(big);
  display.setTextSize(1);
  display.setCursor(big_w + 4, 16);
  display.print(meteoMetricName(metric));

  static const int kSide[3] = {kMetricHr, kMetricPressure, kMetricIaq};
  int shown = 0;
  int side_metric[3];
  for (int i = 0; i < 3 && shown < 3; ++i) {
    if (kSide[i] != metric) {
      side_metric[shown++] = kSide[i];
    }
  }
  for (int i = 0; shown < 3 && i < kMeteoMetrics; ++i) {
    if (i == metric) {
      continue;
    }
    bool already = false;
    for (int j = 0; j < shown; ++j) {
      if (side_metric[j] == i) {
        already = true;
      }
    }
    if (!already) {
      side_metric[shown++] = i;
    }
  }
  for (int i = 0; i < shown; ++i) {
    char line[24];
    char value[12];
    value[0] = '-';
    value[1] = 0;
    if (slot != nullptr && meteoHas(slot->latest, side_metric[i])) {
      meteoFormatValue(value, static_cast<int>(sizeof(value)), side_metric[i], slot->latest.value[side_metric[i]]);
    }
    snprintf(line, sizeof(line), "%s %s", meteoChip(side_metric[i]), value);
    display.drawTextRightAlign(display.width() - 1, 14 + i * 10, line);
  }

  char row[80];
  char a[12];
  char b[12];
  char c[12];
  char d[12];
  auto put = [&](char* dst, int which) {
    dst[0] = '-';
    dst[1] = 0;
    if (slot != nullptr && meteoHas(slot->latest, which)) {
      meteoFormatValue(dst, 12, which, slot->latest.value[which]);
    }
  };
  put(a, kMetricDew);
  put(b, kMetricFeels);
  put(c, kMetricFrost);
  put(d, kMetricFire);
  snprintf(row, sizeof(row), "rosee %s  res %s  gel %s  feu %s", a, b, c, d);
  display.drawTextEllipsized(0, 42, display.width(), row);
  put(a, kMetricSmoke);
  put(b, kMetricGas);
  put(c, kMetricEco2);
  put(d, kMetricBatt);
  snprintf(row, sizeof(row), "fum %s  gaz %s  co2 %s  bat %s", a, b, c, d);
  display.drawTextEllipsized(0, 52, display.width(), row);

  paintSpark(display, book, book.followed(), metric, now, 0, 64, display.width(), 50);
  paintChips(display, metric);

  if (slot == nullptr || slot->last_unix == 0 || now < slot->last_unix) {
    return 120000;
  }
  uint32_t step = meteoAgeStepS(now - slot->last_unix);
  return static_cast<int>(step * 1000u);
}

int MeteoScreen::renderList(DisplayDriver& display) {
  display.setTextSize(1);
  display.setColor(BLACK);
  display.drawTextLeftAlign(0, 0, "Capteurs");
  char pin[16];
  snprintf(pin, sizeof(pin), "PIN %06lu", static_cast<unsigned long>(the_mesh.getBLEPin()));
  display.drawTextRightAlign(display.width() - 1, 0, pin);
  display.fillRect(0, 10, display.width(), 1);

  int rows = (display.height() - 24) / 14;
  if (rows < 1) {
    rows = 1;
  }
  if (book.count() == 0) {
    display.drawTextLeftAlign(0, 20, "Aucun capteur sur #germacrisepublic");
  } else {
    if (cursor_ < 0) {
      cursor_ = 0;
    }
    if (cursor_ >= book.count()) {
      cursor_ = book.count() - 1;
    }
    int first = 0;
    if (cursor_ >= rows) {
      first = cursor_ - rows + 1;
    }
    for (int row_i = 0; row_i < rows && first + row_i < book.count(); ++row_i) {
      int index = first + row_i;
      const MeteoSensor* slot = book.sensor(index);
      int y = 14 + row_i * 14;
      bool selected = index == cursor_;
      if (selected) {
        display.setColor(BLACK);
        display.fillRect(0, y - 1, display.width(), 13);
        display.setColor(WHITE);
      } else {
        display.setColor(BLACK);
      }
      char line[40];
      char value[12];
      value[0] = '-';
      value[1] = 0;
      if (meteoHas(slot->latest, kMetricTemp)) {
        meteoFormatValue(value, static_cast<int>(sizeof(value)), kMetricTemp, slot->latest.value[kMetricTemp]);
      }
      char age[20];
      meteoFormatReception(age, static_cast<int>(sizeof(age)), slot->last_unix, false);
      const char* mark = index == book.followed() ? "*" : " ";
      snprintf(line, sizeof(line), "%s%s", mark, slot->name);
      display.drawTextEllipsized(2, y, display.width() - 108, line);
      char tail[24];
      snprintf(tail, sizeof(tail), "%s %s", value, age);
      display.drawTextRightAlign(display.width() - 2, y, tail);
    }
  }
  display.setColor(BLACK);
  display.drawTextLeftAlign(0, display.height() - 10, task_->hasConnection() ? "BT lie   long: choisir" : "long: choisir   21: ok");
  return 120000;
}

int MeteoScreen::render(DisplayDriver& display) {
  if (page_ == 1) {
    return renderList(display);
  }
  if (book.layout() == kLayoutLarge) {
    return renderLarge(display);
  }
  return renderDash(display);
}

bool MeteoScreen::handleInput(char key) {
  if (page_ == 1) {
    if (key == KEY_NEXT) {
      if (book.count() > 0) {
        cursor_ = (cursor_ + 1) % book.count();
      }
      return true;
    }
    if (key == KEY_PREV) {
      if (book.count() > 0) {
        cursor_ = (cursor_ + book.count() - 1) % book.count();
      }
      return true;
    }
    if (key == KEY_ENTER) {
      book.selectFollowed(cursor_);
      persistBook();
      page_ = 0;
      return true;
    }
    return false;
  }
  if (key == KEY_NEXT) {
    book.cycleMetric(1);
    persistBook();
    return true;
  }
  if (key == KEY_PREV) {
    book.cycleMetric(-1);
    persistBook();
    return true;
  }
  if (key == KEY_ENTER) {
    cursor_ = book.followed() < 0 ? 0 : book.followed();
    page_ = 1;
    return true;
  }
  return false;
}

void MeteoScreen::poll() {
#ifndef PIN_USER_BTN2
#define PIN_USER_BTN2 21
#endif
  static MomentaryButton next_sensor(PIN_USER_BTN2, 1000, true, true);
  static bool ready = false;
  if (!ready) {
    next_sensor.begin();
    ready = true;
  }
  int ev = next_sensor.check();
  if (ev == BUTTON_EVENT_CLICK) {
    if (page_ == 1) {
      book.selectFollowed(cursor_);
      persistBook();
      page_ = 0;
    } else {
      book.cycleFollowed(1);
      persistBook();
    }
    requestRefresh();
  } else if (ev == BUTTON_EVENT_LONG_PRESS) {
    if (page_ == 1) {
      page_ = 0;
    } else {
      book.cycleFollowed(-1);
      persistBook();
    }
    requestRefresh();
  }

  bool linked = task_->hasConnection();
  if (!bt_known_ || linked != bt_on_) {
    bt_known_ = true;
    bt_on_ = linked;
    requestRefresh();
  }
}
