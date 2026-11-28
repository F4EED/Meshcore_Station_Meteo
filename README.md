# Meshcore_Station_Meteo

**Meshcore_Station_Meteo** est la station météo de F4EED pour le réseau **MeshCore** en France. Une carte mesure l’air là où elle est installée, puis envoie ces mesures sur le maillage. Le dépôt est [F4EED/Meshcore_Station_Meteo](https://github.com/F4EED/Meshcore_Station_Meteo), licence MIT.

Elle publie des mesures. Les pages qui suivent disent le matériel, le réglage radio, le rythme d’envoi, les indices calculés sur place, et la façon de compiler puis de flasher.

## But

Le nœud reste dehors, sans écran et sans lien vers un service météo en ligne. Il lit le BME688, il garde la radio en écoute, et il parle quand la mesure le justifie :

- aux heures calmes, trois fois dans la journée ;
- plus souvent si une valeur sort des seuils ;
- encore plus souvent si la météo change d’un coup.

Les autres postes MeshCore qui ont le canal **#germacrisepublic** peuvent lire ces trames. Le nom est figé : minuscules, sans underscore. Le rôle de la carte est un **capteur** (type de contact MeshCore `sensor`, valeur 4). La carte émet seule, selon sa cadence : elle ne répond à aucune demande envoyée par radio. Elle ne relaie pas le trafic des voisins : ce travail reste aux répéteurs.

## Matériel

| Pièce | Rôle |
| --- | --- |
| Seeed Wio Tracker **L1 Pro** | nRF52840, radio SX1262, GPS L76K. Firmware **sans écran** |
| **BME688** | Température, humidité, pression, gaz. Branché en I2C sur le connecteur Grove |
| Antenne 868 MHz | À visser avant toute émission |
| Alimentation | Li-ion du L1 Pro, avec le solaire du boîtier si la station est autonome |

Le BME688 est lu par la bibliothèque Adafruit BME680 (le BME688 s’en sert). Le logiciel Bosch BSEC n’est pas utilisé. L’adresse I2C est `0x76` ou `0x77`. Le bus est **Wire1** du Grove : **SDA = D18**, **SCL = D17**.

À chaque démarrage, le GPS cherche un fix pendant vingt minutes au plus, **en parallèle** : la station mesure, écoute et émet normalement pendant ce temps. Ce délai vise un fix à froid à l’intérieur, près d’une fenêtre. Dès que le fix est bon (au moins 4 satellites, position et date valides, sans interruption pendant 3 secondes), la station mémorise la position, la date et l’heure, règle son horloge sur l’heure GPS, envoie un advert flood `fr-42` portant cette position, puis coupe le GPS. La position est enregistrée à la première fois, puis seulement si la station a bougé de plus de 100 m. Une position saisie à la main n’est jamais écrasée. Sans fix au bout de vingt minutes, la dernière position enregistrée est conservée, et la station n’annonce pas de coordonnées si elle n’en a jamais eu, pour ne pas publier un point 0,0. La carte n’a pas d’horloge sur pile : l’heure est donc reprise du GPS à chaque démarrage. Pendant les dix premières minutes après l’allumage, et tant que personne n’est connecté, le Bluetooth compagnon s’annonce `MeshCore-Station`, code `123456`. **MC-Conf_MTO** s’y connecte pour l’heure et les réglages. Une liaison déjà ouverte continue après ces dix minutes ; tant qu’elle est ouverte, la carte n’annonce plus le Bluetooth. Meteo-MC reste sur le pager.

La puissance d’émission de la puce est **22 dBm**, sous le plafond de **27 dBm** PIRE du plan français. Le L1 Pro n’a pas d’amplificateur externe.

Le projet s’appelle **Meshcore_Station_Meteo**. L’image firmware s’annonce `st_meteo_V3.0` (commande `ver`). Les sources fixent le nom du nœud à `St Met GMC1 gest. crise` (`kNodeName` dans `firmware/station/StationConfig.h`, et `ADVERT_NAME` dans `firmware/variant/platformio.ini`). Ce nom est réécrit à chaque démarrage, même si un autre nom est encore dans la mémoire de la carte. Le mot de passe d’administration compilé dans l’image est `meteo`. À changer dès la première console, avec la commande `password` suivie du nouveau mot de passe.

## Radio MeshCore

Les réglages sont ceux du profil France publié sur [meshcore.fr](https://www.meshcore.fr/) (EU/UK Narrow) :

| Réglage | Valeur | À quoi ça sert |
| --- | --- | --- |
| Fréquence | 869,618 MHz | Canal MeshCore France |
| Bande passante | 62,5 kHz | Largeur du signal, mode Narrow |
| Spreading factor | SF 8 | Compromis portée / durée d’émission |
| Coding rate | 8 | Chez RadioLib, ce chiffre est le taux 4/8 |
| Duty cycle | 10 % | Part du temps où la carte a le droit d’émettre |
| Sync word | `0x12` | Mot de synchro privé de MeshCore. Le site meshcore.fr ne le publie pas ; c’est celui du firmware |
| Chemin | `path.hash.mode 1` | Adresses de chemin sur 2 octets, comme les répéteurs du réseau |
| Annonce au boot | 60 s | Flood `fr-42` seulement. La console affiche `annonce flood fr-42 dans 60 s`. Pas d’annonce zero-hop à l’allumage |
| Annonce locale | `advert.interval`, 240 min sur la carte | Zero-hop périodique de MeshCore. `0` coupe cette minuterie. La commande `advert.zerohop` reste disponible |
| Annonce flood | `flood.advert.interval`, 12 h sur la carte | Flood périodique, portée `fr-42`. La commande `advert` en envoie un tout de suite |
| Annonce #meteo | 10 min après le boot, une fois l’horloge réelle connue | Advert flood limité à `fr-ara`, puis le texte « station allumée » sur le canal **#meteo**, flood `fr-ara` lui aussi. Les mesures restent sur #germacrisepublic / `fr-42` |
| CAD | coupé | Forcé à chaque démarrage. L’émission n’attend pas un canal libre |

Le facteur d’airtime correspondant au duty cycle de 10 % est 9 (`set dutycycle 10`). Un envoi attend si le budget local est trop court pour le `GRP_DATA`. Le répartiteur radio applique ensuite le temps d’air réel.

## Canal #germacrisepublic et région fr-42

Deux choses différentes circulent sur la même radio.

**Le canal** dit qui affiche la mesure. Il s’appelle **#germacrisepublic**, tout en minuscules, sans underscore. Ce nom ne change pas. C’est un canal **hashtag** MeshCore : le T-LoRa Pager calcule la clé dès que le nom commence par `#`, et il ne laisse pas la remplacer. La station utilise le même calcul.

Algorithme (protocole compagnon MeshCore, le vecteur `#test` donne `9cd8fcf22a47333b591d96a2b848b73f`) : SHA-256 du nom entier, dièse compris, puis les **16 premiers octets**. Pour `#germacrisepublic` :

- secret : `81f937fdec56c4005a9f78c05f723d05`
- hash d’air : `0x81` (premier octet du SHA-256 de ces 16 octets)

Les 16 octets de queue du tampon secret restent à zéro. Le MAC porte sur les 32 octets, l’AES sur les 16 de tête. Le canal Public d’usine du pager (`8b3387e9c5cdea6ac9e5edbaa115cd72`, hash `0x11`) est un autre salon. Seize octets à zéro donneraient le hash `0x37`, que cette station n’écoute plus.

**#meteo** est un second canal hashtag, uniquement pour l’annonce des 10 minutes. Ce n’est pas un canal privé : on saisit le nom, le compagnon calcule la clé. Le résultat de ce calcul est le secret `7ca4f9aad450fd2a87f308d7c4dd0b4d`, hash d’air `0x78`. Il ne se colle pas à la main. Sur le T-LoRa Pager : menu **type #**, puis `meteo`. Le flood de cette annonce est limité à **fr-ara** (clé de transport = début du SHA-256 de `#fr-ara`). Elle part une seule fois, quand l’horloge est au moins en 2026, pour que les compagnons ne jettent pas l’advert comme un rejeu de mai 2024.

### Canal sur le T-LoRa Pager

D’après le [guide T-Pager](https://files.liamcottle.net/MeshCore/Documentation/Ripple/T-Pager%20User%20Guide.pdf) (UI v10) :

1. Profil réseau, emplacement **Channel** libre (le Public du premier slot reste à part).
2. Appui long sur **ENTER**, **Enable**.
3. Menu **type #**, puis `germacrisepublic`. Le pager pose la clé hashtag.
4. Laisser cette clé. **ENTER** pour enregistrer.
5. **Regions** → **Add New** → `fr-42` si elle manque. Dans le salon, **Set Scope** → `fr-42`.

Un compagnon USB se règle avec le même nom et le secret hex ci-dessus. Après reflash, COM25 doit montrer `ecoute #germacrisepublic h81 fr-42 …`. Chaque flood du canal entendu s’affiche `RX data h81` ou `RX txt h81`.

**La région** dit jusqu’où le réseau accepte de relayer. Chaque mesure part **une fois**, en flood **`fr-42`** (Loire). `fr-42` est aussi la région du nœud, la région par défaut et la région « home ».

`fr-42` est un enfant de `fr`, elle-même sous `europe` et `eu`. Un répéteur qui ne connaît que `fr` ne relaie pas un flood étiqueté `fr-42`. Il faut lui charger ce nom, sinon les mesures planifiées s’arrêtent au premier saut.

La clé de transport de `fr-42` est le début du SHA-256 de `#fr-42`. Celle de `fr` est le début du SHA-256 de `#fr`. Le secret hashtag du canal est un autre calcul : il ne sert pas de clé de transport.

La station ne jette pas un flood entendu parce que son code de région diffère : `fr-42`, `fr` et sans étiquette de transport sont tous comptés. Ses mesures, le texte d’essai, le texte de démarrage et l’annonce de position GPS partent en flood `fr-42` seulement.

À chaque démarrage, la carte recolle la radio sur EU868 Narrow (869,618 MHz, 62,5 kHz, SF 8, CR 8, 22 dBm), coupe le CAD, coupe le relais, et réautorise le flood sur `fr`, `fr-42` et le joker. Le fichier de réglages survit à la copie UF2 : une image précédente y laisse souvent le coding rate 5, et la station ne démodule plus le pager. Le marqueur `/stmet.seed` ne sert qu’une fois, pour le duty cycle, les annonces et `set repeat off`. Un `set freq` ou un `set cad on` saisi ensuite est recouvert au prochain démarrage.

## Ce qui est envoyé

La station parle en **CayenneLPP**, le format de télémétrie MeshCore. Les chemins portent les mêmes grandeurs, y compris la rosée, le ressenti et les indices :

1. la télémétrie du capteur, lue sur demande après login (mot de passe `meteo`) ou poussée vers un abonné ;
2. une trame de groupe `GRP_DATA` (`0x06`), type de donnée `0xFF42` (plage de développement MeshCore), secret hashtag du canal, envoyée en flood **`fr-42`** seulement.

`0xFF42` se lit ainsi : un entier 16 bits petit-boutiste, un octet de longueur, puis les octets LPP. Un octet suit le LPP et n’est pas compté dans la longueur. Il vaut `1` : il n’y a plus de copie locale. Un décodeur qui s’arrête à l’octet de longueur ignore cette marque.

Le `GRP_DATA` part selon la cadence (section Cadence) ou sur la commande console `tx`, en flood `fr-42` seulement. La console affiche `TX … o x1`.

Un compagnon en mode texte n’affiche pas ce `GRP_DATA` : il arrive au logiciel branché sur un compagnon réglé sur le secret du canal (`0x1B`, type `0xFF42`, puis le LPP).

Deux textes lisibles (`GRP_TXT`) existent en plus :

- au démarrage, une fois, environ 5 secondes après le boot : `St Met GMC1 gest. crise: Station météo St Met GMC1 gest. crise allumée`, en flood `fr-42` seulement. La console affiche `TX demarrage N o` ;
- pendant la phase d’essai (voir Cadence), la même ligne de mesures que le binaire, en flood `fr-42` seulement. La console affiche `TX essai texte N o flood fr-42`.

Ce n’est pas un bulletin de prévision.

| Canal LPP | Contenu |
| --- | --- |
| 1 | Tension de la batterie. Position GPS seulement après un fix. La température de ce canal est celle du micro, pas l’air |
| 2 | Air en °C, humidité, pression en hPa, résistance du gaz en ohms, eCO2 estimé en ppm |
| 3 | Score IAQ de 0 à 500 |
| 4 | Indice gel / verglas, 0 à 100 |
| 5 | Indice feu météo, 0 à 100 |
| 6 | Indice fumée, 0 à 100 |
| 7 | Point de rosée en °C |
| 8 | Température ressentie en °C |

L’humidité tient sur un octet (valeur × 2), comme la bibliothèque CayenneLPP. Le gaz et l’IAQ sont des entiers bruts (type 100, échelle × 1) : des ohms, ou un score, pas une valeur divisée par 100.

L’eCO2 n’est pas un capteur de CO2. C’est une estimation : `400 + IAQ × 4`, après trois lectures de chauffe écartées. L’IAQ vient de la résistance du gaz et de l’humidité, sans BSEC.

## Cadence

La carte relit le capteur toutes les minutes. Elle retient un échantillon toutes les 5 minutes environ : c’est lui qui nourrit l’IAQ et la décision d’envoi. Elle n’émet pas à chaque échantillon. Elle compare la mesure au **dernier envoi**, puis choisit un délai. L’ordre est fixe : un choc passe devant une valeur hors seuils, qui passe devant le rythme calme.

| Situation | Délai avant le prochain envoi |
| --- | --- |
| Choc : la température bouge d’au moins 3 °C, l’humidité de 15 points, la pression de 5 hPa, le gaz de 30 % par rapport à lui-même, l’IAQ de 50, l’eCO2 de 200 ppm, ou un indice de 25 points | 5 minutes |
| Hors plage : une grandeur présente est en dehors de son intervalle `[low, high]` | 1 heure |
| Calme, horloge valable | Prochain créneau **06:00**, **12:00** ou **18:00**, heure de Paris. Au moins 60 secondes |
| Horloge pas encore réglée (avant le fix GPS) | 6 heures |

Le premier échantillon utilisable part tout de suite. Les seuils d’usine reprennent les bandes de la station Gaulix pour la température, l’humidité, la pression, le gaz, l’IAQ et l’eCO2. Les indices gel, feu et fumée passent en « hors plage » au-dessus de 40. On les modifie à la console avec `bands`, et ils sont gardés dans le fichier `/stmet.bands`.

L’image `st_meteo_V3.0` actuellement compilée définit `STATION_TEST_TX`. Tant que ce drapeau est là, le tableau ci-dessus ne choisit plus le délai : chaque mode (choc, hors plage, calme) émet toutes les **30 minutes** (texte et données, 1800 s), en flood `fr-42` seulement. Le capteur est relu toutes les 60 secondes (`SENSOR_READ_INTERVAL_SECS`). Le libellé de mode reste visible dans la console (`TX essai choc`, `TX essai hors-plage`, `TX essai normal`). Retirer `STATION_TEST_TX` de `firmware/variant/platformio.ini` et recompiler rend les créneaux 06:00 / 12:00 / 18:00. Chaque envoi d’essai compte une trame binaire et, si le duty cycle le permet, une trame texte.

La carte ne dort pas entre deux envois. Le capteur MeshCore doit pouvoir répondre. La cadence ne limite que la radio.

## Indices

Ces chiffres sont calculés à partir de la mesure du moment. Ce sont des aides à la lecture, pas une prévision, pas un indice forêt météo officiel, pas un avis de verglas sur la route.

**Point de rosée.** Formule de Magnus–Tetens (`a = 17,62`, `b = 243,12`) à partir de la température et de l’humidité. Par exemple, 15 °C et 55 % d’humidité donnent une rosée d’environ 6 °C.

**Gel / verglas.** Un score de 0 à 100. Il monte quand l’air est froid et proche de la saturation (gel), ou très humide tout près de 0 °C (verglas). Repères : −1 °C et 95 % → environ 77 ; 0 °C et 100 % → 100 ; 15 °C et 55 % → 0.

**Feu météo.** Indice d’Ångström allégé : `humidité / 20 + (27 − température) / 10`. On le ramène entre 0 et 100. Il monte quand l’air est chaud et sec. À 15 °C et 55 %, il vaut 2. Il ne remplace pas l’IFM de Météo-France : il n’y a ni vent, ni pluie des jours précédents.

**Fumée.** Elle suit l’IAQ déjà élevé (0 à IAQ 100, 100 à IAQ 300). Elle dit qu’il y a déjà des composés dans l’air. Elle ne dit pas qu’un feu va partir.

**Ressenti.** Sous 27 °C, formule de Steadman sans vent : `T + 0,33·e − 4`, avec `e = HR/100 · 6,105 · exp(17,27·T / (237,7+T))` en hPa. À partir de 27 °C, indice de chaleur NWS (Rothfusz), ramené en °C. À 15 °C et 55 %, il vaut environ 14,1 °C. Ce n’est pas une prévision.

## Versions

Trois numéros, trois fichiers. Aucun n’est recopié ailleurs dans le code.

| Logiciel | Fichier | Numéro actuel | Règle |
| --- | --- | --- | --- |
| Firmware | `firmware/station/StationConfig.h`, champ `kFirmwareVersion` | `st_meteo_V3.0` | Chaîne de la commande `ver`, et nom du fichier `firmware/releases/<version>.uf2`. La même chaîne est dans `firmware/variant/platformio.ini` (`FIRMWARE_VERSION`). `FIRMWARE_BUILD_DATE` change quand une image est publiée. Après `build.sh`, l’empreinte SHA-256 de ce README suit le nouveau fichier |
| MC-Conf_MTO | `station-reglages/pubspec.yaml`, ligne `version` | `1.1.0+2` | Le nombre avant `+` s’affiche sous le titre. Le nombre après `+` est le `versionCode` Android : il augmente, il ne redescend pas. L’écran lit le paquet installé |
| Meteo-MC | `meshcore-open/pubspec.yaml`, ligne `version` | `99.0.5+31` | Numéro de l’appli de courbes. Ce n’est pas la version de la station |

## Téléchargement

Les fichiers prêts à installer sont sur la release [st_meteo_V3.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.0).

| Fichier | Rôle |
| --- | --- |
| `st_meteo_V3.0.uf2` | Image du L1 Pro. La même copie est dans `firmware/releases/` |
| `MC-Conf_MTO-1.1.0.apk` | Réglages Bluetooth. Identifiant `com.meshcore.station_reglages`. Le code est dans `station-reglages/` |
| `Meteo-MC-99.0.5.apk` | Courbes. Identifiant `com.meshcore.meshcore_meteo` |

Les APK ne sont pas versionnés dans le dépôt : Meteo-MC dépasse la taille de fichier acceptée par Git. On les joint à la release.

## Compiler

Il faut Git et [PlatformIO](https://platformio.org/) (`pio` dans le terminal). Depuis la racine du dépôt :

```bash
./scripts/test.sh
./scripts/build.sh
```

`test.sh` vérifie sur le PC la cadence, l’IAQ, les indices et l’encodage LPP. Rien n’est flashé.

`build.sh` récupère MeshCore au commit `81dbae592ffad40b4212bc0b37e82b38da08f4bc` (v1.18.0, exemple `simple_sensor`), prépare la variante `WioTrackerL1_meteo` et lance :

```bash
pio run -e WioTrackerL1_meteo
```

L’image à copier sur la carte est `firmware/releases/st_meteo_V3.0.uf2`, produite par `./scripts/build.sh` (le nom du fichier vient de `kFirmwareVersion`). Image du 28 nov 2026, nom `St Met GMC1 gest. crise`, mesures toutes les 30 minutes en flood `fr-42` seulement, chasse GPS 20 min, Bluetooth compagnon 10 min (`MeshCore-Station`, code `123456`), annonce `#meteo` en flood `fr-ara` à 10 min : SHA-256 `b1683b8e93704eb4588fff69d2b3fda17c0fa9ffe60da089271345a7898c39f7`, 723 968 octets, Flash 361 868 octets sur 811 008 (44,6 %), RAM 36 712 octets sur 235 520 (15,6 %). Après chaque nouvelle compilation, relever l’empreinte avec `sha256sum firmware/releases/st_meteo_V3.0.uf2` et mettre cette empreinte à jour.

Les images `Meshcore_Station_Meteo-0.0.1.uf2` et `Meshcore_Station_Meteo-0.0.2.uf2` ne correspondent plus au code. Une carte qui écoute encore le hash `0x37` doit aussi être reflashée. Le battement attendu est `ecoute #germacrisepublic h81`. Au boot, la console ajoute `mesures : flood fr-42`. Avec `STATION_TEST_TX`, elle ajoute `essai radio toutes les 1800 s`.

`build.sh` compile le `.hex`, le convertit en UF2 (famille nRF52840 `0xADA52840`, comme le `build.sh` de MeshCore) et régénère ce fichier. Avant `pio`, il copie `firmware/variant/fix_wire_timeout.py` : le script borne à 25 ms les attentes du maître I2C nRF52 (TWIM), pour qu’un Grove muet ne bloque plus `setup()`. Le fichier intermédiaire `build/MeshCore/.pio/build/WioTrackerL1_meteo/firmware.uf2` n’est pas versionné. L’image embarque la chaîne `st_meteo_V3.0`.

Les dossiers `firmware/` et `scripts/` arrivent avec le firmware. Tant qu’ils ne sont pas sur `main`, ils sont dans la [pull request firmware](https://github.com/F4EED/Meshcore_Station_Meteo/pull/1), branche `cursor/station-meteo-firmware-c913`.

## Flasher

1. Prendre `firmware/releases/st_meteo_V3.0.uf2` (à générer avec `./scripts/build.sh`).
2. Brancher le L1 Pro en USB.
3. **Deux appuis rapides** sur le bouton reset. Un volume UF2 apparaît (le chargeur de boot de la carte).
4. Copier `st_meteo_V3.0.uf2` sur ce volume. La carte redémarre toute seule à la fin de la copie.
5. Ouvrir la console USB CDC. Sur le L1 Pro, c’est l’interface `VID_2886` / `PID_1667`, interface `MI_00` (COM25 sur le poste GMC-Poste-maitre). `Serial.begin(115200)` est l’appel du firmware : sur ce CDC, le débit demandé est ignoré, le port répond dès que l’application tourne. Les commandes se terminent par un retour chariot (`\r`). Il n’y a pas d’autre commande de journal.

La boucle écrit toutes les 10 s : `ecoute #germacrisepublic h81 fr-42 rx=… cr=8 cad=off`. Si le port est ouvert pendant le démarrage, on voit aussi `Meshcore_Station_Meteo`, `st_meteo_V3.0`, `mesures : flood fr-42`, `radio 869.618 bw 62.5 sf 8 cr 8`, `canal #germacrisepublic h81 cle 81F937FDEC56C4005A9F78C05F723D05`, `annonce flood fr-42 dans 60 s`, `RX armee`, puis `capteurs prets`. Un port ouvert après le boot reste vide jusqu’à la ligne `ecoute` suivante. L’horloge nRF repart au 15 mai 2024 à chaque flash, tant que le GPS n’a pas fixé l’heure. Une annonce porte l’heure de sa création, et un compagnon qui connaît déjà le nœud jette une annonce plus ancienne. Après chaque copie UF2, dès que COM25 répond, envoyer `time` avec l’unix UTC du PC, puis `advert.zerohop` et `advert`. L’annonce `#meteo` / `fr-ara` attend cette horloge réelle et part ensuite au bout de 10 minutes de fonctionnement.

`RX data h81` : GRP_DATA du canal hashtag. `RX txt h81` : GRP_TXT du canal hashtag. `RX txt h37` : ancien secret à zéro, que cette image n’ouvre plus. `RX txt h11` : canal Public d’usine du pager. `ouvert` : flood sans code de transport.

Un seul appui sur reset relance l’application. Deux appuis rapides, ou un contact à 1 200 bauds, ouvrent le chargeur UF2 (volume « TRACKER L1 »). La ligne DTR ne réinitialise pas le nRF52. Zéro octet après un retour chariot, y compris sur `help`, veut dire que `loop()` ne tourne pas.

Commandes utiles, en plus du CLI MeshCore habituel :

| Commande | Effet |
| --- | --- |
| `meteo` | Affiche la dernière mesure |
| `bands` | Affiche les seuils |
| `bands temp 15 -10 40 -20 0 35 45` | Remplace une bande (sept nombres : moyenne, low, high, veryLow, warnLow, warnHigh, veryHigh). Les bornes doivent être rangées : veryLow ≤ low ≤ warnLow ≤ warnHigh ≤ high ≤ veryHigh, avec low < high. Sinon la commande répond `Err …` et la bande ne change pas. La bande est enregistrée dans `/stmet.bands` |
| `gps` | État du GPS : recherche en cours (secondes écoulées, satellites), ou dernier fix (position, altitude, heure UTC) |
| `tx` | Force un flood `fr-42`, sous réserve du duty cycle |
| `password` suivi du nouveau mot | Remplace `meteo` |

Noms de bandes : `temp`, `humidity`, `pressure`, `gas`, `iaq`, `co2`, `frost`, `fire`, `smoke`.

**Pression et altitude.** Le BME688 mesure la pression à l’altitude de la station, sans la ramener au niveau de la mer. La bande d’usine (980 à 1040 hPa) suppose le niveau de la mer : au-delà de 300 m d’altitude environ, la station est « hors plage » en permanence. Sans `STATION_TEST_TX`, elle émet alors toutes les heures. Avec `STATION_TEST_TX`, le délai reste 30 minutes et la console indique quand même `hors-plage`. Il faut décaler la bande de pression de l’écart avec 1013 hPa. Exemple pour une pression habituelle autour de 930 hPa : `bands pressure 930 897 957 877 907 947 967`. Un reflashage UF2 efface le fichier des bandes. Pour que la bande de pression survive, `platformio.ini` la fixe à la compilation (`STATION_PRESSURE_BAND`, sept nombres dans l’ordre de la commande) : elle devient la bande de départ, et la commande `bands` peut toujours la remplacer. Pour une autre altitude, modifier cette valeur et recompiler.

Avant de conclure que la station est en service : antenne en place, BME688 vu sur le Grove, première ligne `meteo` cohérente, mot de passe changé, pager sur **#germacrisepublic** avec la clé hashtag laissée en place et le scope `fr-42`. Taper `tx` : COM25 doit afficher `TX …`, et un compagnon réglé sur le secret `81f937fdec56c4005a9f78c05f723d05` doit montrer le LPP `0xFF42`.

<!-- appli-web -->

## Appli web

Le client web de la station est le dossier `web/` de ce dépôt, version **0.0.1**. Les scripts sont détaillés dans [web/README.md](web/README.md). Le dialogue entre le navigateur et la carte est décrit dans [docs/lien-local.md](docs/lien-local.md).

L’interface est en français. Cette page est servie par le PC. Les courbes nomades sont dans la section suivante : l’historique reste dans le téléphone.

| Page | Rôle |
| --- | --- |
| Météo | Mesures de la station reçues par le compagnon : température, humidité, pression, gaz, IAQ, eCO2, batterie, point de rosée, ressenti, indices gel/verglas et incendie |
| Connexions | USB, Bluetooth, HTTP, ou une démonstration sans radio. Le port USB proposé inclut le compagnon Espressif `0x303A` / PID `0x1001`, pas seulement Seeed `0x2886`. Sur un compagnon, la page n’affiche pas la télémétrie locale du dongle |
| Réglages | Nom du canal hashtag, secret dérivé du nom, région par défaut, onglet Configuration pour les bandes et les indices |

Réglage d’usine du canal dans l’appli : **#germacrisepublic**, secret hashtag `81f937fdec56c4005a9f78c05f723d05`, hash `0x81`, région **fr-42**. Le champ clé du client web, s’il reste vide, envoie encore seize octets à zéro : il faut y mettre ce secret pour déchiffrer les mesures. Le nom ne change pas.

```bash
cd web
npm install
npm test
npm run dev
```

Ouvrir http://127.0.0.1:5173 dans Chrome. L’USB et le Bluetooth demandent une page en contexte sécurisé. Sans carte : page Connexions, bouton « Démonstration ». Pour l’essai HTTP, lancer `npm run mock` dans un second terminal, puis ouvrir `http://127.0.0.1:5174`.

<!-- /appli-web -->

## Courbes sur le téléphone

Le dossier `meshcore-open` est une copie de [meshcore-open](https://github.com/zjs81/meshcore-open), Flutter **3.47.9**. L’icône Android est le soleil, le nuage et le thermomètre dans la bulle du réseau (`assets/icons/meteo-icon.png`). Elle s’appelle **Meteo-MC**. L’identifiant installé est `com.meshcore.meshcore_meteo`, à côté de MeshCore Open officiel (`com.meshcore.meshcore_open`) : les signatures diffèrent, donc l’une ne remplace pas l’autre. L’appli se connecte au compagnon (M9, T-Deck, T-LoRa Pager) en Bluetooth, USB ou Wi-Fi. **Réglages → Station météo** enregistre les bulletins `0xFF42`. Dans l’onglet des contacts, le bouton **Capteurs** ne montre que les capteurs. Chaque ligne est teintée et marquée **Capteur**. Un appui ouvre ses courbes : température, humidité, pression, rosée, ressenti, gaz, eCO2, IAQ, gel, feu, fumée et batterie. Le dernier relevé tient sur une ligne. L’icône de partage exporte ces valeurs en CSV ou en JSON. Un appui long garde le menu, avec **Courbes de suivi**. Le mot de passe de la station n’est pas demandé. Le détail est dans [meshcore-open/documentation/station-meteo.md](meshcore-open/documentation/station-meteo.md).

**MC-Conf_MTO** (`station-reglages`, identifiant `com.meshcore.station_reglages`, version `1.1.0+2`) est une seconde appli. Elle ne touche pas aux courbes. Le numéro est sous le titre. Une recherche liste les annonces vues. Une fois reliée, l’écran ne garde que cette station (nom Bluetooth et adresse) et la réponse de `ver`. Elle lit les valeurs actuelles, peut prendre la position GPS du téléphone, garder une copie des réglages sur le téléphone et la rappeler. Déconnecter ferme le lien GATT pour rendre la carte visible à nouveau. Le détail est dans [station-reglages/README.md](station-reglages/README.md).

Meteo-MC, ses courbes, et MC-Conf_MTO reliée à la station :

<p>
<img src="docs/ecrans/meteo-mc.png" alt="Meteo-MC : la station dans les contacts" width="240">
<img src="docs/ecrans/meteo-mc-courbes.png" alt="Meteo-MC : courbes de température et d’humidité" width="240">
<img src="docs/ecrans/mc-conf.png" alt="MC-Conf_MTO reliée à la station" width="240">
</p>

```bash
cd meshcore-open
flutter pub get
flutter build apk --release
```

JDK 21 (`flutter config --jdk-dir`) : Gradle 8.14 de ce projet refuse Java 25. Le SDK Android utilisé ici est `C:\Android\Sdk`.
