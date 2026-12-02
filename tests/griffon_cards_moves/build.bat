@echo off
rem GRIFFON : compile le banc d'essai des cartes (adapter les chemins de MSVC et Qt)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set PATH=I:\Qt\6.11.2\msvc2022_64\bin;%PATH%
cd /d %~dp0
qmake griffon_cards_moves.pro CONFIG+=release || exit /b 1
nmake || exit /b 1
