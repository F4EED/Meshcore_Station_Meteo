# Firmware de la station — détail

Version décrite : **`st_meteo_V3.1`** (`kFirmwareVersion`, `firmware/station/StationConfig.h`), base MeshCore v1.18.0 au commit `81dbae592ffad40b4212bc0b37e82b38da08f4bc`, exemple `simple_sensor`. Vue d’ensemble dans le [README](../README.md).

## Fichiers

| Fichier | Rôle |
| --- | --- |
| `firmware/station/main.cpp` | Classe `MyMesh` (dérivée de `SensorMesh`), `setup()` et `loop()`. Radio, régions, canal, cadence d’envoi, GPS, Bluetooth, console |
| `StationConfig.h` | Constantes : canaux LPP, nom et hash du canal, régions, nom du nœud, version, durées (GPS 20 min, Bluetooth 10 min, advert 60 s, `#meteo` 10 min), période d’échantillon |
| `StationBands.h` | Neuf bandes, valeurs d’usine, lecture et contrôle d’une ligne `bands`, bande de pression compilée (`STATION_PRESSURE_BAND`) |
| `WeatherCadence.h` | Choc / hors plage / créneaux 06:00-12:00-18:00, et délai fixe en mode essai |
| `IaqScore.h` | IAQ 0–500 à partir du gaz et de l’humidité, sans BSEC, trois échantillons de chauffe écartés |
| `DerivedIndices.h` | Rosée, ressenti, gel/verglas, feu, fumée, eCO2 estimé |
| `LppEncoder.h` | Écriture et lecture CayenneLPP 1.6.1 (humidité sur 1 octet) |
| `MeteoText.h` | Ligne de mesure et texte de démarrage ; partage du budget entre texte et binaire |
| `GpsFix.h` | Critères d’un bon fix, seuil de déplacement de 100 m |
| `CivilTime.h` | Heure de Paris (`CET-1CEST,M3.5.0,M10.5.0/3`) |
| `firmware/variant/platformio.ini` | Environnement `WioTrackerL1_meteo` et tous les `-D` de compilation |
| `firmware/variant/fix_wire_timeout.py` | Script PlatformIO qui borne à 25 ms les attentes du maître I2C nRF52 (TWIM), pour qu’un Grove muet ne bloque pas `setup()` |
| `firmware/patches/sensor-telemetry-hook.patch` | Ajoute `onTelemetryBuilt(CayenneLPP&)` à `SensorMesh`, appelé quand la télémétrie est construite (requête et boucle) |
| `test/test_station.cpp` | Tests sur PC des en-têtes ci-dessus (`./scripts/test.sh`) |

Les en-têtes ne dépendent pas d’Arduino : ils se compilent tels quels avec `g++` pour les tests.

## Drapeaux de compilation (`platformio.ini`)

| Drapeau | Valeur | Effet |
| --- | --- | --- |
| `LORA_TX_POWER` | 22 | Puissance puce, dBm |
| `LORA_CR` | 8 | Coding rate 4/8 |
| `SX126X_CURRENT_LIMIT` | 140 | mA |
| `SX126X_RX_BOOSTED_GAIN` | 1 | Gain RX boosté |
| `GPS_L76K`, `GPS_BAUD_RATE` | 1, 9600 | GPS du L1 Pro |
| `ENV_INCLUDE_GPS`, `ENV_INCLUDE_BME680` | 1 | Capteurs MeshCore activés |
| `ENV_PIN_SDA`, `ENV_PIN_SCL` | 18, 17 | Grove Wire1 |
| `DEFAULT_FLOOD_SCOPE_NAME` | `fr-42` | Portée flood par défaut |
| `ADVERT_NAME` | `St Met GMC1 gest. crise` | Nom initial (le code le réimpose de toute façon via `kNodeName`) |
| `ADVERT_LAT`, `ADVERT_LON` | 0.0 | Pas de position compilée |
| `ADMIN_PASSWORD` | `meteo` | Mot de passe admin initial |
| `FIRMWARE_VERSION` | `st_meteo_V3.1` | Doit rester égal à `kFirmwareVersion` |
| `FIRMWARE_BUILD_DATE` | `29 Nov 2026` | Date affichée par `ver` et envoyée en Bluetooth |
| `STATION_PRESSURE_BAND` | `930 897 957 877 907 947 967` | Bande de pression de départ |
| `STATION_TEST_TX` | 1 | Mode essai : envoi toutes les `STATION_TEST_INTERVAL_S` |
| `STATION_TEST_INTERVAL_S` | 1800 | 30 min |
| `SENSOR_READ_INTERVAL_SECS` | 60 | Relecture du capteur |
| `DISABLE_BLE_LED` | — | Pas de LED Bluetooth |

## Démarrage

Ordre réel des opérations et lignes affichées sur la console USB (un port ouvert après le démarrage ne voit que la suite) :

1. `setup()` affiche `Meshcore_Station_Meteo`, `st_meteo_V3.1`, `essai radio toutes les 1800 s` (mode essai), `mesures : flood fr-42`, `annonce #meteo : flood fr-ara a 10 min`.
2. Initialisation radio. En cas d’échec : `radio init echec`, nouvel essai toutes les 2 s dans `loop()`.
3. `Sensor ID: <clé publique>` (identité `_main`, créée au premier démarrage).
4. `lockRadio()` : recolle la radio et le nom, puis `radio 869.618 bw 62.5 sf 8 cr 8`.
5. `ensureRegions()` : chaque commande `region …` est affichée (`# region …`, puis `  -> réponse`).
6. Premier démarrage seulement (`/stmet.seed` absent) : `seedRadio()` (`set repeat off`, `set dutycycle 10`, `set path.hash.mode 1`, `set advert.interval 240`, `set flood.advert.interval 12`, `set cad off`, et les régions), puis `réglages radio enregistrés` ou `réglages radio incomplets, nouvel essai au prochain boot`.
7. `canal #meteo h78 | #germacrisepublic h81 cle 81F937FDEC56C4005A9F78C05F723D05`, puis `RX armee`. Si un hash calculé ne correspond pas à la constante : `hash canal inattendu` ou `hash #meteo inattendu`.
8. `annonce flood fr-42 dans 60 s`.
9. Bluetooth : `BT horloge 10 min, nom MeshCore-Station, PIN 123456` (ou `BT annonce non demarree`).
10. Premier tour de `loop()` : démarrage des capteurs, `chasse GPS 20 min` (ou `GPS absent`), puis `capteurs prets`.
11. Environ 5 s après le démarrage : texte de démarrage, `TX demarrage N o`.
12. Au premier échantillon utilisable : premier envoi (`TX essai texte …`, puis `TX essai normal N o x1`).

## Boucle

Chaque tour de `loop()` : console, `board.loop()`, `MyMesh::loop()` (GPS, pile MeshCore, envoi des mesures, texte de démarrage, annonce `#meteo`, battement), Bluetooth, capteurs, horloge.

Le battement, toutes les 10 s :

```
ecoute #germacrisepublic h81 fr-42 rx=<floods reçus> cr=8 cad=off
```

Chaque `GRP_TXT` ou `GRP_DATA` reçu en flood affiche une ligne :

| Ligne | Sens |
| --- | --- |
| `RX data h81` | `GRP_DATA` du canal `#germacrisepublic` |
| `RX txt h81` | `GRP_TXT` du canal `#germacrisepublic` |
| `RX txt h11` | canal Public d’usine du pager |
| `RX txt h37` | clé à seize zéros, que la station n’ouvre pas |
| suffixe `ouvert` | flood sans code de transport (pas de région) |

La station ne déchiffre que le hash `0x81` (`searchChannelsByHash`). Elle ne répond à aucun texte reçu.

Lignes d’envoi :

| Ligne | Sens |
| --- | --- |
| `TX essai texte N o flood fr-42` | Ligne de mesure (mode essai) |
| `TX [essai ]normal|hors-plage|choc N o x1` | `GRP_DATA` envoyé, N octets |
| `TX advert flood fr-42 <lat> <lon>` | Advert avec position, au fix GPS |
| `advert sans position` | Fix sans position retenue |
| `TX advert flood fr-ara + texte #meteo` | Annonce des 10 min |

## Persistance (InternalFS)

| Fichier | Contenu |
| --- | --- |
| Réglages MeshCore (`NodePrefs`) | Radio, nom, position, intervalles d’annonce, duty cycle… Radio, nom, puissance, CAD, relais et `path.hash.mode` sont réimposés à chaque démarrage |
| Identité `_main` | Clé du nœud |
| `/stmet.seed` | `ok` après le premier `seedRadio()` réussi |
| `/stmet.bands` | Bandes modifiées par `bands` (une ligne par bande). Lues après les bandes compilées, donc elles priment |
| `/stmet.gps` | `P <altitude en dm>` : la position enregistrée vient du GPS. Sans ce fichier, une position enregistrée est considérée comme manuelle et le GPS ne la remplace pas. Le firmware n’efface jamais ce fichier : une position saisie par `set lat` / `set lon` après un premier fix GPS reste traitée comme « GPS » et peut être remplacée si la station a bougé de plus de 100 m |

D’après le code (`lockRadio()`), la copie UF2 n’efface pas InternalFS : ces fichiers survivent à un reflash.

## Mesure et envoi

- Le crochet `onTelemetryBuilt` reçoit la télémétrie construite par `SensorMesh` (relecture toutes les 60 s). La station en extrait T, HR, P, gaz (canal 2) et batterie (canal 1), calcule IAQ, indices et position, puis ajoute ses canaux LPP 2 à 8 à cette télémétrie.
- Un échantillon est « frais » toutes les `kSamplePeriodS` (300 s, ou 1 800 s en mode essai). Seul un échantillon frais met à jour l’IAQ, les séries de MeshCore (batterie et température, 288 points à 5 min) et déclenche l’évaluation d’envoi.
- `maybePublish()` calcule la cadence, vérifie le délai (`txDue`) et le budget de duty cycle, puis construit le `GRP_DATA` (`makeDataPacket`) à partir de la dernière mesure. En mode essai, il construit aussi la ligne de texte ; le texte part seulement si le budget couvre texte et binaire, sinon le binaire passe seul.
- Après un envoi, la mesure envoyée devient la référence du choc suivant.
- Quand l’horloge est réglée (GPS ou Bluetooth) après un premier envoi, l’instant du dernier envoi est recalé sur la nouvelle heure.

## Bluetooth compagnon

Actif 10 min après l’allumage (`kBleClockWindowMs`), nom `MeshCore-Station`, code `123456`, service Nordic UART. Une session ouverte n’est pas coupée au bout des 10 min ; dès qu’elle se ferme après ce délai, le Bluetooth s’éteint (`BT horloge coupe`).

La station répond à un sous-ensemble du protocole compagnon MeshCore, juste assez pour MC-Conf_MTO :

| Commande reçue | Réponse |
| --- | --- |
| `0x16` device query | `0x0D`, 82 octets : version 7, un canal, code `123456`, date de build, modèle `Seeed`, version `st_meteo_V3.1` |
| `0x01` app start | `0x05` self info : type 4 (sensor), puissance, clé publique, position, fréquence, bande, SF, CR, nom |
| `0x06` + uint32 | Règle l’horloge si l’heure n’est pas plus ancienne que l’heure courante (`0x00`), sinon `0x01 06`. Console : `BT heure reglee <unix>` ou `BT heure refusee` |
| `0x05` | `0x09` + heure courante |
| `0x14` | `0x0C` + batterie en mV |
| `0x28` | `0x15` vide (pas de variables) |
| `0x0A` | `0x0A` (pas de message) |
| `0x04` | liste de contacts vide (`0x02` puis `0x04`) |
| `0x1F` + index | `0x12` canal vide |
| `0x42` + texte | Exécute la commande CLI, répond `0x1D` + texte de la réponse |
| autre | rien |

La console USB est une console texte, pas une liaison compagnon encadrée `3C`/`3E`.

## Choix voulus

- **Mode essai.** L’image publiée garde `STATION_TEST_TX=1` (envoi toutes les 1 800 s, avec la ligne de texte) pour le moment. C’est un choix de F4EED : une trame régulière pour vérifier la portée et les compagnons. La cadence choc / hors plage / créneaux reste dans le code ; il suffit de retirer `STATION_TEST_TX` de `platformio.ini` et de recompiler pour l’activer.
- **`lockRadio()` à chaque démarrage.** Radio, nom, puissance, CAD coupé, relais coupé et `path.hash.mode` sont réimposés à chaque démarrage, même après un `set` depuis la console ou MC-Conf_MTO. C’est voulu : la station repart toujours sur le profil France et sur son nom, quoi qu’ait laissé une image précédente ou une appli.
- **Pas de réponse à la demande.** La station ne répond à aucune commande reçue par radio.

## Compilation reproductible

Une même source ne donne pas exactement les mêmes octets sur deux postes : recompiler `st_meteo_V3.0` sous Linux donne la même taille (723 968 octets) mais une autre empreinte que l’image compilée sous Windows, avec des adresses décalées de quelques octets (chemins de compilation différents). Pour vérifier une image, comparer son SHA-256 à celui du CHANGELOG, pas à une recompilation locale.
