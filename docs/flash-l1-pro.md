# Flasher le L1 Pro et le mettre en service

Image : **`st_meteo_V3.1.uf2`**, 723 968 octets, SHA-256 `380891c31d7a9528ca023ea26a5e0f1a8035cae14e0f01caaf294785e90eca53`, compilée sous Windows sur GMC-Poste-maitre. Elle est dans `firmware/releases/` (release [st_meteo_V3.1](https://github.com/F4EED/Meshcore_Station_Meteo/releases/tag/st_meteo_V3.1)). Testée sur le L1 Pro le 29 novembre 2026 à 20:02 (heure de Paris) : `ver`, `get radio`, battement et `tx` conformes à la section 6.

Sur le poste GMC-Poste-maitre, le dépôt est cloné dans `C:\Apps\Meshcore_Station_Meteo_2` et la console de la carte sort sur COM25.

## 1. Vérifier l’image

PowerShell :

```powershell
Get-FileHash C:\Apps\Meshcore_Station_Meteo_2\firmware\releases\st_meteo_V3.1.uf2 -Algorithm SHA256
```

Linux / macOS :

```bash
sha256sum firmware/releases/st_meteo_V3.1.uf2
```

L’empreinte doit être `380891c31d7a9528ca023ea26a5e0f1a8035cae14e0f01caaf294785e90eca53`. Si on vient de recompiler avec `./scripts/build.sh`, l’empreinte change : c’est normal, il faut alors la reporter dans le README et le [CHANGELOG](../CHANGELOG.md).

## 2. Copier l’image

1. Antenne 868 MHz vissée, BME688 branché sur le Grove.
2. Brancher le L1 Pro en USB.
3. **Deux appuis rapides** sur reset (ou ouvrir le port à 1 200 bauds). Un volume UF2 apparaît, nommé « TRACKER L1 ».
4. Copier `st_meteo_V3.1.uf2` sur ce volume. La carte redémarre seule à la fin de la copie.

Un seul appui sur reset relance l’application sans ouvrir le chargeur. La ligne DTR ne réinitialise pas le nRF52.

La copie UF2 n’efface pas la mémoire de réglages (InternalFS) : bandes, mot de passe, position et marqueur `/stmet.seed` d’une image précédente restent. La radio, le nom, la puissance et le CAD sont de toute façon réimposés par le firmware à chaque démarrage.

## 3. Ouvrir la console

- Port USB CDC `VID_2886` / `PID_1667`, interface `MI_00` (COM25 sur GMC-Poste-maitre).
- Le firmware appelle `Serial.begin(115200)`, mais le débit est ignoré par le CDC : n’importe quel débit fonctionne.
- Les commandes se terminent par un retour chariot (`\r`).

Si le port est ouvert pendant le démarrage, on voit notamment :

```
Meshcore_Station_Meteo
st_meteo_V3.1
essai radio toutes les 1800 s
mesures : flood fr-42
annonce #meteo : flood fr-ara a 10 min
Sensor ID: …
radio 869.618 bw 62.5 sf 8 cr 8
# region def eu europe fr
…
canal #meteo h78 | #germacrisepublic h81 cle 81F937FDEC56C4005A9F78C05F723D05
RX armee
annonce flood fr-42 dans 60 s
BT horloge 10 min, nom MeshCore-Station, PIN 123456
chasse GPS 20 min
capteurs prets
```

Un port ouvert plus tard reste vide jusqu’au battement suivant (toutes les 10 s) :

```
ecoute #germacrisepublic h81 fr-42 rx=0 cr=8 cad=off
```

Zéro octet en retour après un retour chariot, même sur `help`, veut dire que `loop()` ne tourne pas.

## 4. Régler l’heure

La carte n’a pas d’horloge sur pile : après le flash, l’heure repart au 15 mai 2024. Un compagnon qui connaît déjà le nœud jette une annonce plus ancienne que la précédente. Trois façons de régler l’heure :

- attendre le fix GPS (20 min au plus, près d’une fenêtre) : la console affiche `GPS fix …` puis `heure reglee HH:MM:SS Paris` ;
- par la console, avec l’heure Unix UTC du PC :

  ```powershell
  [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()
  ```

  puis `time <nombre>` sur la console ;
- par **MC-Conf_MTO**, bouton **Heure du téléphone**, pendant les 10 min de Bluetooth.

Ensuite, relancer les annonces : `advert.zerohop` puis `advert`. L’annonce `#meteo` / `fr-ara` part toute seule 10 min après le démarrage, dès que l’horloge est en 2026 ou plus tard.

## 5. Changer le mot de passe

Le mot de passe d’administration compilé est `meteo`. Le remplacer :

```
password <nouveau>
```

## 6. Vérifier la mise en service

| Vérification | Attendu |
| --- | --- |
| `ver` | Contient `st_meteo_V3.1` et la date `29 Nov 2026` |
| `get radio` | Fréquence, bande, SF et CR : `869.618,62.5,8,8` (le CLI MeshCore préfixe souvent `> `) |
| `meteo` | Température, humidité, pression et gaz cohérents. `iaq`, `eco2` et `fumee` restent à `n/a` pendant la chauffe (environ 1 h 30 en mode essai) |
| `bands pressure` | `pressure 930 897 957 877 907 947 967` (bande compilée), sauf si elle a été changée |
| `gps` | `GPS recherche …`, puis `GPS ok sat=… lat=… lon=…` ou `GPS sans fix` |
| `tx` | `OK`, puis `TX essai texte … o flood fr-42` et `TX essai … o x1` |
| Pager réglé sur `#germacrisepublic` (clé hashtag) et scope `fr-42` | Reçoit le texte `St Met GMC1 gest. crise: T … HR … P …` |
| Meteo-MC sur un compagnon réglé avec le secret `81f937fdec56c4005a9f78c05f723d05` | Trames `0xFF42` enregistrées dans l’écran Station météo |

Le réglage du pager et du compagnon est décrit dans [compagnon-canal.md](compagnon-canal.md).

## Dépannage

| Symptôme | Cause probable |
| --- | --- |
| Pas de volume UF2 | Les deux appuis sur reset n’étaient pas assez rapides |
| Battement `cr=5` ou `cad=on` | Ancienne image : reflasher `st_meteo_V3.1` (elle réimpose CR 8 et CAD coupé) |
| Battement avec un hash autre que `h81` | Ancienne image (par exemple hash `0x37`) : reflasher |
| `GPS absent` | Le GPS n’a pas été détecté par les capteurs MeshCore |
| `meteo` répond `pas de mesure` | BME688 absent ou non vu sur le Grove (adresse `0x76` / `0x77`) |
| `TX …` n’apparaît jamais après `tx` | Budget de duty cycle épuisé : attendre |
| Le pager ne voit rien | Mauvaise clé (canal Public ou seize zéros au lieu de la clé hashtag), ou répéteur qui ne connaît pas `fr-42` |
