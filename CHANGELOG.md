# Historique des versions

Reconstitué à partir de l’historique Git de `main` et des releases GitHub. Dates en heure de Paris.

## Firmware `st_meteo_V3.1` — 29 novembre 2026

Tag [st_meteo_V3.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.1).

- Image `firmware/releases/st_meteo_V3.1.uf2`, 723 968 octets, SHA-256 `380891c31d7a9528ca023ea26a5e0f1a8035cae14e0f01caaf294785e90eca53`, `FIRMWARE_BUILD_DATE` `29 Nov 2026`. Compilée sous Windows sur GMC-Poste-maitre (PlatformIO 6.1.19), mêmes étapes que `./scripts/build.sh`, comme les images V3.0.
- **Non testée sur carte** : la release GitHub est une pré-release tant que `ver`, `get radio` et le battement n’ont pas été vérifiés sur le L1 Pro.
- Une première image compilée sous Linux (PlatformIO 6.2.0, SHA-256 `754265f4a8295ab0a973ac584b6f361e74b77a9308612e1d769caffdb2d45d78`, même taille, commit `704f1cc`) a été remplacée par l’image Windows. Les deux diffèrent sur 1 500 octets (52 blocs UF2), écarts attendus entre chaînes de compilation ; même source, mêmes chaînes de version.
- Aucun changement de comportement radio ou de mesure par rapport à `st_meteo_V3.0`.
- Retrait de `MyMesh::captureSample()`, qui n'était appelée nulle part.
- Commentaire de `kStmetDataType` corrigé : la station envoie aussi des `GRP_TXT` (démarrage, `#meteo`, ligne d'essai).
- Mode essai (`STATION_TEST_TX=1`, 30 min) et `lockRadio()` inchangés, par choix.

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
