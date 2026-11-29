# Meshcore_Station_Meteo

**Meshcore_Station_Meteo** est la station météo de F4EED pour le réseau **MeshCore** en France. Une carte Seeed Wio Tracker **L1 Pro**, sans écran, mesure l’air avec un **BME688** et publie ces mesures sur le maillage LoRa, sans service météo en ligne et sans prévision. Le dépôt est [F4EED/Meshcore_Station_Meteo](https://github.com/F4EED/Meshcore_Station_Meteo), sous licence MIT.

Ce README donne la vue d’ensemble. Le détail est dans le dossier [`docs/`](docs/) (liste en fin de page).

## Où en est le projet

| Pièce | Version | Où |
| --- | --- | --- |
| Firmware de la carte | `st_meteo_V3.1` (compilé le 29 nov 2026) | `firmware/`, image `firmware/releases/st_meteo_V3.1.uf2` |
| Appli Android de réglage **MC-Conf_MTO** | `1.2.0+4` (testée sur téléphone le 29 nov 2026) | `station-reglages/` |
| Appli Android **MC-Conf E290** (réglages du compagnon e-ink) | `1.0.0+1` (testée sur téléphone le 29 nov 2026) | `e290-reglages/` |
| Appli Android de courbes **Meteo-MC** | `99.0.5+31` | APK sur la release seulement, code hors de ce dépôt |
| Compagnon e-ink **Vision Master E290** | `e290_meteo_V0.0.1` (essayée sur la carte le 29 nov 2026) | `firmware/companion/`, images `firmware/releases/e290_meteo_V0.0.1*.bin`, [docs/compagnon-e290.md](docs/compagnon-e290.md) |

Chaque composant a son tag Git : [st_meteo_V3.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.1) pour le firmware, [MC-Conf_MTO-1.1.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.1.1) pour l’appli de réglage. L’APK `MC-Conf_MTO-1.1.1.apk` est sur la release [MC-Conf_MTO-1.1.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.1.1) ; `Meteo-MC-99.0.5.apk` et l’ancien `MC-Conf_MTO-1.1.0.apk` restent sur la release [st_meteo_V3.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.0). L’image `st_meteo_V3.1` a été testée sur le L1 Pro le 29 novembre 2026 ([docs/flash-l1-pro.md](docs/flash-l1-pro.md)). MC-Conf_MTO 1.2.0 et MC-Conf E290 1.0.0, testées sur téléphone le même jour avec la station et le compagnon E290, ont leurs releases : [MC-Conf_MTO-1.2.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.2.0) et [e290-reglages-1.0.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290-reglages-1.0.0). Le compagnon e-ink a sa release [e290_meteo_V0.0.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290_meteo_V0.0.1), essayée sur la carte le 29 novembre 2026 avec les deux applis. L’historique des versions est dans [CHANGELOG.md](CHANGELOG.md).

**Important :** l’image `st_meteo_V3.1` publiée est compilée en **mode essai** (`STATION_TEST_TX`), par choix assumé de F4EED pour le moment. Elle émet toutes les **30 minutes**, quel que soit l’état de la mesure. La cadence « intelligente » (créneaux, hors plage, choc) est dans le code mais ne choisit pas encore le délai. Voir [Cadence](#cadence).

## Vue d’ensemble

```
BME688 ──I2C──► L1 Pro (st_meteo_V3.1, nœud sensor) ──LoRa 869,618 MHz──► répéteurs fr-42 ──► compagnons MeshCore
                     │                                                                         (pager, dongle USB…)
                     ├── console USB (CLI texte)  ◄── PC                                              │
                     └── Bluetooth 10 min ◄── MC-Conf_MTO (réglages)                   Meteo-MC   ◄──┘ (courbes)
```

La station ne parle qu’à la radio. Les mesures se lisent sur un **compagnon** MeshCore qui a le canal **#germacrisepublic** : T-LoRa Pager, dongle USB, téléphone avec Meteo-MC.

## Contenu du dépôt

| Chemin | Contenu |
| --- | --- |
| `firmware/station/` | Code de la station : `main.cpp` (classe `MyMesh`, dérivée de `SensorMesh`), et en-têtes sans Arduino testés sur PC : bandes, cadence, IAQ, indices, LPP, texte, GPS, heure de Paris, constantes |
| `firmware/variant/` | `platformio.ini` de l’environnement `WioTrackerL1_meteo` et `fix_wire_timeout.py` (attentes I2C bornées) |
| `firmware/patches/` | `sensor-telemetry-hook.patch` : ajoute le crochet `onTelemetryBuilt` à `simple_sensor` de MeshCore |
| `firmware/companion/` | Compagnon Bluetooth e-ink pour la Heltec Vision Master E290 ([docs/compagnon-e290.md](docs/compagnon-e290.md)) ; patch `firmware/patches/companion-meteo.patch` |
| `firmware/releases/` | Images UF2 du L1 Pro : `st_meteo_V3.1.uf2` est l’image en service ; `st_meteo_V3.0.uf2` et `Meshcore_Station_Meteo-0.0.1.uf2` sont gardées pour l’historique. Images ESP32-S3 du compagnon E290 : `e290_meteo_V0.0.1-complet.bin` (0x0) et `e290_meteo_V0.0.1.bin` (0x10000) |
| `scripts/` | `build.sh` (clone MeshCore, compile, produit l’UF2), `build-companion.sh` (compagnon E290) et `test.sh` (tests C++ sur PC) |
| `test/` | `test_station.cpp` : IAQ, indices, cadence, LPP, bandes, hash de canal ; `test_companion.cpp` : carnet des capteurs du compagnon |
| `station-reglages/` | Appli Flutter **MC-Conf_MTO** ([station-reglages/README.md](station-reglages/README.md)) |
| `e290-reglages/` | Appli Flutter **MC-Conf E290**, réglages du compagnon e-ink ([e290-reglages/README.md](e290-reglages/README.md)) |
| `docs/` | Documentation détaillée et captures d’écran (`docs/ecrans/`) |

## Matériel

| Pièce | Rôle |
| --- | --- |
| Seeed Wio Tracker **L1 Pro** | nRF52840, radio SX1262, GPS L76K. Firmware **sans écran** |
| **BME688** | Température, humidité, pression, gaz. I2C sur le connecteur Grove (bus **Wire1**, **SDA = D18**, **SCL = D17**), adresse `0x76` ou `0x77` |
| Antenne 868 MHz | À visser avant toute émission |
| Alimentation | Li-ion du L1 Pro, avec le solaire du boîtier si la station est autonome |

Le BME688 est lu par la bibliothèque Adafruit BME680. Le logiciel Bosch BSEC n’est pas utilisé : l’IAQ est calculé par la station elle-même (`IaqScore.h`). La puissance d’émission de la puce est **22 dBm**, sous le plafond de **27 dBm** PIRE ; le L1 Pro n’a pas d’amplificateur externe.

## Ce que fait la station

- Rôle MeshCore **capteur** (type de contact `sensor`, valeur 4). Elle **ne relaie pas** (`disable_fwd`, `set repeat off`) et **ne répond à aucune demande radio** de mesure : elle émet selon sa cadence, ou sur la commande console `tx`.
- Elle relit le BME688 toutes les 60 s, calcule IAQ, eCO2 estimé, rosée, ressenti et trois indices (gel/verglas, feu météo, fumée).
- Elle publie un `GRP_DATA` binaire (LPP) sur le canal hashtag **#germacrisepublic**, en flood **`fr-42`** seulement.
- Elle garde la radio en réception permanente (pas de sommeil). La cadence ne limite que l’émission.
- Le nom du nœud est figé à la compilation : `St Met GMC1 gest. crise` (`kNodeName`). Il est réécrit à chaque démarrage.

## Radio MeshCore

Profil France [meshcore.fr](https://www.meshcore.fr/), EU/UK Narrow :

| Réglage | Valeur | Remarque |
| --- | --- | --- |
| Fréquence | 869,618 MHz | Canal MeshCore France |
| Bande passante | 62,5 kHz | Narrow |
| Spreading factor | SF 8 | |
| Coding rate | 8 | Chez RadioLib, taux 4/8 (`LORA_CR=8`) |
| Puissance | 22 dBm | `LORA_TX_POWER=22` |
| Duty cycle | 10 % | `set dutycycle 10`, posé une fois (marqueur `/stmet.seed`) |
| Sync word | `0x12` | Mot privé du firmware MeshCore ; meshcore.fr ne le publie pas |
| Chemin | `path.hash.mode 1` | Adresses de chemin sur 2 octets, comme les répéteurs |
| CAD | coupé | Forcé à chaque démarrage |
| Relais | coupé | `disable_fwd = 1` à chaque démarrage |

À **chaque démarrage**, `lockRadio()` recolle fréquence, bande, SF, CR, puissance, CAD coupé, relais coupé, `path.hash.mode 1`, gain RX boosté et le nom du nœud. Le fichier de réglages de MeshCore survit à la copie UF2 : sans ce recollement, une image précédente pouvait laisser CR 5 et rendre la station sourde. Conséquence : un `set freq`, `set radio`, `set tx`, `set cad on` ou `set name` saisi ensuite est **recouvert au prochain démarrage**. C’est le **comportement voulu** : la station doit toujours repartir sur le profil France et son nom, quoi qu’ait laissé une image ou une appli.

Au premier démarrage seulement (fichier `/stmet.seed` absent), la station applique aussi `set repeat off`, `set dutycycle 10`, `set advert.interval 240` (annonce zero-hop toutes les 4 h), `set flood.advert.interval 12` (annonce flood toutes les 12 h) et `set cad off`.

## Canal #germacrisepublic et région fr-42

**Le canal** dit qui peut lire la mesure. Il s’appelle **#germacrisepublic**, en minuscules, sans underscore, et ce nom est figé. C’est un canal **hashtag** MeshCore : la clé est déduite du nom. Ce n’est pas un canal public à seize zéros.

- Calcul : SHA-256 du nom entier, dièse compris, puis les 16 premiers octets (vecteur de contrôle : `#test` donne `9cd8fcf22a47333b591d96a2b848b73f`).
- Secret de `#germacrisepublic` : **`81f937fdec56c4005a9f78c05f723d05`**
- Hash d’air : **`0x81`** (premier octet du SHA-256 de ces 16 octets)

Le T-LoRa Pager calcule cette clé tout seul dès qu’on saisit un nom commençant par `#`. Le canal Public d’usine du pager (`8b3387e9c5cdea6ac9e5edbaa115cd72`, hash `0x11`) et la clé à seize zéros (hash `0x37`) sont d’autres salons, que la station n’écoute pas. Pas à pas pour le pager et le compagnon USB : [docs/compagnon-canal.md](docs/compagnon-canal.md).

**La région** dit jusqu’où le réseau relaie. Les mesures partent en flood **`fr-42`** (Loire). `fr-42` est aussi la région « home » et la région par défaut du nœud. À chaque démarrage, la station exécute :

```
region def eu europe fr
region put fr-42 fr
region put fr-ara fr
region allowf fr
region allowf fr-42
region allowf fr-ara
region allowf *
region home fr-42
region default fr-42
region save
```

`fr-42` est un enfant de `fr`. Un répéteur qui ne connaît que `fr` ne relaie pas un flood étiqueté `fr-42` : il faut lui ajouter ce nom. La clé de transport de `fr-42` est le début du SHA-256 de `#fr-42` ; elle n’a rien à voir avec le secret du canal.

En réception, la station ne jette aucun flood pour une question de région (`filterRecvFloodPacket` laisse tout passer) et ne reconnaît que le hash `0x81` pour déchiffrer.

## Ce qui est envoyé

### Trame binaire GRP_DATA (les mesures)

Un `GRP_DATA` (`0x06`) chiffré avec le secret du canal, en flood `fr-42` :

| Octets | Contenu |
| --- | --- |
| 0–1 | type de donnée `0xFF42`, petit-boutiste (plage de développement MeshCore) |
| 2 | longueur N du LPP |
| 3 … 3+N−1 | CayenneLPP |
| 3+N | `1` (marque de copie flood ; hors longueur, un décodeur qui respecte N l’ignore) |

Carte LPP de ce `GRP_DATA` :

| Canal | Type LPP | Grandeur |
| --- | --- | --- |
| 1 | 116 tension, 136 GPS | batterie (V) ; position seulement si la station en a une |
| 2 | 103, 104, 115, 100, 125 | air °C, humidité % (1 octet, ×2), pression hPa, résistance du gaz en ohms (entier ×1), eCO2 estimé en ppm |
| 3 | 100 | IAQ 0–500 (entier ×1) |
| 4 | 120 | indice gel / verglas, 0–100 |
| 5 | 120 | indice feu météo, 0–100 |
| 6 | 120 | indice fumée, 0–100 |
| 7 | 103 | point de rosée °C |
| 8 | 103 | température ressentie °C |

Un compagnon en mode texte n’affiche pas ce `GRP_DATA`. Meteo-MC le lit via la trame compagnon `0x1B`.

La même grandeur passe aussi dans la **télémétrie sensor** MeshCore (lue sur demande après login avec le mot de passe admin, ou poussée vers un abonné). Dans cette télémétrie, le canal 1 porte en plus la température du micro, qui n’est pas l’air.

### Textes GRP_TXT

Tous commencent par `St Met GMC1 gest. crise: ` (nom du nœud) et partent sur `#germacrisepublic` en flood `fr-42`, sauf l’annonce `#meteo` :

| Quand | Texte | Console |
| --- | --- | --- |
| Une fois, environ 5 s après le démarrage | `Station météo St Met GMC1 gest. crise allumée` | `TX demarrage N o` |
| À chaque envoi, **en mode essai seulement** | ligne de mesure, par exemple `T 15.0 HR 55.0 P 1013.2 rosée 6.0 ressenti 14.1 gel 0 feu 2 fumée 0` | `TX essai texte N o flood fr-42` |
| Une fois, 10 min après le démarrage, si l’horloge est réglée (≥ 2026) | `Station météo St Met GMC1 gest. crise allumée` sur le canal hashtag **#meteo** (secret `7ca4f9aad450fd2a87f308d7c4dd0b4d`, hash `0x78`), précédé d’une annonce de nœud, les deux en flood **`fr-ara`** | `TX advert flood fr-ara + texte #meteo` |

La ligne de mesure ne contient que T, HR, P, rosée, ressenti, gel, feu et fumée. Le gaz, l’IAQ, l’eCO2 et la batterie ne sont que dans le binaire. Ce n’est pas un bulletin de prévision.

### Annonces de nœud (adverts)

| Annonce | Moment |
| --- | --- |
| Flood `fr-42` | 60 s après le démarrage (`annonce flood fr-42 dans 60 s`) |
| Flood `fr-42` avec position | Au premier fix GPS, si une position est retenue |
| Flood `fr-ara` | 10 min après le démarrage, avec le texte `#meteo` |
| Zero-hop périodique | `advert.interval`, 240 min |
| Flood périodique | `flood.advert.interval`, 12 h |

## Cadence

La station relit le capteur toutes les 60 s (`SENSOR_READ_INTERVAL_SECS`). Elle retient un **échantillon frais** toutes les 5 minutes (`kSamplePeriodS = 300`) : c’est lui qui nourrit l’IAQ et la décision d’envoi. Elle compare la mesure au **dernier envoi** :

| Situation (ordre de priorité) | Délai avant le prochain envoi |
| --- | --- |
| Choc : T ±3 °C, HR ±15 points, P ±5 hPa, gaz ±30 % relatif, IAQ ±50, eCO2 ±200 ppm, ou un indice ±25 points | 5 min |
| Hors plage : une grandeur présente sort de `[low, high]` de sa bande | 1 h |
| Calme, horloge réglée | Prochain créneau **06:00**, **12:00** ou **18:00**, heure de Paris (au moins 60 s) |
| Horloge pas encore réglée | 6 h |

Le premier échantillon utilisable part tout de suite. L’envoi attend si le budget de duty cycle est trop court pour le `GRP_DATA`.

**Mode essai (image publiée).** `platformio.ini` définit `STATION_TEST_TX=1` et `STATION_TEST_INTERVAL_S=1800`. Dans ce mode, le délai vaut toujours **1 800 s** (le mode choc / hors plage / normal n’est plus qu’un libellé dans la console, `TX essai choc|hors-plage|normal`), l’échantillon frais est pris toutes les 30 min, et chaque envoi ajoute la ligne de texte si le duty cycle le permet. Ce mode essai est un **choix assumé** pour le moment : il donne une trame régulière pour vérifier la portée et les compagnons. Retirer `STATION_TEST_TX` de `firmware/variant/platformio.ini` et recompiler rend la cadence du tableau.

L’IAQ écarte les trois premiers échantillons frais (chauffe du capteur gaz). En mode essai, l’IAQ, l’eCO2 et la fumée apparaissent donc au 4ᵉ échantillon, environ 1 h 30 après le démarrage ; en mode normal, environ 15 min.

### Bandes (seuils)

Neuf bandes : `temp`, `humidity`, `pressure`, `gas`, `iaq`, `co2`, `frost`, `fire`, `smoke`. Chacune a sept nombres : moyenne, low, high, veryLow, warnLow, warnHigh, veryHigh. Seuls `low` et `high` comptent pour la cadence. Valeurs d’usine (`StationBands.h`, chiffres du firmware Gaulix 0.1.2) :

| Bande | moy | low | high | veryLow | warnLow | warnHigh | veryHigh |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| temp °C | 15 | −10 | 40 | −20 | 0 | 35 | 45 |
| humidity % | 55 | 20 | 90 | 10 | 30 | 80 | 95 |
| pressure hPa (usine) | 1013 | 980 | 1040 | 960 | 990 | 1030 | 1050 |
| pressure hPa (**compilée**) | 930 | 897 | 957 | 877 | 907 | 947 | 967 |
| gas Ω | 50 000 | 5 000 | 10 000 000 | 1 000 | 10 000 | 5 000 000 | 20 000 000 |
| iaq | 50 | 0 | 150 | 0 | 25 | 100 | 200 |
| co2 ppm | 600 | 400 | 1500 | 350 | 500 | 1000 | 2000 |
| frost, fire, smoke | 0 | 0 | 40 | 0 | 0 | 25 | 70 |

Le BME688 mesure la pression à l’altitude de la station. `platformio.ini` remplace donc la bande de pression par `STATION_PRESSURE_BAND = "930 897 957 877 907 947 967"` (station autour de 930 hPa). Pour une autre altitude, modifier cette valeur et recompiler. La commande `bands` peut changer chaque bande ; le résultat est gardé dans `/stmet.bands`.

## Indices calculés

Ce sont des aides à la lecture calculées sur la mesure du moment. Pas une prévision, pas un IFM Météo-France, pas un avis de verglas routier. Formules exactes : [docs/indices.md](docs/indices.md).

| Indice | Principe | Repère à 15 °C / 55 % |
| --- | --- | --- |
| Point de rosée | Magnus–Tetens, `a = 17,62`, `b = 243,12` | ≈ 6,0 °C |
| Ressenti | Steadman sans vent sous 27 °C, indice de chaleur NWS au-dessus | ≈ 14,1 °C |
| Gel / verglas | Air froid et saturé, ou très humide près de 0 °C, 0–100 | 0 |
| Feu météo | Ångström `HR/20 + (27 − T)/10`, ramené sur 0–100 | 2 |
| Fumée | `(IAQ − 100) / 200 × 100`, borné 0–100 | selon IAQ |
| eCO2 | `400 + IAQ × 4`, estimation, pas un capteur CO2 | selon IAQ |

## GPS, horloge et Bluetooth

- **GPS.** À chaque démarrage, une chasse au fix tourne **20 min** au plus, en parallèle de la mesure et de la radio. Un fix est accepté avec au moins 4 satellites, une position non nulle et une date ≥ 2026, stables pendant 3 s. La station règle alors son horloge sur l’heure GPS, coupe le GPS et envoie un advert flood `fr-42` avec la position. La position est enregistrée la première fois, puis seulement si la station a bougé de plus de 100 m ; une position saisie à la main n’est jamais écrasée. Sans fix, la dernière position est gardée ; la station n’annonce jamais 0,0.
- **Horloge.** La carte n’a pas d’horloge sur pile : après chaque démarrage, l’heure repart au 15 mai 2024 tant que le GPS, la console (`time`) ou MC-Conf_MTO ne l’a pas réglée.
- **Bluetooth.** Pendant les **10 min** qui suivent l’allumage, et tant que personne n’est connecté, la carte s’annonce `MeshCore-Station`, code d’appairage `123456`. Une liaison ouverte continue après les 10 min. Le Bluetooth sert à **MC-Conf_MTO**. La station n’y répond qu’à un sous-ensemble du protocole compagnon (détail dans [docs/firmware.md](docs/firmware.md)).

## Console USB

Le L1 Pro expose une console texte USB CDC (`VID_2886` / `PID_1667`, interface `MI_00`, COM25 sur le poste GMC-Poste-maitre). Commandes terminées par un retour chariot. En plus du CLI MeshCore (`ver`, `time`, `advert`, `advert.zerohop`, `get …`, `set …`, `password …`), la station ajoute :

| Commande | Effet |
| --- | --- |
| `meteo` | Affiche la dernière mesure et la position |
| `bands` | Affiche les neuf bandes |
| `bands <nom>` | Affiche une bande |
| `bands <nom> moy low high veryLow warnLow warnHigh veryHigh` | Remplace une bande. Exige veryLow ≤ low ≤ warnLow ≤ warnHigh ≤ high ≤ veryHigh et low < high, sinon `Err …` |
| `gps` | État de la chasse GPS ou dernier fix |
| `tx` | Force un envoi flood `fr-42`, sous réserve du duty cycle |

Toutes les 10 s, la console écrit `ecoute #germacrisepublic h81 fr-42 rx=… cr=8 cad=off`. Messages de démarrage, réception et dépannage : [docs/firmware.md](docs/firmware.md).

Le mot de passe d’administration compilé est `meteo` (`ADMIN_PASSWORD`). À changer dès la première console avec `password <nouveau>`.

## Télécharger

| Fichier | Où | Rôle | SHA-256 |
| --- | --- | --- | --- |
| `st_meteo_V3.1.uf2` (723 968 octets) | `firmware/releases/`, tag [st_meteo_V3.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.1) | Image du L1 Pro, compilée sous Windows, testée sur carte le 29 nov 2026 | `380891c31d7a9528ca023ea26a5e0f1a8035cae14e0f01caaf294785e90eca53` |
| `e290_meteo_V0.0.1-complet.bin` (1 342 624 octets) | `firmware/releases/`, release [e290_meteo_V0.0.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290_meteo_V0.0.1) | Compagnon Vision Master E290, image complète à écrire en `0x0` | `7676848f7112ed01b993dfb7746f4f551c4f1b21b4c8e9e676ae2bd21219ed12` |
| `e290_meteo_V0.0.1.bin` (1 277 088 octets) | idem | Appli seule, à écrire en `0x10000` | `bc11cc4482685ad1bd9c1cc92e2cd26e46ba461ad242a92642eb1d4c2c4b02b2` |
| `MC-Conf_MTO-1.2.0.apk` (50 761 649 octets) | release [MC-Conf_MTO-1.2.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.2.0) | Réglages Bluetooth de la station, et écran du compagnon E290 | `8dcd2c4d8e5b6d1d376a4c10d15dc0a56a3da38e7e28d71b859c0079892af241` |
| `MC-Conf_E290-1.0.0.apk` (50 745 297 octets) | release [e290-reglages-1.0.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290-reglages-1.0.0) | Réglages du compagnon E290, `com.meshcore.e290_reglages` | `1059f9c3301a020cb927c4014b7b9f34d286819d367b09174b1404b45ee1057a` |
| `MC-Conf_MTO-1.1.1.apk` | release [MC-Conf_MTO-1.1.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.1.1) | Réglages Bluetooth, `com.meshcore.station_reglages` | `5e55fc55c33c541d7118d1bbf68d5481894f1a5a83a3baceee0338776f216f8e` |
| `Meteo-MC-99.0.5.apk` | release [st_meteo_V3.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.0) | Courbes, `com.meshcore.meshcore_meteo` | `e53b4740a58ffb05289dcc0cb8d0ba22abda5959bc77bd109528c6cfa4c0a146` |

Les APK ne sont pas versionnés dans Git (Meteo-MC dépasse la taille acceptée).

## Compiler et tester

Il faut Git, Python 3 et [PlatformIO](https://platformio.org/) (`pio`). Depuis la racine :

```bash
./scripts/test.sh    # tests C++ sur le PC : IAQ, indices, cadence, LPP, bandes, hash du canal
./scripts/build.sh   # compile l'image et écrit firmware/releases/<kFirmwareVersion>.uf2
```

`build.sh` clone MeshCore dans `build/MeshCore`, au commit `81dbae592ffad40b4212bc0b37e82b38da08f4bc` (v1.18.0), applique le patch de télémétrie, copie `firmware/station/` dans `examples/station_meteo`, lance `pio run -e WioTrackerL1_meteo`, convertit le `.hex` en UF2 (famille nRF52840 `0xADA52840`) et copie le résultat sous `firmware/releases/`. Après chaque compilation publiée, relever l’empreinte (`sha256sum firmware/releases/st_meteo_V3.1.uf2`) et mettre à jour ce README, le changelog et la release.

Changer de version : modifier `kFirmwareVersion` dans `firmware/station/StationConfig.h` **et** `FIRMWARE_VERSION` dans `firmware/variant/platformio.ini` (les deux doivent rester identiques ; le test `test_station.cpp` vérifie aussi la chaîne), puis `FIRMWARE_BUILD_DATE`.

## Flasher

Résumé : double appui rapide sur reset, copier `st_meteo_V3.1.uf2` sur le volume UF2, attendre le redémarrage, puis régler l’heure par la console (`time <unix UTC>`) et relancer les annonces. Le guide complet, avec les vérifications, est [docs/flash-l1-pro.md](docs/flash-l1-pro.md).

## Applications

| Appli | Plateforme | Ce qu’elle fait | Doc |
| --- | --- | --- | --- |
| MC-Conf_MTO | Android | Se connecte en Bluetooth à la **station** pendant ses 10 min, lit et envoie les réglages par le CLI, pousse l’heure du téléphone | [station-reglages/README.md](station-reglages/README.md) |
| MC-Conf E290 | Android | Se connecte en Bluetooth au **compagnon E290** pendant ses 10 min : écran simple ou complet, horloge, identité, radio, annonces | [e290-reglages/README.md](e290-reglages/README.md) |
| Meteo-MC | Android | Copie de [meshcore-open](https://github.com/zjs81/meshcore-open) avec un écran **Station météo** : enregistre les trames `0xFF42` reçues par un compagnon et trace les courbes | APK de la release |

<p>
<img src="docs/ecrans/meteo-mc.png" alt="Meteo-MC : la station dans les contacts" width="240">
<img src="docs/ecrans/meteo-mc-courbes.png" alt="Meteo-MC : courbes de température et d’humidité" width="240">
<img src="docs/ecrans/mc-conf.png" alt="MC-Conf_MTO reliée à la station" width="240">
</p>

## Choix assumés

Ces comportements sont voulus pour le moment :

- **Mode essai.** L’image publiée émet toutes les 30 min (`STATION_TEST_TX=1`) ; la cadence intelligente reste dans le code, prête à être activée. Voir [Cadence](#cadence).
- **Radio et nom réimposés au démarrage.** MC-Conf_MTO et la console peuvent envoyer `set name`, `set radio`, `set tx` et `set cad`, mais `lockRadio()` rétablit le nom, la radio, la puissance et le CAD coupé à chaque démarrage. Voir [Radio MeshCore](#radio-meshcore).
- **Pas de réponse à la demande.** La station ne répond à aucune commande radio : elle émet selon sa cadence, ou sur `tx` à la console.

## Documentation

| Document | Sujet |
| --- | --- |
| [docs/firmware.md](docs/firmware.md) | Firmware en détail : fichiers, démarrage, persistance, console, Bluetooth |
| [docs/flash-l1-pro.md](docs/flash-l1-pro.md) | Flasher le L1 Pro et vérifier la mise en service |
| [docs/compagnon-canal.md](docs/compagnon-canal.md) | Régler le pager et un compagnon USB sur `#germacrisepublic` / `fr-42` |
| [docs/indices.md](docs/indices.md) | Formules des indices, de l’IAQ et de l’eCO2 |
| [docs/compagnon-e290.md](docs/compagnon-e290.md) | Compagnon e-ink Vision Master E290 : écrans, boutons, images, flash |
| [station-reglages/README.md](station-reglages/README.md) | MC-Conf_MTO |
| [e290-reglages/README.md](e290-reglages/README.md) | MC-Conf E290 |
| [CHANGELOG.md](CHANGELOG.md) | Historique des versions |

## Licence

MIT, voir [LICENSE](LICENSE).
