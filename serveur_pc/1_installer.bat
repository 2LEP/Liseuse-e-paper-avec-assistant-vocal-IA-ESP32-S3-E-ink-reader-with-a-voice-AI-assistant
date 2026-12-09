@echo off
cd /d "%~dp0"
echo Installation des composants (quelques minutes)...
python -m venv venv || goto erreur
venv\Scripts\python -m pip install --upgrade pip
venv\Scripts\python -m pip install -r requirements.txt || goto erreur
echo.
echo Installation terminee. Tu peux lancer 2_lancer_serveur.bat
pause
exit /b
:erreur
echo.
echo L installation a echoue. Verifie que Python est installe avec la case "Add python.exe to PATH" cochee.
pause
