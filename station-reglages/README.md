# MC-Conf_MTO

Réglages de la station météo MeshCore, par Bluetooth. L’identifiant Android est `com.meshcore.station_reglages`. Cette appli ne remplace pas **Meteo-MC** (`meshcore-open`) : les courbes restent là-bas, branchées sur le pager.

## Version

La seule source du numéro est la ligne `version` de `pubspec.yaml`. Aujourd’hui : `1.1.0+2`.

Le nombre avant `+` s’affiche sous le titre **MC-Conf MTO**. Le nombre après `+` est le `versionCode` Android. Il augmente à chaque paquet installé par-dessus le précédent, et il ne redescend pas. L’écran lit le paquet installé (`package_info_plus`). Il n’y a pas une seconde copie du numéro dans le code Dart.

Une fois la station reliée, la carte sous le titre de liaison montre aussi la réponse de `ver` : la version firmware et sa date de compilation, lues sur la carte.

## Liaison

La carte s’annonce `MeshCore-Station` pendant dix minutes après l’allumage, et seulement tant que personne n’est connecté. Le code d’appairage est `123456`. Une liaison déjà ouverte continue après ces dix minutes. Pendant qu’elle est ouverte, une autre recherche ne voit plus la carte.

**Chercher** liste les annonces MeshCore vues. Un appui ouvre la liaison. Une fois relié, cette liste disparaît : l’écran ne montre que la station reliée, son adresse, puis les réglages. **Déconnecter** ferme le lien GATT.

## Ce que l’écran envoie

À la connexion, l’appli relit l’horloge, le nom, la position, la radio, le duty cycle, le CAD, les deux intervalles d’annonce, les neuf bandes et l’état GPS.

On peut enregistrer l’identité (nom, latitude, longitude, mot de passe admin si le champ n’est pas vide), la radio, les annonces et chaque bande. La position du téléphone, si un fix existe, remplit latitude et longitude. Elle n’est envoyée qu’avec **Enregistrer** de l’identité. Une copie sur le téléphone reprend ces champs, pas le mot de passe et pas l’horloge. **Rappeler** remplit le formulaire et, si la liaison est ouverte, pousse les commandes.

`Locale`, `Flood` et `Mesure` envoient `advert.zerohop`, `advert` et `tx`. Un changement radio répond `OK - reboot to apply` : la carte ne redémarre pas toute seule.

## Compiler

Depuis ce dossier, avec le SDK Android (`C:\Android\Sdk` sur le poste de la station) :

```bash
flutter pub get
flutter build apk --release --android-skip-build-dependency-validation
```

Le paquet est `build/app/outputs/flutter-apk/app-release.apk`. L’activité est `com.meshcore.station_reglages/.MainActivity`.
