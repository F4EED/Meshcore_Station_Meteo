# Lire la station : pager, compagnon USB et canal #germacrisepublic

La station n’a pas d’écran. On lit ses mesures sur un **compagnon** MeshCore qui a le bon canal et qui accepte la région `fr-42`.

## Les valeurs à retenir

| Réglage | Valeur |
| --- | --- |
| Radio | EU868 Narrow : 869,618 MHz, BW 62,5 kHz, SF 8, CR 8 |
| Canal des mesures | **#germacrisepublic** (minuscules, sans underscore, nom figé) |
| Type de canal | **Hashtag** : la clé est déduite du nom, ce n’est pas un canal public à zéros |
| Secret | `81f937fdec56c4005a9f78c05f723d05` (16 premiers octets de SHA-256(`#germacrisepublic`)) |
| Hash d’air | `0x81` |
| Région / scope | **fr-42** |
| Canal de l’annonce de présence | `#meteo` (hashtag, secret `7ca4f9aad450fd2a87f308d7c4dd0b4d`, hash `0x78`), région `fr-ara`, une seule fois 10 min après le démarrage. Facultatif |

Le canal Public d’usine (`8b3387e9c5cdea6ac9e5edbaa115cd72`, hash `0x11`) et une clé de seize zéros (hash `0x37`) sont **d’autres canaux** : la station n’y publie rien.

## Ce qu’on reçoit

| Trame | Contenu | Qui l’affiche |
| --- | --- | --- |
| `GRP_TXT` au démarrage | `St Met GMC1 gest. crise: Station météo St Met GMC1 gest. crise allumée` | Tout compagnon avec le canal |
| `GRP_TXT` à chaque envoi (image en mode essai) | `St Met GMC1 gest. crise: T 15.0 HR 55.0 P 1013.2 rosée 6.0 ressenti 14.1 gel 0 feu 2 fumée 0` | Tout compagnon avec le canal |
| `GRP_DATA` type `0xFF42` | LPP complet : air, HR, pression, gaz, IAQ, eCO2, batterie, position, indices | Client web, Meteo-MC (pas l’écran texte du pager) |
| Advert type sensor | Nom `St Met GMC1 gest. crise`, position après le fix GPS | Liste de contacts |

Avec l’image `st_meteo_V3.0` publiée, un envoi part toutes les 30 min. La station ne répond à aucune demande envoyée par radio (pas de `mto_now`).

## T-LoRa Pager

D’après le [guide T-Pager](https://files.liamcottle.net/MeshCore/Documentation/Ripple/T-Pager%20User%20Guide.pdf) (UI v10) :

1. Profil réseau, choisir un emplacement **Channel** libre (le Public du premier emplacement reste à part).
2. Appui long sur **ENTER**, **Enable**.
3. Menu **type #**, saisir `germacrisepublic`. Le pager calcule la clé hashtag.
4. Garder cette clé. **ENTER** pour enregistrer.
5. **Regions** → **Add New** → `fr-42` si elle manque. Dans le salon, **Set Scope** → `fr-42`.

Pour l’annonce de présence : même démarche avec `meteo` (menu **type #**) et la région `fr-ara`.

## Compagnon USB (dongle branché au PC)

Le compagnon (souvent un ESP32 Espressif `303A:1001`, ou une carte Seeed `2886`) doit avoir :

- la radio EU868 Narrow ci-dessus ;
- un canal nommé `#germacrisepublic` avec le secret `81f937fdec56c4005a9f78c05f723d05` ;
- la région `fr-42`.

Avec le **client web** (`web/`, page **Réglages**) :

1. **Connexions** → **USB** → choisir le port du compagnon.
2. **Réglages** → onglet **Canal** : emplacement (usine `1`), nom `#germacrisepublic`, et **coller le secret `81f937fdec56c4005a9f78c05f723d05` dans le champ « Clé privée »**. Bouton **Créer le canal**.
3. Onglet **Région** : `fr-42`, **Enregistrer la région**. La clé de transport reste vide.
4. Facultatif : **Appliquer le profil** envoie 869,618 MHz, 62,5 kHz, SF 8, CR 8, sans répéteur.

Attention : le client web actuel considère un champ clé vide comme « canal # » mais envoie alors **seize octets à zéro** (hash `0x37`). Avec un champ vide, le compagnon ne déchiffre pas les mesures. Le bouton **Rétablir #germacrisepublic** vide aussi ce champ : il faut recoller le secret après.

La connexion seule ne réécrit rien : le client ne crée le canal et la région que sur les boutons ci-dessus.

Une fois réglé, la page **Météo** du client web interroge le compagnon toutes les 15 s, vide sa file de messages et affiche la dernière mesure reçue de la station (source « flood 0xFF42 » ou « texte #germacrisepublic »). Elle ne lit jamais la télémétrie locale du dongle (température de son micro, batterie à 0).

## Répéteurs

Un répéteur ne relaie un flood étiqueté `fr-42` que s’il connaît cette région. Un répéteur qui n’a chargé que `fr` (profil meshcore.fr par défaut) arrête les mesures au premier saut. Sur le répéteur : `region put fr-42 fr`, `region allowf fr-42`, `region save` (et `fr-ara` pour l’annonce `#meteo`).
