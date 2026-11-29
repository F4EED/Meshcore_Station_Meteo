#pragma once

// Constantes de la station. Le firmware MeshCore (pin documenté dans le README)
// reste la pile radio ; ce fichier ne dépend pas d'Arduino.

#include <stdint.h>

// MeshCore 1.18.0, examples/simple_sensor. TELEM_CHANNEL_SELF vaut 1.
// Le BME688 est le premier capteur d'environnement : canal suivant.
static constexpr uint8_t kLppChNode = 1;
static constexpr uint8_t kLppChBme = 2;
static constexpr uint8_t kLppChIaq = 3;
static constexpr uint8_t kLppChFrost = 4;
static constexpr uint8_t kLppChFire = 5;
static constexpr uint8_t kLppChSmoke = 6;
static constexpr uint8_t kLppChDew = 7;
static constexpr uint8_t kLppChFeels = 8;

// Cayenne LPP 1.6.1 (mêmes numéros que la bibliothèque liée par MeshCore).
static constexpr uint8_t kLppTemperature = 103;
static constexpr uint8_t kLppHumidity = 104;
static constexpr uint8_t kLppPressure = 115;
static constexpr uint8_t kLppVoltage = 116;
static constexpr uint8_t kLppGeneric = 100;
static constexpr uint8_t kLppConcentration = 125;
static constexpr uint8_t kLppPercentage = 120;
static constexpr uint8_t kLppAltitude = 121;
static constexpr uint8_t kLppGps = 136;

// Groupe binaire, plage de développement MeshCore (FF00–FFFF).
// Charge utile = LPP Cayenne. Les GRP_TXT (démarrage, #meteo, ligne d'essai) sont à part.
static constexpr uint16_t kStmetDataType = 0xFF42;

// Nom exact, figé. Minuscules, sans underscore, sans autre casse.
// Canal hashtag MeshCore : le secret est les 16 premiers octets de
// SHA-256 du nom, dièse compris (companion_protocol, vecteur #test =
// 9cd8fcf22a47333b591d96a2b848b73f). Pour ce nom :
// 81f937fdec56c4005a9f78c05f723d05. Le hash d'air est le premier octet
// de SHA-256 de ces 16 octets : 0x81. Les 16 octets suivants du secret
// restent à zéro (clé 128 bits : MAC sur 32, AES sur 16).
static constexpr char kChannelName[] = "#germacrisepublic";
static constexpr uint8_t kChannelAirHash = 0x81;

// Annonce de présence, distincte des mesures. Canal hashtag #meteo :
// secret 7ca4f9aad450fd2a87f308d7c4dd0b4d, hash d'air 0x78.
// Dix minutes après l'allumage : advert flood limité à fr-ara, puis le
// texte de présence sur ce canal, flood fr-ara lui aussi.
static constexpr char kMeteoChannelName[] = "#meteo";
static constexpr uint8_t kMeteoChannelAirHash = 0x78;
static constexpr char kAraRegion[] = "fr-ara";
static constexpr uint32_t kAraAdvertMs = 10u * 60u * 1000u;

// Région du nœud. Chaque mesure part seulement en flood limité à fr-42.
static constexpr char kRegionNode[] = "fr-42";
static constexpr char kRegionFlood[] = "fr-42";

// Nom du projet. L'image s'annonce ainsi à la commande ver.
// Le nœud sur l'air reste kNodeName.
static constexpr char kProjectName[] = "Meshcore_Station_Meteo";
static constexpr char kFirmwareVersion[] = "st_meteo_V3.1";

static constexpr char kNodeName[] = "St Met GMC1 gest. crise";

// 1er janvier 2026 UTC. En dessous, l'horloge n'a pas été réglée : l'horloge
// volatile de MeshCore démarre en mai 2024 et ne doit pas passer pour l'heure réelle.
static constexpr uint32_t kMinValidUnix = 1767225600u;

static constexpr uint32_t kGpsChaseMs = 20u * 60u * 1000u;
// Bluetooth compagnon, le temps de laisser l'appli Android pousser l'heure.
static constexpr uint32_t kBleClockWindowMs = 10u * 60u * 1000u;
static constexpr uint32_t kBleClockPin = 123456;
// Annonce au démarrage : flood fr-42 à 1 min.
// L'annonce fr-ara / #meteo part à part, à kAraAdvertMs.
static constexpr uint32_t kBootAdvertMs = 60u * 1000u;
// Le capteur est relu toutes les 60 s (SENSOR_READ_INTERVAL_SECS dans
// platformio.ini). Un échantillon « frais » (IAQ, cadence, séries) n'est pris
// qu'au bout de kSamplePeriodS.
// STATION_TEST_TX (phases d'essai) : un envoi radio toutes les
// STATION_TEST_INTERVAL_S secondes, et un échantillon frais au même rythme.
#ifndef STATION_TEST_INTERVAL_S
#define STATION_TEST_INTERVAL_S 1800
#endif
#if defined(STATION_TEST_TX)
static constexpr uint32_t kSamplePeriodS = STATION_TEST_INTERVAL_S;
#else
static constexpr uint32_t kSamplePeriodS = 300;
#endif

// Affecte value à dst et renvoie true seulement si la valeur change.
// Sert à n'écrire les réglages en flash que s'ils ont vraiment changé.
template <typename T, typename U>
inline bool assignIfChanged(T& dst, U value) {
  T next = static_cast<T>(value);
  if (dst == next) {
    return false;
  }
  dst = next;
  return true;
}
