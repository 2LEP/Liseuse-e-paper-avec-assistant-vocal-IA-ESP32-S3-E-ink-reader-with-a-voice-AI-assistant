#!/bin/bash
# Installe le serveur 2LEP sur un Raspberry Pi (Raspberry Pi OS 64 bits) et le lance
# automatiquement a chaque demarrage.   Utilisation :   bash installer_raspberry.sh
set -e
cd "$(dirname "$0")"
DOSSIER="$(pwd)"

if [ "$(uname -m)" != "aarch64" ]; then
  echo "Il faut Raspberry Pi OS en version 64 bits (ici : $(uname -m))."
  exit 1
fi

echo "== 1/4 Outils de base =="
sudo apt-get update
sudo apt-get install -y python3-venv python3-pip curl

echo "== 2/4 Ollama (l'IA) et son modele leger =="
if ! command -v ollama >/dev/null; then
  curl -fsSL https://ollama.com/install.sh | sh
fi
ollama pull gemma3:1b

echo "== 3/4 Composants du serveur (long sur un Raspberry) =="
python3 -m venv venv
venv/bin/pip install --upgrade pip
venv/bin/pip install -r requirements.txt

echo "== 4/4 Demarrage automatique =="
sudo tee /etc/systemd/system/2lep-verso.service >/dev/null <<UNIT
[Unit]
Description=Serveur 2LEP (liseuse)
After=network-online.target ollama.service
Wants=network-online.target

[Service]
User=$USER
WorkingDirectory=$DOSSIER
ExecStart=$DOSSIER/venv/bin/python -u $DOSSIER/serveur_2lep.py
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
UNIT
sudo systemctl daemon-reload
sudo systemctl enable --now 2lep-verso.service

echo
echo "Termine. Le serveur tourne et redemarrera tout seul."
echo "Adresse a mettre dans config.h (SERVEUR_IP) : $(hostname -I | awk '{print $1}')"
echo "Pour voir ce que fait le serveur :  journalctl -u 2lep-verso -f"
