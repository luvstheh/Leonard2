@echo off
chcp 65001 >nul
cd /d "%~dp0"
echo === Installation du bot Apprenti ===
where py >nul 2>nul && (set PY=py) || (set PY=python)
%PY% --version >nul 2>nul || (echo Python n'est pas installe. Installe-le depuis https://www.python.org/downloads/ en cochant "Add python.exe to PATH", puis relance ce fichier. & pause & exit /b 1)
if not exist lichess-bot (
  echo Telechargement de lichess-bot...
  powershell -NoProfile -Command "Invoke-WebRequest https://github.com/lichess-bot-devs/lichess-bot/archive/refs/heads/master.zip -OutFile lb.zip; Expand-Archive lb.zip -DestinationPath .; Rename-Item lichess-bot-master lichess-bot; Remove-Item lb.zip"
)
%PY% -m pip install --upgrade -r lichess-bot\requirements.txt || (echo Echec de l'installation des modules Python. & pause & exit /b 1)
if not exist lichess-bot\engines mkdir lichess-bot\engines
copy /y moteur.exe lichess-bot\engines\moteur.exe >nul
copy /y config.yml lichess-bot\config.yml >nul
echo.
echo Installation terminee. Etape suivante : 2_activer_compte_bot.bat (une seule fois).
pause
