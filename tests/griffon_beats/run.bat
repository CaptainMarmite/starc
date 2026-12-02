@echo off
rem GRIFFON : lance le banc d'essai des beats
rem   run.bat <copie.starc> [suffixe]
rem   Toujours sur une COPIE de projet : le fichier est ouvert en lecture seule.
set ROOT=%~dp0..\..
cd /d %ROOT%\src\_build
set QT_QPA_PLATFORM=offscreen
set QT_QPA_FONTDIR=C:\Windows\Fonts
set QT_QPA_PLATFORM_PLUGIN_PATH=I:\Qt\6.11.2\msvc2022_64\plugins\platforms
set OUT=%~dp1
"%ROOT%\src\_build\tst_griffon_beats.exe" "%~1" "%ROOT%\src\_build\plugins" "%OUT%" > "%OUT%resultat_beats_%2.txt" 2>&1
echo EXIT=%errorlevel% >> "%OUT%resultat_beats_%2.txt"
