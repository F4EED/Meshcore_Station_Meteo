#include "MeteoBook.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(bool ok, const char* what) {
  if (!ok) {
    fprintf(stderr, "échec: %s\n", what);
    ++failures;
  }
}

static void expectEq(int got, int want, const char* what) {
  if (got != want) {
    fprintf(stderr, "échec: %s (got %d want %d)\n", what, got, want);
    ++failures;
  }
}

static uint8_t sampleLpp(uint8_t* dest, int cap) {
  LppWriter writer(dest, cap);
  expect(writer.add(kLppChNode, kLppVoltage, 3.72f), "lpp bat");
  expect(writer.add(kLppChBme, kLppTemperature, 18.4f), "lpp t");
  expect(writer.add(kLppChBme, kLppHumidity, 55.0f), "lpp hr");
  expect(writer.add(kLppChBme, kLppPressure, 1013.2f), "lpp p");
  expect(writer.add(kLppChBme, kLppGeneric, 120000.0f), "lpp gaz");
  expect(writer.add(kLppChBme, kLppConcentration, 480.0f), "lpp co2");
  expect(writer.add(kLppChIaq, kLppGeneric, 42.0f), "lpp iaq");
  expect(writer.add(kLppChFrost, kLppPercentage, 0.0f), "lpp gel");
  expect(writer.add(kLppChFire, kLppPercentage, 2.0f), "lpp feu");
  expect(writer.add(kLppChSmoke, kLppPercentage, 4.0f), "lpp fumee");
  expect(writer.add(kLppChDew, kLppTemperature, 9.2f), "lpp rosee");
  expect(writer.add(kLppChFeels, kLppTemperature, 17.1f), "lpp ressenti");
  return static_cast<uint8_t>(writer.size());
}

static void testDecodeAndTrend() {
  uint8_t lpp[128];
  int len = sampleLpp(lpp, sizeof(lpp));
  MeteoBook book;
  uint32_t t0 = kMinValidUnix + 1000;
  expectEq(book.count(), 1, "la station est déjà inscrite");
  expect(strcmp(book.sensor(0)->name, kNodeName) == 0, "nom de la station");
  expectEq(book.followed(), 0, "affichée par défaut");
  int idx = book.noteLpp(nullptr, 0, lpp, len, t0, 16);
  expectEq(idx, 0, "la trame directe remplit la station");
  const MeteoSensor* slot = book.sensor(0);
  expect(slot != nullptr && strcmp(slot->name, kNodeName) == 0, "nom conservé");
  expect(book.followed() == 0, "la station reste suivie");
  expect(meteoHas(slot->latest, kMetricTemp) && slot->latest.value[kMetricTemp] == 184, "18.4 C");
  expect(slot->latest.value[kMetricHr] == 550, "55 %");
  expect(slot->latest.value[kMetricPressure] == 10132, "1013.2 hPa");
  expect(slot->latest.value[kMetricGas] == 120000, "gaz");
  expect(slot->latest.value[kMetricBatt] == 3720, "3.72 V");

  uint8_t later[128];
  LppWriter writer(later, sizeof(later));
  writer.add(kLppChBme, kLppTemperature, 19.0f);
  writer.add(kLppChBme, kLppHumidity, 50.0f);
  uint32_t t1 = t0 + 6 * 3600;
  expectEq(book.noteLpp(nullptr, 0, later, writer.size(), t1, 8), 0, "même direct");
  int32_t delta = 0;
  uint32_t span = 0;
  expect(book.trend(0, kMetricTemp, &delta, &span), "tendance");
  expectEq(delta, 6, "delta +0.6");
  expectEq(book.layout(), kLayoutLarge, "grand écran par défaut");
  expectEq(book.trendDir(0, kMetricTemp), kTrendUp, "flèche montante");
  expectEq(static_cast<int>(span), 6 * 3600, "fenêtre 6 h");

  int32_t series[8];
  int n = book.series(0, kMetricTemp, t1, series, nullptr, 8);
  expectEq(n, 2, "deux points sur 12 h");
  expectEq(series[0], 184, "série départ");
  expectEq(series[1], 190, "série fin");

  uint8_t old[32];
  LppWriter oldw(old, sizeof(old));
  oldw.add(kLppChBme, kLppTemperature, 10.0f);
  book.noteLpp(nullptr, 0, old, oldw.size(), t1 - 13 * 3600, 4);
  n = book.series(0, kMetricTemp, t1, series, nullptr, 8);
  expectEq(n, 2, "le point de 13 h sort de la courbe");
  expect(book.sensor(0)->hist_count == 3, "il reste dans les 24 h");
}

static void testNameAndPrefix() {
  MeteoBook book;
  uint32_t now = kMinValidUnix + 50;
  const char* text = "St Met GMC1 gest. crise: T 18.4 HR 55.0";
  expectEq(book.noteText(text, nullptr, 0, now), -1, "texte direct en attente");
  uint8_t lpp[32];
  LppWriter writer(lpp, sizeof(lpp));
  writer.add(kLppChBme, kLppTemperature, 18.4f);
  int idx = book.noteLpp(nullptr, 0, lpp, writer.size(), now + 2, 12);
  expect(idx == 0 && strcmp(book.sensor(0)->name, "St Met GMC1 gest. crise") == 0, "nom collé à la trame");

  uint8_t prefix[2] = {0xab, 0xcd};
  expectEq(book.noteAdvert("St Met GMC1 gest. crise", prefix, 2, now + 3), 0, "advert fusionne le nom");
  expect(book.sensor(0)->prefix_len == 2 && book.sensor(0)->prefix[0] == 0xab, "préfixe");

  uint8_t relay[32];
  LppWriter relayw(relay, sizeof(relay));
  relayw.add(kLppChBme, kLppTemperature, 18.6f);
  expectEq(book.noteLpp(prefix, 2, relay, relayw.size(), now + 3600, 4), 0, "flood rattaché au préfixe");
  expectEq(book.count(), 1, "un seul capteur");

  uint8_t other[2] = {0x11, 0x22};
  uint8_t raw[32];
  LppWriter otherw(raw, sizeof(raw));
  otherw.add(kLppChBme, kLppHumidity, 40.0f);
  int second = book.noteLpp(other, 2, raw, otherw.size(), now + 3600, -8);
  expectEq(second, 1, "second capteur");
  expect(strcmp(book.sensor(1)->name, "h1122") == 0, "nom synthétique");
  book.noteText("Autre station: Station allumee", other, 2, now + 3601);
  expect(strcmp(book.sensor(1)->name, "Autre station") == 0, "le texte nomme le hash");
  MeteoBook restarted;
  uint8_t first[32];
  LppWriter firstw(first, sizeof(first));
  firstw.add(kLppChBme, kLppTemperature, 18.4f);
  expectEq(restarted.noteLpp(nullptr, 0, first, firstw.size(), kMinValidUnix + 5000, 4), 0, "relevé avant reboot");
  uint8_t fresh[32];
  LppWriter freshw(fresh, sizeof(fresh));
  freshw.add(kLppChBme, kLppTemperature, 21.5f);
  expectEq(restarted.noteLpp(nullptr, 0, fresh, freshw.size(), 1000, 4), 0, "relevé horloge à zéro");
  expect(restarted.sensor(0)->latest.value[kMetricTemp] == 215, "l'écran prend le relevé reçu");

  MeteoBook flooded;
  uint8_t relayed[32];
  LppWriter relayedw(relayed, sizeof(relayed));
  relayedw.add(kLppChBme, kLppTemperature, 12.0f);
  uint8_t origin[2] = {0x44, 0x55};
  expectEq(flooded.noteLpp(origin, 2, relayed, relayedw.size(), kMinValidUnix + 800, 4), 0, "flood sur la station");
  expect(flooded.sensor(0)->prefix_len == 2 && flooded.sensor(0)->latest.value[kMetricTemp] == 120, "préfixe et valeur");
  expectEq(flooded.count(), 1, "pas de second capteur");

  expectEq(book.followed(), 0, "le choix auto ne saute pas");
  book.cycleFollowed(1);
  expectEq(book.followed(), 1, "capteur suivant");
}

static void testCurveAndPersist() {
  int32_t values[3] = {10, 20, 15};
  MeteoPlot plot[3];
  expectEq(meteoLayoutSeries(values, 3, 0, 0, 101, 11, plot), 3, "trois points");
  expect(plot[0].y > plot[1].y, "la valeur haute est en haut");
  expect(plot[2].y > plot[1].y && plot[2].y < plot[0].y, "15 entre 10 et 20");
  expectEq(plot[0].x, 0, "premier x");
  expectEq(plot[2].x, 100, "dernier x");

  char age[8];
  char stamp[24];
  expect(meteoFormatReception(stamp, sizeof(stamp), 0, true) > 0 && strcmp(stamp, "attente") == 0, "sans relevé");
  expect(meteoFormatReception(stamp, sizeof(stamp), 1767225600u, true) > 0 && strcmp(stamp, "01/01/2026 01:00") == 0,
         "1 jan 2026 UTC est 01:00 à Paris");
  expect(meteoFormatReception(stamp, sizeof(stamp), 1795953600u, true) > 0 && strcmp(stamp, "29/11/2026 13:00") == 0,
         "29 nov 2026 12:00 UTC est 13:00");
  expect(meteoFormatAge(age, sizeof(age), 30) > 0 && strcmp(age, "<1m") == 0, "âge court");
  expect(meteoFormatAge(age, sizeof(age), 125) > 0 && strcmp(age, "2m") == 0, "âge minutes");
  expectEq(static_cast<int>(meteoAgeStepS(125)), 55, "prochain changement");
  expect(meteoDeltaFlat(kMetricTemp, 180, 182), "0.2 C plat");
  expect(!meteoDeltaFlat(kMetricTemp, 180, 186), "0.6 C visible");

  MeteoBook book;
  uint8_t prefix[2] = {0x81, 0x00};
  uint32_t now = kMinValidUnix + 10;
  book.noteAdvert("Capteur A", prefix, 2, now);
  uint8_t lpp[16];
  LppWriter writer(lpp, sizeof(lpp));
  writer.add(kLppChBme, kLppTemperature, 5.5f);
  book.noteLpp(prefix, 2, lpp, writer.size(), now, 0);
  expectEq(book.followed(), 0, "un autre capteur ne prend pas l'écran");
  expectEq(book.count(), 2, "station plus capteur");
  book.setMetric(kMetricHr);
  book.setLayout(kLayoutFull);
  uint8_t blob[20 * 1024];
  int n = book.exportState(blob, sizeof(blob));
  expect(n > 4, "export");
  MeteoBook copy;
  expect(copy.importState(blob, n), "import");
  expectEq(copy.count(), 2, "import compte");
  expectEq(copy.followed(), 0, "import suit la station");
  expectEq(copy.metric(), kMetricHr, "import grandeur");
  expectEq(copy.layout(), kLayoutFull, "import écran");
  expect(strcmp(copy.sensor(0)->name, kNodeName) == 0, "import station");
  expect(strcmp(copy.sensor(1)->name, "Capteur A") == 0, "import nom");
  expect(copy.sensor(1)->latest.value[kMetricTemp] == 55, "import mesure");
}

int main() {
  testDecodeAndTrend();
  testNameAndPrefix();
  testCurveAndPersist();
  if (failures != 0) {
    fprintf(stderr, "%d échec(s)\n", failures);
    return 1;
  }
  printf("compagnon: ok\n");
  return 0;
}
