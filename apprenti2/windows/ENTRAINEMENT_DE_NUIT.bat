@echo off
cd /d "%~dp0"
title Apprenti 2 - entrainement de nuit
if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" (set EXE=apprenti2-snapdragon.exe) else (set EXE=apprenti2-pc.exe)
if /i "%PROCESSOR_ARCHITEW6432%"=="ARM64" set EXE=apprenti2-snapdragon.exe
echo Branche le PC sur secteur et laisse cette fenetre ouverte.
echo Pour arreter : ferme la fenetre. Rien de deja appris n'est perdu.
echo.
set H=8
set /p H=Combien d'heures ? (Entree = 8) : 
%EXE% nuit -h %H% -dir cerveau
pause
