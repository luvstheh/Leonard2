@echo off
chcp 65001 >nul
cd /d "%~dp0lichess-bot"
copy /y ..\config.yml config.yml >nul
copy /y ..\moteur.exe engines\moteur.exe >nul
echo === Apprenti en ligne sur Lichess ===
echo Laisse cette fenetre ouverte : le bot joue tant qu'elle est ouverte. Ctrl+C pour l'arreter.
set /p LICHESS_BOT_TOKEN=Colle ta cle Lichess puis Entree : 
where py >nul 2>nul && (set PY=py) || (set PY=python)
%PY% lichess-bot.py
pause
