# Apprenti, bot d'échecs

Moteur d'échecs fait maison (Rust) qui a appris seul en jouant, style « Audace ».
Ce dépôt construit automatiquement la version Windows et la publie dans **Releases → latest** (`apprenti-bot-windows.zip`).

Le zip contient le moteur, la config `lichess-bot` (humains de 1700 à 2400 seulement, blitz/rapide/classique, pas de bots) et trois fichiers à lancer dans l'ordre :
1. `1_installer.bat`
2. `2_activer_compte_bot.bat` (une seule fois, définitif)
3. `3_lancer_bot.bat`

La clé Lichess n'est jamais enregistrée : on la colle à chaque lancement.
