# Historique des versions

Reconstitué à partir de l’historique Git de `main` et des releases GitHub. Dates en heure de Paris.

## MC-Conf_MTO 1.2.0+4 et MC-Conf E290 1.0.0+1 — 29 novembre 2026

Préparées sur GMC-Poste-maitre par l’agent Cursor « Firmware Heltec E290 » (checkout `C:\Apps\Meshcore_Station_Meteo_3`, non commité), puis rejouées sur `main`. APK construits sous Windows (`flutter build apk --release`), signés avec la clé debug du poste (la même que MC-Conf_MTO 1.1.0 et 1.1.1).

Les deux applis ont été **testées sur téléphone** le 29 novembre 2026 entre 20:10 et 20:30 (heure de Paris), sur le Core X4 de F4EED (Android 10) : installation (`adb install -r`), lancement sans plantage (logcat propre), liaison avec la station L1 Pro (`st_meteo_V3.1`) et avec le compagnon E290 (`e290_meteo_V0.0.1`). Les deux releases GitHub sont passées de pré-release à release normale ; `st_meteo_V3.1` reste Latest.

**MC-Conf_MTO 1.2.0+4** — release [MC-Conf_MTO-1.2.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.2.0).

- `MC-Conf_MTO-1.2.0.apk` : 50 761 649 octets, SHA-256 `8dcd2c4d8e5b6d1d376a4c10d15dc0a56a3da38e7e28d71b859c0079892af241`, versionCode 4.
- À la connexion, envoie `affiche`. Si l’appareil répond `large` ou `complet` (compagnon E290), seule la section **Écran** (Grand / Complet) s’affiche, avec `ver`. Avec la station, rien ne change.
- Préparée en `1.2.0+3` ; passée à `+4` car le versionCode 3 est pris par la 1.1.1 publiée.
- Le test `test/widget_test.dart` (modèle Flutter « compteur », qui cherche `MyApp`) échoue déjà depuis la 1.1.0 ; non corrigé ici.
- Essai : avec la station, lecture de `ver`, du nom, de la position et du GPS, horloge réglée depuis le téléphone (vérifiée sur la console USB), déconnexion propre, pas de section Écran. Avec l’E290 : « Compagnon relié. L’écran se règle ici. » et la section Écran seule. Une seule appli tient la liaison à la fois : si Meteo-MC est relié à l’E290, MC-Conf_MTO affiche « Une liaison déjà ouverte la masque ».

**MC-Conf E290 1.0.0+1** — release [e290-reglages-1.0.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290-reglages-1.0.0).

- `MC-Conf_E290-1.0.0.apk` : 50 745 297 octets, SHA-256 `1059f9c3301a020cb927c4014b7b9f34d286819d367b09174b1404b45ee1057a`, identifiant `com.meshcore.e290_reglages`, versionCode 1.
- Réglages du compagnon e-ink : écran simple (`affiche large`, choix de départ) ou complet (`affiche complet`), horloge, identité, radio, annonces, copies sur le téléphone. Code dans `e290-reglages/`.
- `flutter test` : 2 tests passés. Une version identique a été installée sur le téléphone le 29 novembre vers 13:30 ; la liaison échouait alors côté firmware (« Unknown command »), corrigé dans le firmware flashé à 14:02.
- Essai du soir : « Compagnon relié. », `ver` → `e290_meteo_V0.0.1 (Build: 29 Nov 2026)`, horloge lue, bascule Simple → Complet → Simple acceptée.

## Firmware `st_meteo_V3.1` — 29 novembre 2026

Tag [st_meteo_V3.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.1).

- Image `firmware/releases/st_meteo_V3.1.uf2`, 723 968 octets, SHA-256 `380891c31d7a9528ca023ea26a5e0f1a8035cae14e0f01caaf294785e90eca53`, `FIRMWARE_BUILD_DATE` `29 Nov 2026`. Compilée sous Windows sur GMC-Poste-maitre (PlatformIO 6.1.19), mêmes étapes que `./scripts/build.sh`, comme les images V3.0.
- **Testée sur le L1 Pro** le 29 novembre 2026 à 20:02 (heure de Paris), console COM25 : `ver` → `st_meteo_V3.1 (Build: 29 Nov 2026)`, `get radio` → `869.6179809,62.5,8,8`, battement `ecoute #germacrisepublic h81 fr-42 … cr=8 cad=off` toutes les 10 s, `tx` → `TX essai texte 99 o flood fr-42` et `TX essai hors-plage 67 o x1`. La release GitHub est passée de pré-release à release normale (Latest).
- Une première image compilée sous Linux (PlatformIO 6.2.0, SHA-256 `754265f4a8295ab0a973ac584b6f361e74b77a9308612e1d769caffdb2d45d78`, même taille, commit `704f1cc`) a été remplacée par l’image Windows. Les deux diffèrent sur 1 500 octets (52 blocs UF2), écarts attendus entre chaînes de compilation ; même source, mêmes chaînes de version.
- Aucun changement de comportement radio ou de mesure par rapport à `st_meteo_V3.0`.
- Retrait de `MyMesh::captureSample()`, qui n'était appelée nulle part.
- Commentaire de `kStmetDataType` corrigé : la station envoie aussi des `GRP_TXT` (démarrage, `#meteo`, ligne d'essai).
- Mode essai (`STATION_TEST_TX=1`, 30 min) et `lockRadio()` inchangés, par choix.

## Compagnon `e290_meteo_V0.0.1` — 29 novembre 2026

Release [e290_meteo_V0.0.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290_meteo_V0.0.1), passée de pré-release à release normale le 29 novembre 2026 après l’essai du soir sur la carte (`st_meteo_V3.1` reste Latest). Détail : [docs/compagnon-e290.md](docs/compagnon-e290.md).

- Premier versionnement du compagnon Bluetooth e-ink pour la Heltec Vision Master E290, développé sur GMC-Poste-maitre par l’agent Cursor « Firmware Heltec E290 » (checkout `C:\Apps\Meshcore_Station_Meteo_3`, jamais commité jusqu’ici) : `firmware/companion/`, `firmware/patches/companion-meteo.patch`, `scripts/build-companion.sh`, `test/test_companion.cpp`.
- Radio de la station verrouillée au démarrage, canal `#germacrisepublic` inscrit s’il manque, Bluetooth 10 min (`123456`), aucune émission MeshCore, écran simple (T, HR, P, rosée, ressenti avec flèches) ou complet (courbe 12 h).
- Images compilées sous Windows depuis `main` (PlatformIO 6.1.19, MeshCore `81dbae59`) : `e290_meteo_V0.0.1-complet.bin` (0x0), 1 342 624 octets, SHA-256 `7676848f7112ed01b993dfb7746f4f551c4f1b21b4c8e9e676ae2bd21219ed12` ; `e290_meteo_V0.0.1.bin` (0x10000), 1 277 088 octets, SHA-256 `bc11cc4482685ad1bd9c1cc92e2cd26e46ba461ad242a92642eb1d4c2c4b02b2`.
- `build-companion.sh` produit maintenant aussi l’image complète (`esptool merge_bin`) et copie les deux images dans `firmware/releases/`.
- L’image flashée sur la carte le 29 novembre à 14:02 vient des mêmes sources ; elle ne diffère que par l’heure de compilation et les empreintes embarquées.
- L’appli MC-Conf E290 est versionnée à part (voir ci-dessus).
- Essai du soir sur la carte (image de 14:02), avec le téléphone : MC-Conf E290 1.0.0 vers 20:23 (liaison, `ver` → `e290_meteo_V0.0.1 (Build: 29 Nov 2026)`, horloge, bascule Simple / Complet) et MC-Conf_MTO 1.2.0 vers 20:28 (section Écran). Le carnet `/meteo.book` lu sur la carte suivait bien `St Met GMC1 gest. crise`.
- À savoir : le toucher USB à 1200 bauds met le bit `FORCE_DOWNLOAD_BOOT` (`RTC_CNTL_OPTION1`, `0x6000812C`). Ce bit ne s’efface pas toujours, et la carte reste ou retombe en mode téléchargement ROM. Retour au firmware : `esptool.py --chip esp32s3 --port COMx --before no_reset --after hard_reset --no-stub write_mem 0x6000812C 0 0x1`.

## MC-Conf_MTO 1.1.1+3 — 29 novembre 2026

Tag [MC-Conf_MTO-1.1.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.1.1).

- Numéro monté dans `pubspec.yaml` (`1.1.1+3`). Pas de changement de code Dart.
- APK `MC-Conf_MTO-1.1.1.apk` publié sur la release [MC-Conf_MTO-1.1.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.1.1) : 50 745 265 octets, SHA-256 `5e55fc55c33c541d7118d1bbf68d5481894f1a5a83a3baceee0338776f216f8e`. Construit sous Windows sur GMC-Poste-maitre (`flutter build apk --release`), identifiant `com.meshcore.station_reglages`, versionCode 3. Signé avec la clé debug du poste, la même que la 1.1.0 : la mise à jour s’installe par-dessus.

## Documentation — 29 novembre 2026

- README réécrit à partir du code de `main` ; ajout de `docs/firmware.md`, `docs/flash-l1-pro.md`, `docs/compagnon-canal.md`, `docs/indices.md` et de ce changelog.
- `station-reglages/README.md` aligné sur le code (MC-Conf_MTO 1.1.0+2).
- Mode essai (`STATION_TEST_TX`, 30 min) et radio réimposée au démarrage (`lockRadio()`) documentés comme choix voulus.

## Firmware `st_meteo_V3.0` et MC-Conf_MTO 1.1.0+2 — 28 novembre 2026

Commit `3d6e82e`, release [st_meteo_V3.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.0). Fusion des PR [#1](https://github.com/F4EED/Meshcore_Station_Meteo/pull/1) (firmware) et [#2](https://github.com/F4EED/Meshcore_Station_Meteo/pull/2) dans `main`.

- Image `firmware/releases/st_meteo_V3.0.uf2`, 723 968 octets, SHA-256 `b1683b8e93704eb4588fff69d2b3fda17c0fa9ffe60da089271345a7898c39f7`, `FIRMWARE_BUILD_DATE` `28 Nov 2026`.
- Nom du nœud `St Met GMC1 gest. crise`, réimposé à chaque démarrage.
- Plus de réponse à une demande radio : la station émet seulement selon sa cadence ou sur `tx`, en flood `fr-42`.
- Le `GRP_DATA` `0xFF42` porte un octet `1` après le LPP, hors longueur.
- Mode essai compilé (`STATION_TEST_TX`, 1 800 s) : binaire et ligne de texte toutes les 30 min.
- Texte de démarrage `Station météo … allumée` sur `#germacrisepublic`, et annonce une fois à 10 min sur le canal hashtag `#meteo`, flood `fr-ara`.
- Chasse GPS de 20 min en tâche de fond (au lieu de 8 min) ; horloge réglée au fix ; position gardée sauf déplacement de plus de 100 m ; advert flood `fr-42` avec la position.
- Bluetooth compagnon `MeshCore-Station` (code `123456`) pendant 10 min après l’allumage, avec un sous-ensemble du protocole compagnon et le CLI en `0x42`.
- Neuf bandes, dont `smoke` ; contrôle de l’ordre des seuils dans `bands` ; bande de pression compilée `STATION_PRESSURE_BAND` (930 hPa).
- Appli Android **MC-Conf_MTO** 1.1.0+2 ajoutée au dépôt (`station-reglages/`).
- README : captures d’écran de Meteo-MC et MC-Conf_MTO (commit `4035597`).

## Firmware `Meshcore_Station_Meteo-0.0.1` — 2 au 4 novembre 2026

PR [#1](https://github.com/F4EED/Meshcore_Station_Meteo/pull/1). Image `firmware/releases/Meshcore_Station_Meteo-0.0.1.uf2` (703 488 octets, SHA-256 `3625698f6fc7303392c9c9ef04f362e7dfaf8924a3af28f6c7fb41dd1777b56f`), gardée pour l’historique ; elle ne correspond plus au code.

- Cœur de la station : bandes STMET, cadence choc / hors plage / créneaux, IAQ sans BSEC, encodage LPP, indices.
- Branchement sur `SensorMesh` de MeshCore v1.18.0 et build L1 Pro.
- Radio EU868 Narrow et CAD coupé réimposés à chaque démarrage (correctif d’écoute après flash UF2).
- Canal hashtag `#germacrisepublic`, secret `81f937fdec56c4005a9f78c05f723d05`, hash `0x81` (les premières images utilisaient une clé à zéros, hash `0x37`, et l’ancien nom `#germacrise_publique`).
- Nom du nœud `F4EED-Meteo`.
