@echo off
chcp 65001 >nul
cd /d "%~dp0lichess-bot"
echo === Transformer ton NOUVEAU compte Lichess en compte BOT ===
echo ATTENTION : c'est definitif. Le compte ne pourra plus jamais jouer comme un humain.
echo Il doit s'agir d'un compte neuf, qui n'a encore joue aucune partie.
echo.
set /p OK=Tape OUI pour continuer : 
if /i not "%OK%"=="OUI" (echo Annule. & pause & exit /b 0)
set /p LICHESS_BOT_TOKEN=Colle ta cle Lichess (droit bot:play) puis Entree : 
where py >nul 2>nul && (set PY=py) || (set PY=python)
%PY% lichess-bot.py -u
pause
