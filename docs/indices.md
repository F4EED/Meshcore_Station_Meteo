# Indices calculés, IAQ et eCO2

Ces grandeurs sont calculées par la station à partir de la mesure du moment (`firmware/station/DerivedIndices.h` et `IaqScore.h`). Le client web applique les mêmes formules quand une trame ne porte pas la valeur (`web/src/weather/derived.ts`). Ce ne sont **pas** des prévisions : pas d’IFM Météo-France, pas d’avis de verglas routier, pas de détection d’incendie.

`borne(x)` ramène x entre 0 et 1. Les indices 0–100 sont arrondis à l’entier.

## Point de rosée

Magnus–Tetens, coefficients Sonntag :

```
a = 17,62   b = 243,12
γ  = ln(HR/100) + a·T / (b + T)
Td = b·γ / (a − γ)
```

Calculé si 0 < HR ≤ 100. Exemple : 15 °C / 55 % → 6,0 °C ; 0 °C / 100 % → 0 °C.

## Température ressentie

- T < 27 °C : Steadman sans vent, `T + 0,33·e − 4`, avec `e = HR/100 × 6,105 × exp(17,27·T / (237,7 + T))` en hPa.
- T ≥ 27 °C : indice de chaleur NWS (Rothfusz, avec les corrections d’humidité basse et haute), converti en °C.

Exemples : 15 °C / 55 % → 14,1 °C ; 27 °C / 40 % → 26,9 °C ; 30 °C / 60 % → 32,8 °C.

## Gel / verglas (0–100)

Le plus haut de deux termes, × 100 :

- gel : `spread = max(0, T − Td)`, `sat = borne((3 − spread) / 3)`, `froid = borne((3 − T) / 3)`, terme = `froid × sat` ;
- verglas : `borne((2 − |T|) / 2) × borne((HR − 90) / 10)`.

Repères : −1 °C / 95 % → 77 ; 0 °C / 100 % → 100 ; 1 °C / 98 % → 60 ; 15 °C / 55 % → 0.

## Feu météo (0–100)

Indice d’Ångström : `A = HR/20 + (27 − T)/10`, score `borne((4 − A) / 2) × 100`. A ≥ 4 donne 0, A ≤ 2 donne 100.

Repères : 15 °C / 55 % → 2 ; 10 °C / 80 % → 0 ; 30 °C / 20 % → 100. Sans vent ni pluie des jours précédents, ce n’est pas un IFM.

## IAQ (0–500)

Score maison, sans Bosch BSEC, sur la résistance du gaz du BME688 et l’humidité :

1. Les **trois premiers échantillons frais** valides sont écartés (chauffe).
2. `x = ln(gaz) + 0,035 × (HR − 40)`, borné.
3. Un plafond suit `x` vers le haut (α = 0,25) et redescend très lentement (α = 1/720) : c’est la référence « air propre ».
4. Score gaz = `borne((plafond − x) / 2,708) × 500`.
5. Score humidité = écart à la zone 30–60 % HR, normalisé sur 40 points, × 500.
6. IAQ = score gaz + 0,15 × score humidité, borné à 0–500.

Un échantillon frais est pris toutes les 5 min (toutes les 30 min avec l’image en mode essai). L’IAQ apparaît donc environ 15 min après le démarrage, ou 1 h 30 en mode essai.

## eCO2 estimé

`eCO2 = 400 + IAQ × 4` ppm. Ce n’est pas une mesure de CO2 (le BME688 n’a pas de cellule NDIR). Le client web affiche la même estimation, marquée « estimé », quand une trame porte l’IAQ sans l’eCO2.

## Fumée (0–100)

`borne((IAQ − 100) / 200) × 100` : 0 à IAQ 100, 50 à IAQ 200, 100 à IAQ 300. Cet indice dit que des composés volatils sont déjà dans l’air. Il ne dit pas qu’un feu va partir.

Le client web allume un bandeau « fumée éventuelle » si l’indice fumée atteint 20, si l’IAQ atteint le seuil `veryHigh` de sa bande IAQ (200 par défaut), ou si le gaz descend au seuil `low` de sa bande gaz ou en dessous (5 000 Ω par défaut).

## Où ils voyagent

| Grandeur | Canal LPP | Type | Ligne de texte |
| --- | --- | --- | --- |
| IAQ | 3 | 100 (entier ×1) | non |
| eCO2 | 2 | 125 | non |
| Gel | 4 | 120 | `gel` |
| Feu | 5 | 120 | `feu` |
| Fumée | 6 | 120 | `fumée` |
| Rosée | 7 | 103 | `rosée` |
| Ressenti | 8 | 103 | `ressenti` |

Dans la cadence de la station, un indice qui varie d’au moins 25 points depuis le dernier envoi est un « choc », et un indice au-dessus de 40 (bande d’usine `[0, 40]`) est « hors plage ».
