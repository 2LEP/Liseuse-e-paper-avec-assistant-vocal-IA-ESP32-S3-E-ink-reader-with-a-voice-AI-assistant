@echo off
cd /d "%~dp0"
if "%~1"=="" (
  echo Glisse un fichier .epub ou .txt sur ce fichier .bat pour le convertir.
  pause
  exit /b
)
venv\Scripts\python convertir_livre.py %*
