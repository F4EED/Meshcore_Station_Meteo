# MC-Conf E290

Réglages du compagnon Vision Master E290, par Bluetooth. L’identifiant Android est `com.meshcore.e290_reglages`. Cette appli ne remplace pas **MC-Conf_MTO** ni **Meteo-MC**.

## Version

La seule source du numéro est la ligne `version` de `pubspec.yaml`. Aujourd’hui : `1.0.0+1`. APK `MC-Conf_E290-1.0.0.apk` sur la release [e290-reglages-1.0.0](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/e290-reglages-1.0.0) (SHA-256 `1059f9c3301a020cb927c4014b7b9f34d286819d367b09174b1404b45ee1057a`), testé sur téléphone le 29 novembre 2026 avec le compagnon E290 (liaison, `ver`, horloge, bascule Simple / Complet).

Le nombre avant `+` s’affiche sous le titre **MC-Conf E290**. Le nombre après `+` est le `versionCode` Android. Il augmente à chaque paquet installé par-dessus le précédent, et il ne redescend pas. L’écran lit le paquet installé (`package_info_plus`).

Une fois le compagnon relié, la carte sous le titre montre aussi la réponse de `ver`.

## Liaison

La carte s’annonce `MeshCore-Meteo E290` pendant dix minutes après l’allumage, et seulement tant que personne n’est connecté. Le code d’appairage est `123456`. Une liaison déjà ouverte continue après ces dix minutes. Pendant qu’elle est ouverte, une autre recherche ne voit plus la carte.

**Chercher** liste les annonces vues. Un appui ouvre la liaison. **Déconnecter** ferme le lien GATT.

## Affichage

Deux écrans. **Simple** est le choix au démarrage : grandes valeurs, flèche après chaque mesure, sans la courbe. La commande envoyée est `affiche large`. **Complet** envoie `affiche complet` : le tableau et la courbe des 12 dernières heures. Une copie sur le téléphone garde ce choix avec les autres champs.

## Le reste

À la connexion, l’appli relit l’horloge, le nom, la position, la radio, le duty cycle, le CAD et les deux intervalles d’annonce.

On peut enregistrer l’identité (nom, latitude, longitude, mot de passe admin si le champ n’est pas vide), la radio et les annonces. La position du téléphone, si un fix existe, remplit latitude et longitude. Elle n’est envoyée qu’avec **Enregistrer** de l’identité. Une copie reprend ces champs et l’affichage, pas le mot de passe et pas l’horloge. **Rappeler** remplit le formulaire et, si la liaison est ouverte, pousse les commandes.

Au démarrage, le firmware recolle la radio de la station (869,618 MHz, 62,5 kHz, SF 8, CR 8, 22 dBm, CAD coupé, duty cycle 10 %). Un changement radio tient jusqu’à ce redémarrage.

## Compiler

Depuis ce dossier, avec le SDK Android (`C:\Android\Sdk` sur ce poste) :

```bash
flutter pub get
flutter test
flutter build apk --release --android-skip-build-dependency-validation
```

Le paquet est `build/app/outputs/flutter-apk/app-release.apk`. L’activité est `com.meshcore.e290_reglages/.MainActivity`.
