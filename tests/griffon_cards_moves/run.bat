@echo off
rem GRIFFON : lance le banc d'essai des cartes
rem   run.bat <copie.starc> [cas] [suffixe]
rem   cas : vide = mode complet, sinon debut | fin | milieu | acte | deux
rem   Toujours sur une COPIE de projet : le fichier est ouvert en lecture seule.
set ROOT=%~dp0..\..
cd /d %ROOT%\src\_build
set QT_QPA_PLATFORM=offscreen
set QT_QPA_FONTDIR=C:\Windows\Fonts
set QT_QPA_PLATFORM_PLUGIN_PATH=I:\Qt\6.11.2\msvc2022_64\plugins\platforms
set OUT=%~dp1
"%ROOT%\src\_build\tst_griffon_cards_moves.exe" "%~1" "%ROOT%\src\_build\plugins" "%OUT%" %2 > "%OUT%resultat_%3.txt" 2>&1
echo EXIT=%errorlevel% >> "%OUT%resultat_%3.txt"
