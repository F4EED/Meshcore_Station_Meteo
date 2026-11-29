# Meshcore_Station_Meteo — client web

Version **0.0.1** (`package.json`, `APP_VERSION` dans `src/protocol/codes.ts`). React 19, Vite 6, TypeScript, tests Vitest. Interface en français.

Le client parle le protocole compagnon MeshCore au nœud auquel il est branché. Dans l’usage normal, ce nœud est un **compagnon** (dongle USB du PC) qui reçoit par radio les trames de la station sur **#germacrisepublic**. Le contrat octet par octet est dans [docs/lien-local.md](../docs/lien-local.md). Le README à la racine du dépôt reste celui de tout le projet.

## Lancer

Depuis ce dossier, avec Node.js :

```bash
npm install
npm test          # Vitest : protocole, session, série, indices
npm run dev       # http://127.0.0.1:5173
```

Chrome ou Edge pour l’USB (Web Serial) et le Bluetooth (Web Bluetooth) ; ces API demandent un contexte sécurisé (`127.0.0.1` convient). `npm run build` vérifie les types puis construit `dist/` ; `npm run preview` sert ce build sur le même port.

Simulateur HTTP, dans un second terminal :

```bash
npm run mock      # http://127.0.0.1:5174
```

Puis, dans **Connexions**, adresse `http://127.0.0.1:5174`, bouton **Connecter**.

## Pages

### Météo

Affiche la dernière mesure : température en grand, puis humidité, pression, gaz, IAQ, eCO2, batterie, point de rosée, ressenti, et les indices gel/verglas, incendie et fumée. Chaque valeur porte une pastille (« dans la bande », « un peu décalé », « très décalé ») calculée avec les bandes des **Réglages** du navigateur :

- rouge au-delà de `veryLow` / `veryHigh`, orange au-delà de `warnLow` / `warnHigh` (à défaut, au-delà de `low` / `high`) ;
- température, humidité et pression comptent des deux côtés ; gaz, IAQ, eCO2, gel et feu seulement vers le haut.

Quand la trame porte la rosée, le ressenti ou un indice, c’est cette valeur qui s’affiche ; sinon le client la calcule avec les formules de la station ([docs/indices.md](../docs/indices.md)). Sans eCO2 mais avec l’IAQ, il affiche `400 + IAQ × 4`, marqué estimé. Un bandeau « fumée éventuelle » s’allume si l’indice fumée atteint 20, si l’IAQ atteint `veryHigh` (200) ou si le gaz descend à `low` (5 000 Ω).

Une fois connecté, la page interroge le nœud toutes les **15 s**. Sous les cartes : source de la mesure (« flood 0xFF42 », « texte #germacrisepublic », « trame station » ou « télémétrie LPP ») et âge.

Sur un compagnon sans mesure reçue, la page affiche « En écoute sur #germacrisepublic ».

### Connexions

| Lien | Détail |
| --- | --- |
| USB | Web Serial, 115200 bauds, trames `3C`/`3E`. Le sélecteur propose Espressif `0x303A` (compagnon USB JTAG, PID `0x1001`), Seeed `0x2886`, Silicon Labs `0x10C4`, WCH `0x1A86`, FTDI `0x0403`, Adafruit `0x239A`, Raspberry Pi `0x2E8A`, Nordic `0x1915`. Le port est relâché si la carte disparaît |
| Bluetooth | Service Nordic UART. **Chercher MeshCore** filtre sur ce service ; **Liste complète** montre tous les appareils |
| HTTP | `POST {adresse}/api/v1/frame`, charge utile compagnon en base64. Ce n’est pas le TCP brut du port 5000 |
| Démonstration | Simulateur local d’un nœud capteur (`src/link/firmware-sim.ts`), mesures qui bougent, aucune radio |

La page montre ensuite le nom du nœud, sa radio (fréquence, BW, SF, CR), son modèle, et un journal des échanges.

### Réglages

Ces réglages s’appliquent **au nœud connecté** (en pratique le compagnon), et sont gardés dans le navigateur (`localStorage`, clé `stmeteo.v1`).

- **Canal** : emplacement (usine `1`), nom (usine `#germacrisepublic`), clé privée 32 hex. Bouton **Créer le canal** (`CMD_SET_CHANNEL`, puis relecture). Liste des emplacements lus sur le nœud.
- **Région** : nom (usine `fr-42`) envoyé dans la variable `region`, clé de transport facultative. Bouton **Appliquer le profil** : 869,618 MHz, 62,5 kHz, SF 8, CR 8, sans répéteur.
- **Configuration** : huit bandes (température, humidité, pression, gaz, IAQ, eCO2, gel/verglas, incendie), sept seuils chacune. **Envoyer les bandes** et **Lire la station** utilisent les commandes `0x72` / `0x71`.

La connexion ne réécrit rien sur le nœud : canal, région et bandes ne partent que sur les boutons.

## À savoir

- **Clé du canal.** Champ clé vide = le client envoie **seize octets à zéro** (hash `0x37`), même si le libellé dit « vide pour un canal # ». Le canal `#germacrisepublic` de la station est un canal hashtag : il faut coller le secret **`81f937fdec56c4005a9f78c05f723d05`** dans le champ, sinon le compagnon ne déchiffre pas les mesures. Le bouton **Rétablir #germacrisepublic** vide le champ. Un ancien secret enregistré (`dce843f4…`) et les anciens noms (`#germacrise_publique`…) sont remplacés à la lecture des réglages.
- **Sur un compagnon** (type d’annonce différent de 4), le client n’envoie jamais la télémétrie locale `0x27` : elle lirait le micro du dongle (souvent ~39 °C, batterie 0). Il vide la file de messages (`0x0A`) et garde le `GRP_DATA` `0xFF42` et la ligne de texte de la station.
- **Texte reçu.** La ligne de la station commence par `St Met GMC1 gest. crise: `. Le client reconnaît les libellés `T`, `HR`/`RH`, `P`, `gaz`/`gas`, `iaq`, `eco2`/`co2`, `batterie`, `rosée`, `ressenti`, `gel`, `feu`, `fumée`. Comme le nom de la station contient des espaces, il n’est pas reconnu comme expéditeur : la ligne n’est retenue que si elle porte au moins trois grandeurs dont une mesure d’air, ce qui est le cas des lignes de la station.
- **Branché directement à la station**, le client ne lit pas de mesure : la station ne répond ni à `0x70`, ni à `0x71`/`0x72`, ni à `0x27` (voir [docs/firmware.md](../docs/firmware.md)). Sa console USB est du texte, pas une liaison compagnon. Pour régler la station, utiliser la console ou MC-Conf_MTO.
- **Bandes.** Les huit bandes du client ont leurs propres valeurs d’usine (`src/weather/factory.ts`), qui ne sont pas celles du firmware (neuf bandes, `smoke` en plus, voir le README racine).

## Structure

| Dossier | Contenu |
| --- | --- |
| `src/pages/` | Météo, Connexions, Réglages |
| `src/link/` | Liens USB, Bluetooth, HTTP, démonstration ; `session.ts` (ouverture, sondage, écritures) ; `firmware-sim.ts` (simulateur) |
| `src/protocol/` | Codes, trames `3C`/`3E`, protocole compagnon, LPP, trames radio, trames station `0x70`–`0x72` |
| `src/weather/` | Indices, bandes d’usine, niveaux des pastilles, mise en forme |
| `src/state/` | Contexte React, session, réglages du navigateur |
| `src/mock/http-server.ts` | Serveur HTTP du simulateur (`npm run mock`) |
