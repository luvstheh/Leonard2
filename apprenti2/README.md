# Apprenti 2

Moteur d'échecs UCI en C++20, sans bibliothèque externe. Son réseau de **1 593 640 paramètres** a été appris uniquement en jouant contre lui-même (environ 8,2 millions de positions).

![15...Cxh3+](resultats/coup-brillant.png)

*Apprenti 2 (Noirs) contre Stockfish 2500 : 15...Cxh3+, puis il laisse prendre sa dame, et mate.*

## Mesures

| Adversaire (Stockfish bridé) | Audace | Cadence | Parties | Score |
| --- | --- | --- | --- | --- |
| 2500 | 70 | 10 s + 0,1 s | 100 | 97 % (+94 =6 -0) |
| 2900 | 70 | 5 s + 0,05 s | 30 | 55 % (+13 =7 -10) |
| 2900 | 0 | 5 s + 0,05 s | 30 | 70 % (+15 =12 -3) |

Parties dans `resultats/`. Le classement UCI_Elo de Stockfish est calibré sur des cadences plus lentes : ces niveaux sont approximatifs.

## Le réseau

768 entrées (pièce × case) × 8 zones du roi → 256 neurones par camp (SCReLU) → 8 groupes selon le nombre de pièces × 5 sorties :

1. la valeur de la position ;
2. et 3. la chance de gagner en ayant sacrifié (pour chaque camp) ;
4. et 5. la chance que l'adversaire craque dans les 8 demi-coups (pour chaque camp).

## L'audace

Le réglage `Audace` (0 à 100, 70 par défaut) ajoute les sorties 2 à 5 à l'évaluation. Il autorise aussi le coup « éclair » : mauvais pour sa recherche courte, confirmé par sa recherche profonde.

Contre lui-même sans audace (200 parties), Audace 70 donne 13,0 coups surprenants par partie contre 9,3, et des sacrifices dans 22 % des parties contre 12 %, pour un coût d'environ 85 Elo. Le dosage est réglé à la main. Rien ne prouve encore que l'audace fait craquer davantage l'adversaire.

## Utilisation

```sh
./build.sh                       # Linux
./build-windows.sh               # Windows x64 et ARM64, avec Zig
./apprenti2                      # moteur UCI
./apprenti2 nuit -h 8 -dir cerveau   # auto-jeu, apprentissage, duel, garde le meilleur
./apprenti2 duel -a A.net -aa 70 -b B.net -n 200
```

Le mode nuit attend un fichier `cerveau/meilleur.net` (copie de `reseau/meilleur.net`). Options UCI : `Hash`, `Threads`, `Audace`, `Variete`, `Reseau`.

À utiliser contre quelqu'un qui sait qu'il joue une IA, jamais comme aide en partie.
