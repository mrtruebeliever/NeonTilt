# Neon Tilt

Een flipperkast voor de Pebble Time 2 (en Pebble Round 2), waarbij je de bal ook stuurt
door je horloge te kantelen. Vier tafels, elk met een eigen inrichting en highscore:

- **Neon City**: twee banen omhoog, drie bumpers.
- **Deep Sea**: vier bumpers in een ruit, twee riffen met doelen eronder.
- **Volcano**: een berg in het midden; het zwarte gat zit in de krater.
- **Candy Land**: vijf bumpers en snoepjes om op te botsen.

Op het titelscherm kiest OMLAAG de volgende tafel.

## Spelen

| Knop | Wat |
| --- | --- |
| **OMHOOG** / **OMLAAG** | linker- / rechterflipper (om te wisselen in de opties) |
| **SELECT** | ingedrukt houden = veer spannen, loslaten = lanceren |
| **TERUG** | pauze |
| **Kantelen** | de bal rolt mee; hoe je het horloge vasthoudt bij het lanceren is "recht" |
| **Korte ruk** | duwtje tegen de kast. Te vaak na elkaar: TILT, flippers 3 seconden uit |

Aanraken kan ook: linker- of rechterhelft van het scherm is een flipper, vasthouden spant de veer.

- **De vier letters bovenaan** (NEON, DEEP, FIRE, YUMM): rol door de vier banen; de bonus gaat maal 2, 3, ... De flippers schuiven de lichtjes
  op. De baan die knippert bij het lanceren is de *skill shot*.
- **T I L T**: raak de vier doelen aan de zijkanten en het zwarte gat gaat open.
- **Zero-G**: in het gat valt de zwaartekracht weg. Kantel het horloge en vang acht sterren
  voor de tijd om is.
- **Alle acht**: jackpot, en twee ballen tegelijk; de doelen zijn dan tien keer zoveel waard.
- Extra bal bij 250.000 punten.

Op het titelscherm opent OMHOOG de opties: gewoon of **KIDS** (trager, vijf ballen, de
bal komt langer terug, nooit TILT), hoe sterk kantelen werkt, geluid, trillen, flippers wisselen.

## Voor wie verder kijkt

```
python3 tools/gen_table.py             # tafels: botsingen (src/c/tables.h) en tekening uit een beschrijving
gcc -O2 -Isrc/c tools/sim.c src/c/phys.c -lm -o /tmp/sim && /tmp/sim 1500 0   # 1500 ballen op tafel 0
NEON_MUTE=1 pebble build               # voor de emulator, die heeft geen luidspreker
NEON_MUTE=1 NEON_TEST=1 pebble build   # een robot speelt, het zwarte gat staat open
NEON_PERF=1 pebble build               # logt de tekentijd per beeld
python3 tools/release.py               # build/NeonTilt-release.pbw
```
