# Historique des versions

Reconstitué à partir de l’historique Git de `main` et des releases GitHub. Dates en heure de Paris.

## Documentation — 29 novembre 2026

- README réécrit à partir du code de `main` ; ajout de `docs/firmware.md`, `docs/flash-l1-pro.md`, `docs/compagnon-canal.md`, `docs/indices.md` et de ce changelog.
- `docs/lien-local.md`, `web/README.md` et `station-reglages/README.md` alignés sur le code : plus de `mto_now`, texte signé `St Met GMC1 gest. crise`, commandes `0x70`–`0x72` absentes du firmware, clé à seize zéros quand le champ clé du client web est vide.

## Firmware `st_meteo_V3.0` et MC-Conf_MTO 1.1.0+2 — 28 novembre 2026

Commit `3d6e82e`, release [st_meteo_V3.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.0). Fusion des PR [#1](https://github.com/F4EED/Meshcore_Station_Meteo/pull/1) (firmware) et [#2](https://github.com/F4EED/Meshcore_Station_Meteo/pull/2) (client web) dans `main`.

- Image `firmware/releases/st_meteo_V3.0.uf2`, 723 968 octets, SHA-256 `b1683b8e93704eb4588fff69d2b3fda17c0fa9ffe60da089271345a7898c39f7`, `FIRMWARE_BUILD_DATE` `28 Nov 2026`.
- Nom du nœud `St Met GMC1 gest. crise`, réimposé à chaque démarrage.
- Plus de réponse à `mto_now` (ni la seconde copie sur `fr` ou sans étiquette qui l’accompagnait) : la station émet seulement selon sa cadence ou sur `tx`, en flood `fr-42`.
- Le `GRP_DATA` `0xFF42` porte un octet `1` après le LPP, hors longueur.
- Mode essai compilé (`STATION_TEST_TX`, 1 800 s) : binaire et ligne de texte toutes les 30 min.
- Texte de démarrage `Station météo … allumée` sur `#germacrisepublic`, et annonce une fois à 10 min sur le canal hashtag `#meteo`, flood `fr-ara`.
- Chasse GPS de 20 min en tâche de fond (au lieu de 8 min) ; horloge réglée au fix ; position gardée sauf déplacement de plus de 100 m ; advert flood `fr-42` avec la position.
- Bluetooth compagnon `MeshCore-Station` (code `123456`) pendant 10 min après l’allumage, avec un sous-ensemble du protocole compagnon et le CLI en `0x42`.
- Neuf bandes, dont `smoke` ; contrôle de l’ordre des seuils dans `bands` ; bande de pression compilée `STATION_PRESSURE_BAND` (930 hPa).
- Appli Android **MC-Conf_MTO** 1.1.0+2 ajoutée au dépôt (`station-reglages/`).
- README : captures d’écran de Meteo-MC et MC-Conf_MTO (commit `4035597`).

## Client web 0.0.1 — 2 au 4 novembre 2026

PR [#2](https://github.com/F4EED/Meshcore_Station_Meteo/pull/2), fusionnée le 28 novembre 2026.

- Pages Météo, Connexions (USB, Bluetooth, HTTP, démonstration) et Réglages (canal, région, bandes).
- Sélecteur USB ouvert au compagnon Espressif `303A:1001`.
- Décodage du `GRP_DATA` `0xFF42` et de la ligne de texte reçus par un compagnon ; humidité, gaz, IAQ, eCO2 et batterie lus séparément.
- Pas de télémétrie locale `0x27` sur un compagnon.

## Firmware `Meshcore_Station_Meteo-0.0.1` — 2 au 4 novembre 2026

PR [#1](https://github.com/F4EED/Meshcore_Station_Meteo/pull/1). Image `firmware/releases/Meshcore_Station_Meteo-0.0.1.uf2` (703 488 octets, SHA-256 `3625698f6fc7303392c9c9ef04f362e7dfaf8924a3af28f6c7fb41dd1777b56f`), gardée pour l’historique ; elle ne correspond plus au code.

- Cœur de la station : bandes STMET, cadence choc / hors plage / créneaux, IAQ sans BSEC, encodage LPP, indices.
- Branchement sur `SensorMesh` de MeshCore v1.18.0 et build L1 Pro.
- Réponse à la commande texte `mto_now` (retirée en `st_meteo_V3.0`).
- Radio EU868 Narrow et CAD coupé réimposés à chaque démarrage (correctif d’écoute après flash UF2).
- Canal hashtag `#germacrisepublic`, secret `81f937fdec56c4005a9f78c05f723d05`, hash `0x81` (les premières images utilisaient une clé à zéros, hash `0x37`, et l’ancien nom `#germacrise_publique`).
- Nom du nœud `F4EED-Meteo`.
