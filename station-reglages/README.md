# MC-Conf_MTO

Réglages de la station météo MeshCore, par Bluetooth. Appli Flutter pour Android, identifiant `com.meshcore.station_reglages`. Elle parle directement à la **station** (pas à un compagnon). Elle ne remplace pas **Meteo-MC** : les courbes restent dans cette autre appli, branchée sur un compagnon.

APK prêts à installer : `MC-Conf_MTO-1.2.0.apk` sur la release [MC-Conf_MTO-1.2.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.2.0) (testé sur téléphone le 29 novembre 2026 avec la station et le compagnon E290), et `MC-Conf_MTO-1.1.1.apk` sur la release [MC-Conf_MTO-1.1.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/MC-Conf_MTO-1.1.1).

## Version

La seule source du numéro est la ligne `version` de `pubspec.yaml`. Aujourd’hui : `1.2.0+4`. Le `versionCode` 3 étant déjà pris par la 1.1.1 publiée, la 1.2.0 (préparée sur GMC-Poste-maitre en `1.2.0+3`) est passée à `+4`. L’APK se reconstruit avec `flutter build apk --release` (section Compiler).

Le nombre avant `+` s’affiche sous le titre **MC-Conf MTO**. Le nombre après `+` est le `versionCode` Android. Il augmente à chaque paquet installé par-dessus le précédent, et il ne redescend pas. L’écran lit le paquet installé (`package_info_plus`) ; il n’y a pas de seconde copie du numéro dans le code Dart.

Une fois la station reliée, l’écran montre aussi la réponse de `ver` lue sur la carte (version firmware, `st_meteo_V3.1`, et date de compilation).

## Liaison

La station s’annonce `MeshCore-Station` pendant les **dix minutes** qui suivent son allumage, et seulement tant que personne n’est connecté. Code d’appairage `123456`. Une liaison ouverte continue après ces dix minutes ; pendant qu’elle est ouverte, une autre recherche ne voit plus la carte. Pour reprendre la main plus tard, il faut redémarrer la station.

- **Chercher** scanne 8 s et liste les appareils dont le nom contient `station` ou commence par `meshcore`, ou qui annoncent le service Nordic UART.
- Un appui ouvre la liaison GATT, lance l’appairage avec le code `123456`, s’abonne au service Nordic UART, envoie `device query` et `app start`, puis lit les valeurs actuelles.
- Une fois relié, la liste disparaît : l’écran ne montre que la station (nom Bluetooth et adresse) et les réglages.
- **Déconnecter** ferme le lien GATT, ce qui rend la station de nouveau visible si ses dix minutes ne sont pas écoulées.

Chaque commande attend sa réponse 4 s au plus.

## Ce que l’appli lit et envoie

Toutes les lectures et écritures passent par le CLI de la station, encapsulé dans la commande compagnon `0x42` (réponse `0x1D`). L’heure passe par les commandes compagnon `0x05` (lecture) et `0x06` (écriture).

À la connexion, l’appli lit : l’horloge, `get name`, `get lat`, `get lon`, `get radio`, `get tx`, `get dutycycle`, `get cad`, `get advert.interval`, `get flood.advert.interval`, les neuf bandes (`bands temp` … `bands smoke`), `gps` et `ver`.

| Section | Boutons | Commandes envoyées |
| --- | --- | --- |
| Horloge | **Heure du téléphone** | `0x06` + heure Unix du téléphone. La station refuse une heure plus ancienne que la sienne |
| Station | **Position du téléphone**, **Enregistrer** | La position du téléphone remplit latitude et longitude (rien n’est envoyé). **Enregistrer** envoie `set name`, `set lat`, `set lon`, et `password <mot>` si le champ n’est pas vide |
| Radio | **Enregistrer** | `set radio f,bw,sf,cr`, `set tx`, `set dutycycle`, `set cad on|off` |
| Annonces | **Enregistrer**, **Locale**, **Flood**, **Mesure** | `set advert.interval`, `set flood.advert.interval` ; `advert.zerohop`, `advert`, `tx` |
| Copies | **Sauver**, **Rappeler**, supprimer | Une copie garde nom, position, radio, puissance, duty cycle, CAD, intervalles et bandes sur le téléphone (pas le mot de passe, pas l’horloge). **Rappeler** remplit le formulaire et, si la liaison est ouverte, renvoie toutes les commandes |
| Bandes | **Enregistrer** par bande | `bands <nom> moy low high veryLow warnLow warnHigh veryHigh` |

## Compagnon Vision Master E290 (1.2.0)

À la connexion, l’appli envoie aussi `affiche`. Si l’appareil répond `large` ou `complet`, c’est le compagnon e-ink E290 ([docs/compagnon-e290.md](../docs/compagnon-e290.md)) et pas la station : l’écran ne montre alors qu’une section **Écran**, avec **Grand** (`affiche large`) et **Complet** (`affiche complet`), plus la réponse de `ver`. Les sections Horloge, Station, Radio, Annonces, Copies et Bandes sont masquées. Avec la station, rien ne change (`affiche` n’y est pas reconnu). L’appli dédiée au compagnon est **MC-Conf E290** ([e290-reglages/README.md](../e290-reglages/README.md)).

## Ce que la station garde

Le firmware `st_meteo_V3.1` **réimpose à chaque démarrage** son nom (`St Met GMC1 gest. crise`), la radio EU868 Narrow (869,618 MHz, 62,5 kHz, SF 8, CR 8), la puissance de 22 dBm et le CAD coupé (`lockRadio()`). C’est voulu : la station repart toujours sur le profil France. Donc :

- `set radio` répond `OK - reboot to apply`, mais au redémarrage la station reprend la radio compilée : le changement ne prend jamais effet ;
- `set tx` et `set cad` sont recouverts au redémarrage ;
- `set name` change le nom jusqu’au prochain démarrage seulement.

Restent en mémoire : la position (`set lat` / `set lon`), le mot de passe, le duty cycle, les intervalles d’annonce et les bandes (`/stmet.bands`).

MC-Conf_MTO ne crée aucun canal et n’envoie aucune clé : le canal `#germacrisepublic` (clé hashtag dérivée du nom, hash `0x81`) est compilé dans la station et se règle sur les compagnons ([docs/compagnon-canal.md](../docs/compagnon-canal.md)).

## Compiler

Depuis ce dossier, avec Flutter (SDK Dart `^3.13.7`) et le SDK Android (`C:\Android\Sdk` sur le poste de la station) :

```bash
flutter pub get
flutter build apk --release --android-skip-build-dependency-validation
```

Le paquet est `build/app/outputs/flutter-apk/app-release.apk`. L’activité est `com.meshcore.station_reglages/.MainActivity`. Dépendances principales : `flutter_blue_plus`, `geolocator`, `permission_handler`, `package_info_plus`, `shared_preferences`.
