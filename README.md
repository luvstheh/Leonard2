# Apprenti, bot d'échecs

Moteur d'échecs fait maison qui a appris seul en jouant, style « Audace ».

- **[Apprenti 2](apprenti2/)** (C++) : réseau de neurones de 1 593 640 paramètres, audace apprise, 97 % contre Stockfish bridé à 2500.
- **Apprenti 1** (Rust, dossier `moteur/`) : 816 paramètres. C'est encore lui que le bot Lichess ci-dessous utilise.

## Le bot Lichess

Ce dépôt construit automatiquement la version Windows et la publie dans **Releases → latest** (`apprenti-bot-windows.zip`).

Le zip contient le moteur, la config `lichess-bot` (humains de tous niveaux, blitz/rapide/classique, pas de bots) et trois fichiers à lancer dans l'ordre :
1. `1_installer.bat`
2. `2_activer_compte_bot.bat` (une seule fois, définitif)
3. `3_lancer_bot.bat`

La clé Lichess n'est jamais enregistrée : on la colle à chaque lancement.
