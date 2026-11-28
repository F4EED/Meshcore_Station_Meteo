#include "SensorMesh.h"

#include "CivilTime.h"
#include "DerivedIndices.h"
#include "GpsFix.h"
#include "IaqScore.h"
#include "LppEncoder.h"
#include "MeteoText.h"
#include "StationBands.h"
#include "StationConfig.h"
#include "WeatherCadence.h"

#include <helpers/nrf52/SerialBLEInterface.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Capteur MeshCore (type 4). Les extras LPP (rosée, ressenti, indices) sont
// ajoutés à la télémétrie (requête, push et GRP_DATA). Chaque mesure part
// une fois, en flood fr-42. Pas d'envoi direct. Cadence : choc, hors plage,
// créneaux 06:00, 12:00, 18:00.
// Pas de réponse sur demande. Dix minutes après l'allumage, un advert
// flood fr-ara et le texte de présence partent sur #meteo.
// Canal hashtag : secret = 16 premiers
// octets de SHA-256("#germacrisepublic"), hash d'air 0x81. MAC sur 32 octets
// (les 16 de queue à zéro), AES sur les 16 de tête.
// À chaque boot, la radio est recollée sur EU868 Narrow (le fichier de
// réglages survit au UF2). CAD coupé. Pas de sommeil. L'I2C capteur ne
// s'exécute pas dans le callback radio.

static const char kBandsPath[] = "/stmet.bands";
static const char kSeedPath[] = "/stmet.seed";
static const char kGpsPath[] = "/stmet.gps";
static const char kFranceTz[] = "CET-1CEST,M3.5.0,M10.5.0/3";
static const unsigned long kIaqGapMs = (kSamplePeriodS - 5) * 1000UL;
static const unsigned long kCaptureGapMs = 2000UL;
// Message de démarrage : envoyé une fois, quelques secondes après le boot, puis réessayé
// toutes les 5 s tant que le budget d'émission ne le permet pas.
static const unsigned long kBootMsgDelayMs = 5000UL;
static const unsigned long kBootMsgRetryMs = 5000UL;

static FILESYSTEM* station_fs = nullptr;

static void setFranceTz() {
  setenv("TZ", kFranceTz, 1);
  tzset();
}

static bool fileExists(const char* path) {
  return station_fs && station_fs->exists(path);
}

static int readFile(const char* path, char* dest, int cap) {
  if (!station_fs || cap < 2 || !station_fs->exists(path)) {
    return -1;
  }
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  File file = station_fs->open(path);
#else
  File file = station_fs->open(path, "r");
#endif
  if (!file) {
    return -1;
  }
  int n = file.read(reinterpret_cast<uint8_t*>(dest), cap - 1);
  file.close();
  if (n < 0) {
    return -1;
  }
  dest[n] = 0;
  return n;
}

static bool writeFile(const char* path, const char* text) {
  if (!station_fs) {
    return false;
  }
  station_fs->remove(path);
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  File file = station_fs->open(path, FILE_O_WRITE);
#else
  File file = station_fs->open(path, "w");
#endif
  if (!file) {
    return false;
  }
  size_t n = strlen(text);
  bool ok = file.write(reinterpret_cast<const uint8_t*>(text), n) == n;
  file.close();
  return ok;
}

class MyMesh : public SensorMesh {
 public:
  MyMesh(mesh::MainBoard& board, mesh::Radio& radio, mesh::MillisecondClock& ms, mesh::RNG& rng, mesh::RTCClock& rtc,
         mesh::MeshTables& tables)
      : SensorMesh(board, radio, ms, rng, rtc, tables),
        battery_data(12 * 24, 5 * 60),
        temp_data(12 * 24, 5 * 60),
        bands_(factoryBands()),
        latest_(emptySample()),
        prev_(emptySample()) {
    memset(channel_.secret, 0, sizeof(channel_.secret));
    memset(channel_.hash, 0, sizeof(channel_.hash));
    memset(meteo_channel_.secret, 0, sizeof(meteo_channel_.secret));
    memset(meteo_channel_.hash, 0, sizeof(meteo_channel_.hash));
    memset(region_key_.key, 0, sizeof(region_key_.key));
    memset(ara_key_.key, 0, sizeof(ara_key_.key));
  }

  void bringUp() {
    loadBands();
    prepareChannel();
    lockRadio();
    ensureRegions();
    if (!fileExists(kSeedPath)) {
      seedRadio();
    }
    loadGpsMarker();
    Serial.print("canal ");
    Serial.print(kMeteoChannelName);
    Serial.print(" h");
    Serial.print(meteo_channel_.hash[0], HEX);
    Serial.print(" | ");
    Serial.print(kChannelName);
    Serial.print(" h");
    Serial.print(channel_.hash[0], HEX);
    Serial.print(" cle ");
    mesh::Utils::printHex(Serial, channel_.secret, 16);
    Serial.println();
    Serial.println("RX armee");
    Serial.flush();
  }

  // Après sensors.begin(), pour que le GPS soit déjà détecté.
  void startGpsChase() { armGpsChase(); }

  // Dix minutes après l'allumage, le Bluetooth compagnon est visible sous le
  // nom MeshCore-Station (PIN 123456). L'appli Android s'y connecte et pousse
  // son heure. Ensuite le Bluetooth s'éteint.
  void startBleClock() {
    char name[] = "Station";
    ble_.begin("MeshCore-", name, kBleClockPin);
    // setPIN ne copie pas le code : le tampon de begin() est déjà détruit.
    // Sans ce tampon durable, l'appairage Android échoue.
    static const char kPin[] = "123456";
    Bluefruit.Security.setPIN(kPin);
    ble_.enable();
    ble_on_ = true;
    ble_started_ms_ = millis();
    if (Bluefruit.Advertising.isRunning()) {
      Serial.println("BT horloge 10 min, nom MeshCore-Station, PIN 123456");
    } else {
      Serial.println("BT annonce non demarree");
    }
  }

  void pollBleClock() {
    if (!ble_on_) {
      return;
    }
    // Une session en cours n'est pas coupée au bout des 10 minutes.
    if (!ble_.isConnected() && static_cast<uint32_t>(millis() - ble_started_ms_) >= kBleClockWindowMs) {
      ble_.disable();
      ble_on_ = false;
      Serial.println("BT horloge coupe");
      return;
    }
    uint8_t frame[MAX_FRAME_SIZE];
    for (int i = 0; i < 6; i++) {
      size_t n = ble_.checkRecvFrame(frame);
      if (n == 0) {
        return;
      }
      onBleFrame(frame, n);
    }
  }

  void loop() {
    chaseGps();
    SensorMesh::loop();
    maybePublish();
    maybeSendBootText();
    maybeSendAraAdvert();
    beat();
  }

 protected:
  void onSensorDataRead() override {}

  void onTelemetryBuilt(CayenneLPP& telemetry) override {
    const uint8_t* buf = telemetry.getBuffer();
    int len = telemetry.getSize();
    WeatherSample sample = emptySample();
    take(buf, len, kLppChBme, kLppTemperature, &sample.temp_c);
    take(buf, len, kLppChBme, kLppHumidity, &sample.rh);
    take(buf, len, kLppChBme, kLppPressure, &sample.pressure_hpa);
    take(buf, len, kLppChBme, kLppGeneric, &sample.gas_ohm);
    take(buf, len, kLppChNode, kLppVoltage, &sample.battery_v);
    if (sample.gas_ohm.present && !(sample.gas_ohm.value > 0.0f)) {
      sample.gas_ohm = absentReading();
    }

    unsigned long now_ms = millis();
    bool fresh = last_iaq_ms_ == 0 || (now_ms - last_iaq_ms_) >= kIaqGapMs;
    if (fresh) {
      last_iaq_ms_ = now_ms;
      if (sample.gas_ohm.present) {
        uint16_t iaq = 0;
        float rh = sample.rh.present ? sample.rh.value : GasIaqScore::kRhRef;
        if (iaq_.update(sample.gas_ohm.value, rh, &iaq)) {
          have_iaq_ = true;
          last_iaq_ = iaq;
        }
      }
    }
    if (have_iaq_) {
      sample.iaq = presentReading(static_cast<float>(last_iaq_));
    }
    fillDerived(&sample);

    float lat = 0.0f;
    float lon = 0.0f;
    float alt = 0.0f;
    sample.has_position = currentPosition(&lat, &lon, &alt);
    if (sample.has_position) {
      sample.lat = lat;
      sample.lon = lon;
      sample.alt_m = alt;
    }

    appendExtras(telemetry, sample);

    bool usable = sample.temp_c.present || sample.rh.present || sample.pressure_hpa.present || sample.gas_ohm.present;
    if (!usable) {
      return;
    }
    latest_ = sample;
    have_latest_ = true;
    if (fresh) {
      sample_pending_ = true;
      if (sample.battery_v.present) {
        battery_data.recordData(getRTCClock(), sample.battery_v.value);
      }
      if (sample.temp_c.present) {
        temp_data.recordData(getRTCClock(), sample.temp_c.value);
      }
    }
  }

  int querySeriesData(uint32_t start_secs_ago, uint32_t end_secs_ago, MinMaxAvg dest[], int max_num) override {
    int n = 0;
    if (n < max_num) {
      battery_data.calcMinMaxAvg(getRTCClock(), start_secs_ago, end_secs_ago, &dest[n], kLppChNode, kLppVoltage);
      ++n;
    }
    if (n < max_num) {
      temp_data.calcMinMaxAvg(getRTCClock(), start_secs_ago, end_secs_ago, &dest[n], kLppChBme, kLppTemperature);
      ++n;
    }
    return n;
  }

  // fr, fr-42, ou flood sans code de transport : on ne jette rien ici.
  // Le filtre répéteur (région inconnue) n'est pas celui d'un capteur.
  bool filterRecvFloodPacket(mesh::Packet* packet) override {
    (void)packet;
    return false;
  }

  mesh::DispatcherAction onRecvPacket(mesh::Packet* pkt) override {
    if (pkt != nullptr && pkt->isRouteFlood()) {
      rx_floods_++;
      uint8_t type = pkt->getPayloadType();
      if (type == PAYLOAD_TYPE_GRP_TXT || type == PAYLOAD_TYPE_GRP_DATA) {
        Serial.print("RX ");
        Serial.print(type == PAYLOAD_TYPE_GRP_TXT ? "txt" : "data");
        if (pkt->payload_len > 0) {
          Serial.print(" h");
          Serial.print(pkt->payload[0], HEX);
        }
        if (!pkt->hasTransportCodes() || pkt->transport_codes[0] == 0) {
          Serial.print(" ouvert");
        }
        Serial.println();
      }
    }
    return SensorMesh::onRecvPacket(pkt);
  }

  int searchChannelsByHash(const uint8_t* hash, mesh::GroupChannel channels[], int max_matches) override {
    // L'appelant ne fournit qu'un octet (PATH_HASH_SIZE). On ne lit pas plus loin.
    // Indépendant de la région : un GRP_TXT du canal hashtag se déchiffre
    // même si le flood n'est pas fr-42.
    if (!hash_ready_ || hash == nullptr || max_matches < 1) {
      return 0;
    }
    if (hash[0] != channel_.hash[0]) {
      return 0;
    }
    channels[0] = channel_;
    return 1;
  }

  bool handleCustomCommand(uint32_t sender_timestamp, char* command, char* reply) override {
    (void)sender_timestamp;
    if (strcmp(command, "bands") == 0) {
      char buf[1200];
      int n = formatBands(bands_, buf, static_cast<int>(sizeof(buf)));
      if (n < 0) {
        strcpy(reply, "Err");
        return true;
      }
      Serial.print(buf);
      strncpy(reply, buf, 159);
      reply[159] = 0;
      return true;
    }
    if (memcmp(command, "bands ", 6) == 0) {
      char name[16];
      BandId id;
      if (sscanf(command + 6, "%15s", name) != 1 || !bandFromName(name, &id)) {
        strcpy(reply, "Err nom de bande");
        return true;
      }
      const char* rest = command + 6;
      while (*rest != '\0' && *rest != ' ') {
        rest++;
      }
      while (*rest == ' ') {
        rest++;
      }
      if (*rest == '\0') {
        const Band& b = bandOf(bands_, id);
        snprintf(reply, 160, "%s %.9g %.9g %.9g %.9g %.9g %.9g %.9g", bandName(id), b.mean, b.low, b.high, b.very_low,
                 b.warn_low, b.warn_high, b.very_high);
        return true;
      }
      StationBands backup = bands_;
      if (!parseBandLine(command + 6, &bands_)) {
        strcpy(reply, "Err 7 nombres: moy low high vlow wlow whigh vhigh (vlow<=low<=wlow<=whigh<=high<=vhigh)");
        return true;
      }
      if (!saveBands()) {
        bands_ = backup;
        strcpy(reply, "Err enregistrement");
        return true;
      }
      strcpy(reply, "OK");
      return true;
    }
    if (strcmp(command, "gps") == 0) {
      gpsStatus(reply, 160);
      return true;
    }
    if (strcmp(command, "meteo") == 0) {
      printMeteo();
      strcpy(reply, have_latest_ ? "OK" : "pas de mesure");
      return true;
    }
    if (strcmp(command, "tx") == 0) {
      force_tx_ = true;
      strcpy(reply, "OK");
      return true;
    }
    return false;
  }

 private:
  TimeSeriesData battery_data;
  TimeSeriesData temp_data;
  StationBands bands_;
  GasIaqScore iaq_;
  WeatherSample latest_;
  WeatherSample prev_;
  mesh::GroupChannel channel_;
  mesh::GroupChannel meteo_channel_;
  TransportKey region_key_;
  TransportKey ara_key_;
  bool meteo_ready_ = false;
  bool ara_advert_sent_ = false;
  uint32_t rx_floods_ = 0;
  unsigned long last_beat_ms_ = 0;
  bool channel_ready_ = false;
  bool have_latest_ = false;
  bool have_prev_ = false;
  bool ever_sent_ = false;
  bool sample_pending_ = false;
  bool force_tx_ = false;
  bool boot_msg_sent_ = false;
  unsigned long boot_msg_try_ms_ = 0;
  bool hash_ready_ = false;
  unsigned long last_capture_ms_ = 0;
  bool have_iaq_ = false;
  bool chase_active_ = false;
  SerialBLEInterface ble_;
  bool ble_on_ = false;
  unsigned long ble_started_ms_ = 0;
  bool chase_done_ = false;
  bool pos_from_gps_ = false;
  GpsGate gate_;
  GpsFix gps_fix_;
  uint16_t last_iaq_ = 0;
  uint32_t last_tx_unix_ = 0;
  unsigned long last_iaq_ms_ = 0;
  unsigned long chase_started_ms_ = 0;
  double pinned_alt_ = 0.0;

  static void take(const uint8_t* buf, int len, uint8_t channel, uint8_t type, Reading* out) {
    float value = 0.0f;
    if (!lppFind(buf, len, channel, type, &value) || !isfinite(value)) {
      *out = absentReading();
      return;
    }
    *out = presentReading(value);
  }

  static void appendExtras(CayenneLPP& telemetry, const WeatherSample& sample) {
    if (sample.eco2_ppm.present) {
      telemetry.addConcentration(kLppChBme, static_cast<uint32_t>(lroundf(sample.eco2_ppm.value)));
    }
    if (sample.iaq.present) {
      telemetry.addGenericSensor(kLppChIaq, sample.iaq.value);
    }
    if (sample.frost.present) {
      telemetry.addPercentage(kLppChFrost, static_cast<uint32_t>(lroundf(sample.frost.value)));
    }
    if (sample.fire.present) {
      telemetry.addPercentage(kLppChFire, static_cast<uint32_t>(lroundf(sample.fire.value)));
    }
    if (sample.smoke.present) {
      telemetry.addPercentage(kLppChSmoke, static_cast<uint32_t>(lroundf(sample.smoke.value)));
    }
    if (sample.dew_c.present) {
      telemetry.addTemperature(kLppChDew, sample.dew_c.value);
    }
    if (sample.feels_c.present) {
      telemetry.addTemperature(kLppChFeels, sample.feels_c.value);
    }
  }

  bool currentPosition(float* lat, float* lon, float* alt) const {
    LocationProvider* gps = sensors.getLocationProvider();
    if (gps && gps->isValid() && !(sensors.node_lat == 0.0 && sensors.node_lon == 0.0)) {
      *lat = static_cast<float>(sensors.node_lat);
      *lon = static_cast<float>(sensors.node_lon);
      *alt = static_cast<float>(sensors.node_altitude);
      return true;
    }
    NodePrefs* prefs = const_cast<MyMesh*>(this)->getNodePrefs();
    if (prefs->advert_loc_policy == ADVERT_LOC_PREFS && !(prefs->node_lat == 0.0 && prefs->node_lon == 0.0)) {
      *lat = static_cast<float>(prefs->node_lat);
      *lon = static_cast<float>(prefs->node_lon);
      *alt = static_cast<float>(pinned_alt_);
      return true;
    }
    return false;
  }

  void prepareChannel() {
    // Hashtag MeshCore : SHA-256(nom complet, « # » compris), 16 premiers
    // octets. hash[] n'en fait qu'un et secret[] le suit en mémoire :
    // le digest d'air est calculé dans un tampon à part.
    uint8_t name_digest[32];
    memset(channel_.secret, 0, sizeof(channel_.secret));
    mesh::Utils::sha256(name_digest, sizeof(name_digest), reinterpret_cast<const uint8_t*>(kChannelName),
                        static_cast<int>(strlen(kChannelName)));
    memcpy(channel_.secret, name_digest, 16);
    uint8_t air[32];
    mesh::Utils::sha256(air, sizeof(air), channel_.secret, 16);
    memset(channel_.hash, 0, sizeof(channel_.hash));
    channel_.hash[0] = air[0];
    hash_ready_ = true;
    if (air[0] != kChannelAirHash) {
      Serial.println("hash canal inattendu");
    }
    char tagged[24];
    snprintf(tagged, sizeof(tagged), "#%s", kRegionFlood);
    mesh::Utils::sha256(region_key_.key, sizeof(region_key_.key), reinterpret_cast<const uint8_t*>(tagged),
                        static_cast<int>(strlen(tagged)));
    channel_ready_ = hash_ready_ && !region_key_.isNull();

    memset(meteo_channel_.secret, 0, sizeof(meteo_channel_.secret));
    mesh::Utils::sha256(name_digest, sizeof(name_digest), reinterpret_cast<const uint8_t*>(kMeteoChannelName),
                        static_cast<int>(strlen(kMeteoChannelName)));
    memcpy(meteo_channel_.secret, name_digest, 16);
    mesh::Utils::sha256(air, sizeof(air), meteo_channel_.secret, 16);
    memset(meteo_channel_.hash, 0, sizeof(meteo_channel_.hash));
    meteo_channel_.hash[0] = air[0];
    if (air[0] != kMeteoChannelAirHash) {
      Serial.println("hash #meteo inattendu");
    }
    snprintf(tagged, sizeof(tagged), "#%s", kAraRegion);
    mesh::Utils::sha256(ara_key_.key, sizeof(ara_key_.key), reinterpret_cast<const uint8_t*>(tagged),
                        static_cast<int>(strlen(tagged)));
    meteo_ready_ = meteo_channel_.hash[0] == kMeteoChannelAirHash && !ara_key_.isNull();
  }

  // Le UF2 n'efface pas InternalFS. Un ancien compagnon ou une image
  // précédente peut y avoir laissé CR 5, une autre fréquence, ou le CAD.
  void lockRadio() {
    NodePrefs* prefs = getNodePrefs();
    bool changed = false;
    changed |= assignIfChanged(prefs->freq, LORA_FREQ);
    changed |= assignIfChanged(prefs->bw, LORA_BW);
    changed |= assignIfChanged(prefs->sf, LORA_SF);
    changed |= assignIfChanged(prefs->cr, LORA_CR);
    changed |= assignIfChanged(prefs->tx_power_dbm, LORA_TX_POWER);
    changed |= assignIfChanged(prefs->cad_enabled, 0);
    changed |= assignIfChanged(prefs->interference_threshold, 0);
    changed |= assignIfChanged(prefs->disable_fwd, 1);
    changed |= assignIfChanged(prefs->path_hash_mode, 1);
    changed |= assignIfChanged(prefs->rx_boosted_gain, 1);
    if (strcmp(prefs->node_name, kNodeName) != 0) {
      strncpy(prefs->node_name, kNodeName, sizeof(prefs->node_name) - 1);
      prefs->node_name[sizeof(prefs->node_name) - 1] = 0;
      changed = true;
    }
    radio_driver.setParams(prefs->freq, prefs->bw, prefs->sf, prefs->cr);
    radio_driver.setTxPower(prefs->tx_power_dbm);
    radio_driver.setRxBoostedGainMode(true);
    radio_driver.setCADEnabled(false);
    if (changed) {
      savePrefs();
    }
    Serial.print("radio ");
    Serial.print(prefs->freq, 3);
    Serial.print(" bw ");
    Serial.print(prefs->bw, 1);
    Serial.print(" sf ");
    Serial.print(prefs->sf);
    Serial.print(" cr ");
    Serial.println(prefs->cr);
  }

  void ensureRegions() {
    static const char* kCmds[] = {
        "region def eu europe fr",
        "region put fr-42 fr",
        "region put fr-ara fr",
        "region allowf fr",
        "region allowf fr-42",
        "region allowf fr-ara",
        "region allowf *",
        "region home fr-42",
        "region default fr-42",
        "region save",
    };
    for (size_t i = 0; i < sizeof(kCmds) / sizeof(kCmds[0]); ++i) {
      runCli(kCmds[i]);
    }
  }

  void captureSample() {
    unsigned long now_ms = millis();
    if (last_capture_ms_ != 0 && now_ms - last_capture_ms_ < kCaptureGapMs) {
      return;
    }
    last_capture_ms_ = now_ms;
    CayenneLPP local(MAX_PACKET_PAYLOAD - 4);
    float volts = static_cast<float>(board.getBattMilliVolts()) / 1000.0f;
    local.addVoltage(kLppChNode, volts);
    sensors.querySensors(0xFF, local);
    onTelemetryBuilt(local);
  }

  void loadBands() {
    bands_ = factoryBands();
    char buf[1200];
    int n = readFile(kBandsPath, buf, static_cast<int>(sizeof(buf)));
    if (n <= 0) {
      return;
    }
    char* line = buf;
    while (line && *line) {
      char* nl = strchr(line, '\n');
      if (nl) {
        *nl = 0;
      }
      parseBandLine(line, &bands_);
      if (!nl) {
        break;
      }
      line = nl + 1;
    }
  }

  bool saveBands() {
    char buf[1200];
    int n = formatBands(bands_, buf, static_cast<int>(sizeof(buf)));
    if (n < 0 || n >= static_cast<int>(sizeof(buf))) {
      return false;
    }
    return writeFile(kBandsPath, buf);
  }

  // Le fichier GPS mémorise que la position enregistrée vient du GPS (« P alt »),
  // par opposition à une position saisie à la main. Un ancien « N » est ignoré.
  void loadGpsMarker() {
    char buf[96];
    int n = readFile(kGpsPath, buf, static_cast<int>(sizeof(buf)));
    if (n <= 0 || buf[0] != 'P') {
      return;
    }
    long alt_dm = 0;
    if (sscanf(buf, "P %ld", &alt_dm) == 1) {
      pinned_alt_ = static_cast<double>(alt_dm) / 10.0;
    }
    pos_from_gps_ = true;
  }

  // À chaque démarrage : le GPS tourne en tâche de fond pendant kGpsChaseMs
  // au plus, sans bloquer la station. Vingt minutes laissent le temps à un
  // fix à froid près d'une fenêtre. Au premier fix stable, la position, la
  // date et l'heure sont mémorisées, l'horloge est réglée et le GPS est coupé.
  void armGpsChase() {
    if (!sensors.setSettingValue("gps", "1")) {
      Serial.println("GPS absent");
      return;
    }
    chase_active_ = true;
    chase_done_ = false;
    gate_.reset();
    chase_started_ms_ = millis();
    Serial.print("chasse GPS ");
    Serial.print(kGpsChaseMs / 60000u);
    Serial.println(" min");
  }

  void stopGps() {
    chase_active_ = false;
    chase_done_ = true;
    sensors.setSettingValue("gps", "0");
    NodePrefs* prefs = getNodePrefs();
    if (assignIfChanged(prefs->gps_enabled, 0)) {
      savePrefs();
    }
  }

  void chaseGps() {
    if (!chase_active_) {
      return;
    }
    LocationProvider* gps = sensors.getLocationProvider();
    if (gps) {
      bool good = false;
      if (gps->isValid()) {
        good = gpsSampleGood(true, gps->satellitesCount(), gps->getLatitude(), gps->getLongitude(),
                             gps->getTimestamp());
      }
      if (gate_.step(good, millis())) {
        acceptFix(gps);
        return;
      }
    }
    if ((millis() - chase_started_ms_) >= kGpsChaseMs) {
      stopGps();
      Serial.println("GPS sans fix");
    }
  }

  void acceptFix(LocationProvider* gps) {
    gps_fix_.valid = true;
    gps_fix_.lat = static_cast<double>(gps->getLatitude()) / 1000000.0;
    gps_fix_.lon = static_cast<double>(gps->getLongitude()) / 1000000.0;
    gps_fix_.alt_m = static_cast<double>(gps->getAltitude()) / 1000.0;
    gps_fix_.unix_utc = static_cast<uint32_t>(gps->getTimestamp());
    gps_fix_.satellites = gps->satellitesCount();
    stopGps();

    Serial.print("GPS fix sat=");
    Serial.print(gps_fix_.satellites);
    Serial.print(" lat=");
    Serial.print(gps_fix_.lat, 5);
    Serial.print(" lon=");
    Serial.print(gps_fix_.lon, 5);
    Serial.print(" alt=");
    Serial.print(gps_fix_.alt_m, 0);
    Serial.println("m");

    // Heure : réglage de l'horloge. Le premier envoi du démarrage s'est fait
    // sur l'horloge non réglée : on le compte comme envoyé maintenant.
    getRTCClock()->setCurrentTime(gps_fix_.unix_utc);
    if (ever_sent_) {
      last_tx_unix_ = gps_fix_.unix_utc;
    }
    CivilClock c = franceCivil(gps_fix_.unix_utc);
    if (c.valid) {
      char line[40];
      snprintf(line, sizeof(line), "heure reglee %02d:%02d:%02d Paris", c.hour, c.minute, c.second);
      Serial.println(line);
    }

    // Position : jamais écrasée si elle a été saisie à la main ; sinon
    // enregistrée à la première fois ou si la station a bougé.
    NodePrefs* prefs = getNodePrefs();
    bool have_saved = prefs->advert_loc_policy == ADVERT_LOC_PREFS && !(prefs->node_lat == 0.0 && prefs->node_lon == 0.0);
    bool manual = have_saved && !pos_from_gps_;
    if (shouldSavePosition(manual, have_saved, prefs->node_lat, prefs->node_lon, gps_fix_.lat, gps_fix_.lon)) {
      prefs->node_lat = gps_fix_.lat;
      prefs->node_lon = gps_fix_.lon;
      prefs->advert_loc_policy = ADVERT_LOC_PREFS;
      pinned_alt_ = gps_fix_.alt_m;
      pos_from_gps_ = true;
      char line[32];
      snprintf(line, sizeof(line), "P %ld\n", lround(pinned_alt_ * 10.0));
      writeFile(kGpsPath, line);
      savePrefs();
      Serial.println("position enregistree");
    } else {
      Serial.println(manual ? "position manuelle conservee" : "position inchangee");
    }
    announcePosition();
  }

  // L'advert de la première minute est construit avant le fix : horloge de
  // mai 2024, souvent sans coordonnées. Au fix, on renvoie la position
  // réellement retenue (GPS, ou la position manuelle si elle prime), avec
  // l'heure GPS. Seulement en flood fr-42.
  void announcePosition() {
    NodePrefs* prefs = getNodePrefs();
    if (prefs->advert_loc_policy == ADVERT_LOC_NONE || (prefs->node_lat == 0.0 && prefs->node_lon == 0.0)) {
      Serial.println("advert sans position");
      return;
    }
    sendSelfAdvertisement(0, true);
    Serial.print("TX advert flood fr-42 ");
    Serial.print(prefs->node_lat, 5);
    Serial.print(' ');
    Serial.println(prefs->node_lon, 5);
  }

  void gpsStatus(char* out, size_t size) {
    if (chase_active_) {
      LocationProvider* gps = sensors.getLocationProvider();
      snprintf(out, size, "GPS recherche %lus/%lus sat=%ld fix=%d", (millis() - chase_started_ms_) / 1000UL,
               kGpsChaseMs / 1000UL, gps ? gps->satellitesCount() : 0L, (gps && gps->isValid()) ? 1 : 0);
    } else if (gps_fix_.valid) {
      snprintf(out, size, "GPS ok sat=%ld lat=%.5f lon=%.5f alt=%.0fm utc=%lu", gps_fix_.satellites, gps_fix_.lat,
               gps_fix_.lon, gps_fix_.alt_m, static_cast<unsigned long>(gps_fix_.unix_utc));
    } else {
      snprintf(out, size, "GPS %s", chase_done_ ? "sans fix" : "inactif");
    }
  }

  bool runCli(const char* line) {
    char cmd[96];
    char reply[160];
    strncpy(cmd, line, sizeof(cmd) - 1);
    cmd[sizeof(cmd) - 1] = 0;
    reply[0] = 0;
    handleCommand(nullptr, 0, cmd, reply);
    Serial.print("# ");
    Serial.println(line);
    if (reply[0]) {
      Serial.print("  -> ");
      Serial.println(reply);
    }
    if (strncmp(reply, "Err", 3) == 0 || strncmp(reply, "Error", 5) == 0 || strncmp(reply, "ERROR", 5) == 0 ||
        strncmp(reply, "Unknown", 7) == 0) {
      return false;
    }
    return true;
  }

  void seedRadio() {
    static const char* kCmds[] = {
        "region def eu europe fr",
        "region put fr-42 fr",
        "region put fr-ara fr",
        "region home fr-42",
        "region default fr-42",
        "region save",
        "set repeat off",
        "set dutycycle 10",
        "set path.hash.mode 1",
        "set advert.interval 240",
        "set flood.advert.interval 12",
        "set cad off",
    };
    bool ok = true;
    for (size_t i = 0; i < sizeof(kCmds) / sizeof(kCmds[0]); ++i) {
      ok = runCli(kCmds[i]) && ok;
    }
    if (ok && writeFile(kSeedPath, "ok\n")) {
      Serial.println("réglages radio enregistrés");
    } else {
      Serial.println("réglages radio incomplets, nouvel essai au prochain boot");
    }
  }

  void printReading(const char* name, const Reading& reading, const char* unit) {
    Serial.print(name);
    Serial.print('=');
    if (!reading.present) {
      Serial.print("n/a");
    } else {
      Serial.print(reading.value, 1);
      Serial.print(unit);
    }
    Serial.print(' ');
  }

  void printMeteo() {
    if (!have_latest_) {
      Serial.println("pas de mesure");
      return;
    }
    printReading("temp", latest_.temp_c, "C");
    printReading("hr", latest_.rh, "%");
    printReading("p", latest_.pressure_hpa, "hPa");
    printReading("gaz", latest_.gas_ohm, "ohm");
    printReading("iaq", latest_.iaq, "");
    printReading("eco2", latest_.eco2_ppm, "ppm");
    printReading("rosee", latest_.dew_c, "C");
    printReading("ressenti", latest_.feels_c, "C");
    printReading("gel", latest_.frost, "");
    printReading("feu", latest_.fire, "");
    printReading("fumee", latest_.smoke, "");
    printReading("batterie", latest_.battery_v, "V");
    Serial.println();
    if (latest_.has_position) {
      Serial.print("pos ");
      Serial.print(latest_.lat, 5);
      Serial.print(' ');
      Serial.print(latest_.lon, 5);
      Serial.print(' ');
      Serial.println(latest_.alt_m, 0);
    }
  }

  bool appendCurated(LppWriter* out) const {
    if (latest_.battery_v.present && !out->add(kLppChNode, kLppVoltage, latest_.battery_v.value)) {
      return false;
    }
    if (latest_.has_position && !out->addGps(kLppChNode, latest_.lat, latest_.lon, latest_.alt_m)) {
      return false;
    }
    if (latest_.temp_c.present && !out->add(kLppChBme, kLppTemperature, latest_.temp_c.value)) {
      return false;
    }
    if (latest_.rh.present && !out->add(kLppChBme, kLppHumidity, latest_.rh.value)) {
      return false;
    }
    if (latest_.pressure_hpa.present && !out->add(kLppChBme, kLppPressure, latest_.pressure_hpa.value)) {
      return false;
    }
    if (latest_.gas_ohm.present && !out->add(kLppChBme, kLppGeneric, latest_.gas_ohm.value)) {
      return false;
    }
    if (latest_.eco2_ppm.present && !out->add(kLppChBme, kLppConcentration, latest_.eco2_ppm.value)) {
      return false;
    }
    if (latest_.iaq.present && !out->add(kLppChIaq, kLppGeneric, latest_.iaq.value)) {
      return false;
    }
    if (latest_.frost.present && !out->add(kLppChFrost, kLppPercentage, latest_.frost.value)) {
      return false;
    }
    if (latest_.fire.present && !out->add(kLppChFire, kLppPercentage, latest_.fire.value)) {
      return false;
    }
    if (latest_.smoke.present && !out->add(kLppChSmoke, kLppPercentage, latest_.smoke.value)) {
      return false;
    }
    if (latest_.dew_c.present && !out->add(kLppChDew, kLppTemperature, latest_.dew_c.value)) {
      return false;
    }
    if (latest_.feels_c.present && !out->add(kLppChFeels, kLppTemperature, latest_.feels_c.value)) {
      return false;
    }
    return out->size() > 0;
  }

  uint32_t airMs(const mesh::Packet* packet) const {
    return radio_driver.getEstAirtimeFor(2 + 4 + packet->payload_len);
  }

  // GRP_TXT du canal : horodatage, octet de type (0), puis « Nom: texte ».
  mesh::Packet* buildGroupText(const mesh::GroupChannel& channel, uint32_t now, const char* body) {
    int body_len = static_cast<int>(strlen(body));
    char prefixed[128];
    int prefix = snprintf(prefixed, sizeof(prefixed), "%s: ", kNodeName);
    if (prefix < 0 || prefix + body_len >= static_cast<int>(sizeof(prefixed))) {
      return nullptr;
    }
    memcpy(prefixed + prefix, body, static_cast<size_t>(body_len));
    int text_len = prefix + body_len;
    uint8_t plain[5 + sizeof(prefixed)];
    memcpy(plain, &now, 4);
    plain[4] = 0;
    memcpy(plain + 5, prefixed, static_cast<size_t>(text_len));
    return createGroupDatagram(PAYLOAD_TYPE_GRP_TXT, channel, plain, static_cast<size_t>(5 + text_len));
  }

  void maybeSendBootText() {
    if (boot_msg_sent_ || !channel_ready_) {
      return;
    }
    unsigned long now_ms = millis();
    if (now_ms < kBootMsgDelayMs || now_ms - boot_msg_try_ms_ < kBootMsgRetryMs) {
      return;
    }
    boot_msg_try_ms_ = now_ms;
    char body[64];
    if (formatBootText(kNodeName, body, static_cast<int>(sizeof(body))) <= 0) {
      boot_msg_sent_ = true;
      return;
    }
    mesh::Packet* pkt = buildGroupText(channel_, getRTCClock()->getCurrentTime(), body);
    if (pkt == nullptr) {
      return;
    }
    uint32_t budget = static_cast<uint32_t>(getRemainingTxBudget());
    if (budget < airMs(pkt)) {
      releasePacket(pkt);
      return;
    }
    int len = pkt->payload_len;
    dispatchFlood(&region_key_, pkt);
    boot_msg_sent_ = true;
    Serial.print("TX demarrage ");
    Serial.print(len);
    Serial.println(" o");
  }

  // createSelfAdvert() est privé dans SensorMesh. Même contenu : type capteur,
  // nom, et position selon advert_loc_policy.
  mesh::Packet* makeSensorAdvert() {
    uint8_t app_data[MAX_ADVERT_DATA_SIZE];
    NodePrefs* prefs = getNodePrefs();
    uint8_t len;
    if (prefs->advert_loc_policy == ADVERT_LOC_NONE) {
      AdvertDataBuilder builder(ADV_TYPE_SENSOR, prefs->node_name);
      len = builder.encodeTo(app_data);
    } else if (prefs->advert_loc_policy == ADVERT_LOC_SHARE) {
      AdvertDataBuilder builder(ADV_TYPE_SENSOR, prefs->node_name, sensors.node_lat, sensors.node_lon);
      len = builder.encodeTo(app_data);
    } else {
      AdvertDataBuilder builder(ADV_TYPE_SENSOR, prefs->node_name, prefs->node_lat, prefs->node_lon);
      len = builder.encodeTo(app_data);
    }
    return createAdvert(self_id, app_data, len);
  }

  // Dix minutes après l'allumage, une fois l'horloge réelle connue : advert
  // flood fr-ara, puis le texte de présence sur #meteo, flood fr-ara.
  // L'advert est créé à l'envoi, pas au boot, pour porter l'heure courante.
  void maybeSendAraAdvert() {
    if (ara_advert_sent_ || !meteo_ready_) {
      return;
    }
    if (millis() < kAraAdvertMs) {
      return;
    }
    uint32_t now = getRTCClock()->getCurrentTime();
    if (now < kMinValidUnix) {
      return;
    }
    mesh::Packet* advert = makeSensorAdvert();
    if (advert == nullptr) {
      return;
    }
    char body[64];
    if (formatBootText(kNodeName, body, static_cast<int>(sizeof(body))) <= 0) {
      releasePacket(advert);
      ara_advert_sent_ = true;
      return;
    }
    mesh::Packet* text = buildGroupText(meteo_channel_, now, body);
    if (text == nullptr) {
      releasePacket(advert);
      return;
    }
    uint32_t cost = airMs(advert) + airMs(text);
    if (static_cast<uint32_t>(getRemainingTxBudget()) < cost) {
      releasePacket(advert);
      releasePacket(text);
      return;
    }
    uint8_t hash_size = static_cast<uint8_t>(getNodePrefs()->path_hash_mode + 1);
    uint32_t gap_ms = airMs(advert) + 250;
    sendFloodScoped(ara_key_, advert, 0, hash_size);
    sendFloodScoped(ara_key_, text, gap_ms, hash_size);
    ara_advert_sent_ = true;
    Serial.println("TX advert flood fr-ara + texte #meteo");
  }

  void dispatchFlood(const TransportKey* scope, mesh::Packet* packet) {
    uint8_t hash_size = static_cast<uint8_t>(getNodePrefs()->path_hash_mode + 1);
    if (scope == nullptr || scope->isNull()) {
      sendFlood(packet, 0, hash_size);
    } else {
      sendFloodScoped(*scope, packet, 0, hash_size);
    }
  }

  void sendFloodFr42(mesh::Packet* packet, uint32_t delay_ms) {
    if (packet == nullptr) {
      return;
    }
    uint8_t hash_size = static_cast<uint8_t>(getNodePrefs()->path_hash_mode + 1);
    sendFloodScoped(region_key_, packet, delay_ms, hash_size);
  }

  mesh::Packet* makeDataPacket(uint8_t copy_tag) {
    uint8_t lpp[128];
    LppWriter writer(lpp, static_cast<int>(sizeof(lpp)));
    if (!appendCurated(&writer) || 4 + writer.size() > MAX_GROUP_DATA_LENGTH) {
      return nullptr;
    }
    uint8_t plain[4 + sizeof(lpp)];
    plain[0] = static_cast<uint8_t>(kStmetDataType & 0xff);
    plain[1] = static_cast<uint8_t>(kStmetDataType >> 8);
    plain[2] = static_cast<uint8_t>(writer.size());
    memcpy(plain + 3, writer.data(), writer.size());
    // Hors du LPP : 0 = local, 1 = flood. Un décodeur qui respecte
    // l'octet de longueur ignore cet octet.
    plain[3 + writer.size()] = copy_tag;
    return createGroupDatagram(PAYLOAD_TYPE_GRP_DATA, channel_, plain, 4 + writer.size());
  }

  int queueScope(int* bytes_out) {
    mesh::Packet* flood_pkt = makeDataPacket(1);
    if (flood_pkt == nullptr) {
      return 0;
    }
    if (bytes_out != nullptr) {
      *bytes_out = flood_pkt->payload_len;
    }
    sendFloodFr42(flood_pkt, 0);
    return 1;
  }

  void beat() {
    unsigned long now_ms = millis();
    if (last_beat_ms_ != 0 && now_ms - last_beat_ms_ < 10000UL) {
      return;
    }
    last_beat_ms_ = now_ms;
    NodePrefs* prefs = getNodePrefs();
    Serial.print("ecoute ");
    Serial.print(kChannelName);
    Serial.print(" h");
    Serial.print(channel_.hash[0], HEX);
    Serial.print(' ');
    Serial.print(kRegionFlood);
    Serial.print(" rx=");
    Serial.print(rx_floods_);
    Serial.print(" cr=");
    Serial.print(prefs->cr);
    Serial.print(" cad=");
    Serial.println(prefs->cad_enabled ? "on" : "off");
  }

  void maybePublish() {
    if (!channel_ready_ || !have_latest_) {
      return;
    }
    if (!sample_pending_ && !force_tx_) {
      return;
    }
    uint32_t now = getRTCClock()->getCurrentTime();
    Cadence cadence = evaluateCadence(latest_, have_prev_, prev_, bands_, ever_sent_ ? last_tx_unix_ : now);
    if (!force_tx_ && !txDue(ever_sent_, now, last_tx_unix_, cadence.interval_s)) {
      sample_pending_ = false;
      return;
    }

    mesh::Packet* probe = makeDataPacket(0);
    if (probe == nullptr) {
      return;
    }
    uint32_t budget = static_cast<uint32_t>(getRemainingTxBudget());
    uint32_t data_air = airMs(probe);
    releasePacket(probe);

    mesh::Packet* text_pkt = nullptr;
    uint32_t text_air = 0;
    char body[96];
    body[0] = 0;
#if defined(STATION_TEST_TX)
    if (formatMeteoLine(latest_, body, static_cast<int>(sizeof(body))) > 0) {
      text_pkt = buildGroupText(channel_, now, body);
      if (text_pkt != nullptr) {
        text_air = airMs(text_pkt);
      }
    }
    uint32_t text_cost = text_air;
    uint32_t data_cost = data_air;
    bool send_text = text_pkt != nullptr && budget >= text_cost;
    bool send_data = budget >= data_cost + (send_text ? text_cost : 0);
    if (!send_text && text_pkt != nullptr) {
      releasePacket(text_pkt);
      text_pkt = nullptr;
    }
    if (!send_text && !send_data) {
      return;
    }
#else
    DutyPlan plan = planDutyTx(budget, data_air, data_air, false);
    bool send_text = false;
    bool send_data = plan.send_data;
    if (!send_data) {
      return;
    }
#endif

    int bytes = 0;
    int n = 0;
    if (send_text) {
      int text_len = text_pkt->payload_len;
      sendFloodFr42(text_pkt, 0);
      Serial.print("TX essai texte ");
      Serial.print(text_len);
      Serial.println(" o flood fr-42");
      text_pkt = nullptr;
    }
    if (send_data) {
      n = queueScope(&bytes);
    }
    if (n == 0 && !send_text) {
      return;
    }

    prev_ = latest_;
    have_prev_ = true;
    ever_sent_ = true;
    last_tx_unix_ = now;
    sample_pending_ = false;
    force_tx_ = false;
    const char* mode = "normal";
    if (cadence.mode == TxMode::Shock) {
      mode = "choc";
    } else if (cadence.mode == TxMode::OutOfRange) {
      mode = "hors-plage";
    }
    Serial.print("TX ");
#if defined(STATION_TEST_TX)
    Serial.print("essai ");
#endif
    Serial.print(mode);
    Serial.print(' ');
    Serial.print(bytes);
    Serial.print(" o x");
    Serial.println(n);
  }

  void bleWrite(const uint8_t* data, size_t len) { ble_.writeFrame(data, len); }

  void bleWriteByte(uint8_t code) { bleWrite(&code, 1); }

  // Réponses minimales du protocole compagnon : l'appli obtient SELF_INFO,
  // pousse l'heure, puis termine ses synchros sans rester bloquée. Les
  // canaux et contacts renvoyés sont vides : ce n'est pas le pager.
  void onBleFrame(const uint8_t* frame, size_t len) {
    if (len == 0) {
      return;
    }
    switch (frame[0]) {
      case 22:
        replyDeviceInfo();
        break;
      case 1:
        replySelfInfo();
        break;
      case 6:
        setClockFromBle(frame, len);
        break;
      case 5:
        replyClock();
        break;
      case 20:
        replyBattery();
        break;
      case 40:
        bleWriteByte(21);
        break;
      case 10:
        bleWriteByte(10);
        break;
      case 4:
        replyNoContacts();
        break;
      case 31:
        replyEmptyChannel(len >= 2 ? frame[1] : 0);
        break;
      case 66:
        runBleCli(frame, len);
        break;
      default:
        break;
    }
  }

  void replyDeviceInfo() {
    uint8_t out[82];
    memset(out, 0, sizeof(out));
    out[0] = 13;
    out[1] = 7;
    out[2] = 1;
    out[3] = 1;
    uint32_t pin = kBleClockPin;
    memcpy(&out[4], &pin, 4);
    strncpy(reinterpret_cast<char*>(&out[8]), FIRMWARE_BUILD_DATE, 11);
    strncpy(reinterpret_cast<char*>(&out[20]), "Seeed", 39);
    strncpy(reinterpret_cast<char*>(&out[60]), FIRMWARE_VERSION, 19);
    bleWrite(out, sizeof(out));
  }

  void replySelfInfo() {
    NodePrefs* prefs = getNodePrefs();
    uint8_t out[MAX_FRAME_SIZE];
    memset(out, 0, sizeof(out));
    int i = 0;
    out[i++] = 5;
    out[i++] = 4;
    out[i++] = static_cast<uint8_t>(prefs->tx_power_dbm);
    out[i++] = 22;
    memcpy(&out[i], self_id.pub_key, PUB_KEY_SIZE);
    i += PUB_KEY_SIZE;
    int32_t lat = static_cast<int32_t>(prefs->node_lat * 1000000.0);
    int32_t lon = static_cast<int32_t>(prefs->node_lon * 1000000.0);
    memcpy(&out[i], &lat, 4);
    i += 4;
    memcpy(&out[i], &lon, 4);
    i += 4;
    out[i++] = prefs->multi_acks;
    out[i++] = prefs->advert_loc_policy;
    out[i++] = 0;
    out[i++] = 0;
    uint32_t freq = static_cast<uint32_t>(prefs->freq * 1000.0f);
    uint32_t bw = static_cast<uint32_t>(prefs->bw * 1000.0f);
    memcpy(&out[i], &freq, 4);
    i += 4;
    memcpy(&out[i], &bw, 4);
    i += 4;
    out[i++] = prefs->sf;
    out[i++] = prefs->cr;
    int name_len = static_cast<int>(strlen(prefs->node_name));
    if (name_len > 40) {
      name_len = 40;
    }
    memcpy(&out[i], prefs->node_name, static_cast<size_t>(name_len));
    i += name_len;
    bleWrite(out, static_cast<size_t>(i));
  }

  void setClockFromBle(const uint8_t* frame, size_t len) {
    if (len < 5) {
      return;
    }
    uint32_t secs = 0;
    memcpy(&secs, frame + 1, 4);
    uint32_t curr = getRTCClock()->getCurrentTime();
    if (secs >= curr) {
      getRTCClock()->setCurrentTime(secs);
      if (ever_sent_) {
        last_tx_unix_ = secs;
      }
      bleWriteByte(0);
      Serial.print("BT heure reglee ");
      Serial.println(secs);
    } else {
      uint8_t err[2] = {1, 6};
      bleWrite(err, 2);
      Serial.println("BT heure refusee");
    }
  }

  void replyClock() {
    uint8_t reply[5];
    reply[0] = 9;
    uint32_t now = getRTCClock()->getCurrentTime();
    memcpy(&reply[1], &now, 4);
    bleWrite(reply, 5);
  }

  void replyBattery() {
    uint8_t reply[11];
    memset(reply, 0, sizeof(reply));
    reply[0] = 12;
    uint16_t mv = board.getBattMilliVolts();
    memcpy(&reply[1], &mv, 2);
    bleWrite(reply, sizeof(reply));
  }

  void replyNoContacts() {
    uint8_t start[5] = {2, 0, 0, 0, 0};
    bleWrite(start, 5);
    bleWriteByte(4);
  }

  void runBleCli(const uint8_t* frame, size_t len) {
    if (len < 2) {
      return;
    }
    char cmd[96];
    size_t n = len - 1;
    if (n >= sizeof(cmd)) {
      n = sizeof(cmd) - 1;
    }
    memcpy(cmd, frame + 1, n);
    cmd[n] = 0;
    char reply[160];
    reply[0] = 0;
    handleCommand(nullptr, 0, cmd, reply);
    uint8_t out[MAX_FRAME_SIZE];
    out[0] = 29;
    size_t rlen = strlen(reply);
    if (rlen > sizeof(out) - 1) {
      rlen = sizeof(out) - 1;
    }
    memcpy(out + 1, reply, rlen);
    bleWrite(out, 1 + rlen);
  }

  void replyEmptyChannel(uint8_t index) {
    uint8_t reply[50];
    memset(reply, 0, sizeof(reply));
    reply[0] = 18;
    reply[1] = index;
    bleWrite(reply, sizeof(reply));
  }
};

StdRNG fast_rng;
SimpleMeshTables tables;
MyMesh the_mesh(board, radio_driver, *new ArduinoMillis(), fast_rng, rtc_clock, tables);

static char command[160];
static bool radio_ok = false;
static bool mesh_up = false;
static bool sensors_booted = false;

static void bootMesh() {
  fast_rng.begin(radio_driver.getRngSeed());

  FILESYSTEM* fs;
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  InternalFS.begin();
  fs = &InternalFS;
  IdentityStore store(InternalFS, "");
#elif defined(ESP32)
  SPIFFS.begin(true);
  fs = &SPIFFS;
  IdentityStore store(SPIFFS, "/identity");
#elif defined(RP2040_PLATFORM)
  LittleFS.begin();
  fs = &LittleFS;
  IdentityStore store(LittleFS, "/identity");
  store.begin();
#else
#error "need to define filesystem"
#endif
  if (!store.load("_main", the_mesh.self_id)) {
    the_mesh.self_id = radio_new_identity();
    int count = 0;
    while (count < 10 && (the_mesh.self_id.pub_key[0] == 0x00 || the_mesh.self_id.pub_key[0] == 0xFF)) {
      the_mesh.self_id = radio_new_identity();
      count++;
    }
    store.save("_main", the_mesh.self_id);
  }

  Serial.print("Sensor ID: ");
  mesh::Utils::printHex(Serial, the_mesh.self_id.pub_key, PUB_KEY_SIZE);
  Serial.println();

  command[0] = 0;
  the_mesh.begin(fs);
  station_fs = fs;
  the_mesh.bringUp();
  mesh_up = true;

  // Annonce flood fr-42, une minute après l'allumage. Pas d'annonce directe.
  the_mesh.sendSelfAdvertisement(static_cast<int>(kBootAdvertMs), true);
  Serial.println("annonce flood fr-42 dans 60 s");
  the_mesh.startBleClock();
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println(kProjectName);
  Serial.println(kFirmwareVersion);
#if defined(STATION_TEST_TX)
  Serial.print("essai radio toutes les ");
  Serial.print(STATION_TEST_INTERVAL_S);
  Serial.println(" s");
#endif
  Serial.println("mesures : flood fr-42");
  Serial.println("annonce #meteo : flood fr-ara a 10 min");
  Serial.flush();
  setFranceTz();

  board.begin();

  radio_ok = radio_init();
  if (!radio_ok) {
    Serial.println("radio init echec");
    Serial.flush();
    return;
  }
  bootMesh();
}

void loop() {
  if (!radio_ok) {
    radio_ok = radio_init();
    if (!radio_ok) {
      Serial.println("radio init echec");
      delay(2000);
      return;
    }
    bootMesh();
  }
  if (!mesh_up) {
    return;
  }
  if (!sensors_booted) {
    the_mesh.loop();
    sensors.begin();
    the_mesh.startGpsChase();
    sensors_booted = true;
    Serial.println("capteurs prets");
    Serial.flush();
  }

  int len = strlen(command);
  if (len >= static_cast<int>(sizeof(command))) {
    command[0] = 0;
    len = 0;
  }
  while (Serial.available() && len < static_cast<int>(sizeof(command)) - 1) {
    char c = Serial.read();
    if (c != '\n') {
      command[len++] = c;
      command[len] = 0;
    }
    Serial.print(c);
  }
  if (len == static_cast<int>(sizeof(command)) - 1) {
    command[sizeof(command) - 2] = '\r';
    command[sizeof(command) - 1] = 0;
  }

  if (len > 0 && command[len - 1] == '\r') {
    command[len - 1] = 0;
    char reply[160];
    the_mesh.handleCommand(nullptr, 0, command, reply);
    if (reply[0]) {
      Serial.print("  -> ");
      Serial.println(reply);
    }
    command[0] = 0;
  }

  board.loop();
  the_mesh.loop();
  the_mesh.pollBleClock();
  sensors.loop();
  rtc_clock.tick();
}
