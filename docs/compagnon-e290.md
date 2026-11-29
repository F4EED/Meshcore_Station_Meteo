# Compagnon e-ink Heltec Vision Master E290

Version : **`e290_meteo_V0.0.1`** (`FIRMWARE_VERSION`, `firmware/companion/platformio.ini`), build `29 Nov 2026`, release [e290_meteo_V0.0.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290_meteo_V0.0.1), essayée sur la carte le 29 novembre 2026 avec les deux applis (voir [État](#état)).

`firmware/companion/` est un compagnon Bluetooth MeshCore pour la [Heltec Vision Master E290](https://heltec.org/project/vision-master-e290) (ESP32-S3, SX1262, dalle e-ink 296×128). Le téléphone s’y connecte comme à n’importe quel compagnon. L’écran suit la station météo.

## Ce qu’il fait

- Radio verrouillée à chaque démarrage sur les réglages de la station : 869,618 MHz, 62,5 kHz, SF 8, CR 8, mot de synchro privé `0x12`, 22 dBm, gain de réception boosté, CAD coupé, duty cycle 10 % (facteur d’airtime 9), chemins sur 2 octets, région `fr-42`.
- Canal `#germacrisepublic` (secret `81f937fdec56c4005a9f78c05f723d05`, hash `0x81`) inscrit s’il manque.
- Nom annoncé `Meteo E290`, Bluetooth `MeshCore-Meteo E290`, code `123456`. Le Bluetooth reste visible **10 minutes** après l’allumage, comme sur la station ; une session déjà ouverte n’est pas coupée.
- **N’émet aucune trame MeshCore** : il écoute seulement.
- Capteurs repérés par les annonces de type capteur, le préfixe de clé dans le chemin d’un flood, et le nom en tête d’un texte `Nom: …`. À l’allumage, l’écran suit `St Met GMC1 gest. crise`. Une trame entendue en direct, sans préfixe, lui est attribuée (ou au nom du texte s’il vient d’arriver). Les autres capteurs s’ajoutent à la liste sans changer l’écran.

## Écrans

- **Simple** (au démarrage, commande `affiche large`) : toute la dalle. En haut, date et heure locale du dernier relevé ; puis température, humidité, pression, rosée et ressenti, avec unité (`C`, `%`, `hPa`) et une flèche (monte, descend, deux barres si stable).
- **Complet** (`affiche complet`) : tableau et courbe des 12 dernières heures.

L’appli Android **MC-Conf E290** (`e290-reglages/`, `com.meshcore.e290_reglages`, 1.0.0+1, release [e290-reglages-1.0.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290-reglages-1.0.0)) choisit l’écran et règle l’horloge, l’identité, la radio et les annonces ([e290-reglages/README.md](../e290-reglages/README.md)). MC-Conf_MTO 1.2.0 sait aussi changer l’écran du compagnon.

| Geste | Bouton Boot (GPIO0) | Bouton GPIO21 |
| --- | --- | --- |
| Clic | grandeur suivante | capteur suivant |
| Double clic | grandeur précédente | |
| Appui long | liste des capteurs | capteur précédent |
| Dans la liste, clic | ligne suivante | choisir cette ligne |
| Dans la liste, appui long | choisir la ligne | revenir au tableau |

## Consommation et e-ink

Rafraîchissement partiel seulement si l’image change ; un rafraîchissement complet toutes les 16 mises à jour efface l’image fantôme. Le Wi-Fi n’est pas compilé. On ne le coupe pas par `WiFi.mode` au démarrage : cet appel bloque ensuite le Bluetooth et l’écran reste sur Loading. Horloge à 240 MHz (palier de la carte avec PSRAM). L’alimentation de la dalle (Vext) n’est pas coupée entre deux images : sur cette carte, la couper fige l’affichage. La consommation de fond reste celle de l’écoute LoRa, boostée comme sur la station.

## Fichiers

| Fichier | Rôle |
| --- | --- |
| `firmware/companion/MeteoBook.h` | Carnet des capteurs et historique, sans Arduino, testé sur PC (`test/test_companion.cpp`) |
| `firmware/companion/MeteoUi.cpp`, `MeteoUi.h` | Écrans e-ink, boutons, commandes `affiche …` |
| `firmware/companion/platformio.ini` | Environnement `Heltec_E290_meteo_companion_ble` |
| `firmware/patches/companion-meteo.patch` | Crochets dans `companion_radio`, BLE 10 min, pas d’émission, `E290Display` |
| `scripts/build-companion.sh` | Clone MeshCore au même commit que la station, applique le patch, compile, écrit les images dans `firmware/releases/` |

Les en-têtes de `firmware/station/` (LPP, constantes) sont partagés avec la station.

## Images

| Fichier | Adresse | Taille | SHA-256 |
| --- | --- | --- | --- |
| `firmware/releases/e290_meteo_V0.0.1-complet.bin` | `0x0` (bootloader, partitions, `boot_app0`, appli) | 1 342 624 octets | `7676848f7112ed01b993dfb7746f4f551c4f1b21b4c8e9e676ae2bd21219ed12` |
| `firmware/releases/e290_meteo_V0.0.1.bin` | `0x10000` (appli seule) | 1 277 088 octets | `bc11cc4482685ad1bd9c1cc92e2cd26e46ba461ad242a92642eb1d4c2c4b02b2` |

Compilées sous Windows sur GMC-Poste-maitre (PlatformIO 6.1.19, MeshCore `81dbae59`), depuis les sources de `main`. Flash : 1 276 665 octets sur 6 553 600 (19,5 %), RAM 199 796 octets sur 8 388 608.

## Compiler et flasher

```bash
./scripts/build-companion.sh
```

Flasher l’image complète (port à adapter) :

```bash
esptool.py --chip esp32s3 --port COMx write_flash 0x0 firmware/releases/e290_meteo_V0.0.1-complet.bin
```

Ou, depuis `build/MeshCore` après `build-companion.sh` : `pio run -e Heltec_E290_meteo_companion_ble -t upload`. Si le port ne s’ouvre pas : maintenir Boot, appuyer sur Reset, relâcher Boot.

Après le flash, envoyer l’heure du téléphone (MC-Conf E290) : la trame météo ne la contient pas, et c’est cette horloge qui s’affiche.

## État

Le 29 novembre 2026 à 14:02 (heure de Paris), l’agent Cursor « Firmware Heltec E290 » a flashé sur la carte une image compilée à partir des mêmes sources (code identique ; elle ne diffère de l’image publiée que par l’heure de compilation et les empreintes embarquées, 69 octets). Les tests PC (`test_companion`) n’ont pas pu tourner sur le poste Windows (pas de `g++`).

Le soir même, cette image a été essayée avec le téléphone (Core X4, Android 10) :

- **MC-Conf E290 1.0.0**, vers 20:23 : liaison, `ver` → `e290_meteo_V0.0.1 (Build: 29 Nov 2026)`, horloge lue, bascule Simple → Complet → Simple acceptée.
- **MC-Conf_MTO 1.2.0**, vers 20:28 : « Compagnon relié. L’écran se règle ici. », section Écran seule.
- Le carnet `/meteo.book` lu sur la carte suivait `St Met GMC1 gest. crise` (dernier relevé à 19:26, courbe sur 12 h).

La release est passée de pré-release à release normale après cet essai.

Une seule appli tient la liaison Bluetooth à la fois : si Meteo-MC est relié au compagnon, les applis de réglage ne le voient pas (« Une liaison déjà ouverte la masque »).

### Mode téléchargement qui ne s’efface pas

Le toucher USB à 1200 bauds sur le port du firmware met le bit `FORCE_DOWNLOAD_BOOT` du registre `RTC_CNTL_OPTION1` (`0x6000812C`). La carte reste alors en mode téléchargement ROM (autre port COM, USB `303A:1001`), même après un reset. Le 29 novembre, elle y est même retombée seule plus tard dans la soirée. Ni Reset, ni `--after hard_reset`, ni la commande `run` ne la font repartir. Il faut effacer le bit, puis faire un reset :

```bash
esptool.py --chip esp32s3 --port COMx --before no_reset --after hard_reset --no-stub write_mem 0x6000812C 0 0x1
```

Le firmware revient alors sur son port habituel (USB `303A:0002`).
