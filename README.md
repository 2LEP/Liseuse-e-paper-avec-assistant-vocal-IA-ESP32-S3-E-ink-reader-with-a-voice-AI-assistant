<p align="center">
  <img src="docs/images/bienvenue.png" alt="2LEP Verso" width="240">
</p>

<h1 align="center">2LEP Verso</h1>

<p align="center">
  <b>Liseuse à encre électronique avec assistant vocal IA</b><br>
  <i>E-ink e-reader with a voice AI assistant</i>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/plateforme-ESP32--S3-blue" alt="ESP32-S3">
  <img src="https://img.shields.io/badge/écran-e--paper%203.97%22-black" alt="e-paper 3.97">
  <img src="https://img.shields.io/badge/version-5.0-green" alt="version 5.0">
  <img src="https://img.shields.io/badge/langues-FR%20%7C%20EN-orange" alt="FR | EN">
  <img src="https://img.shields.io/badge/licence-MIT-lightgrey" alt="MIT">
</p>

**Français** · [English](#english)

La 2LEP Verso transforme la carte **Waveshare ESP32-S3-ePaper-3.97** en liseuse complète, avec un assistant à qui
l'on parle : on maintient un bouton, on pose une question sur la page affichée (« que veut dire ce mot ? »,
« qui est ce personnage ? »), et la réponse s'affiche. L'appareil propose aussi 17 applications : météo, réveil,
lecteur audio, dictaphone, notes dictées, jeux, statistiques de lecture, etc.

L'interface existe en **français et en anglais**, au choix dans les Réglages. L'IA est gratuite : en ligne avec Groq
(sans PC), ou sur un serveur à la maison (PC ou Raspberry Pi) avec Ollama.

![Aperçu des écrans](docs/images/galerie.png)

---

## Sommaire

- [Fonctionnalités](#fonctionnalités)
- [Matériel et boîtier](#matériel-et-boîtier)
- [Les commandes](#les-commandes)
- [Premier démarrage](#premier-démarrage)
- [Installation rapide](#installation-rapide)
- [Les trois façons de faire tourner l'IA](#les-trois-façons-de-faire-tourner-lia)
- [Organisation du dépôt](#organisation-du-dépôt)
- [État du projet](#état-du-projet)
- [Feuille de route](#feuille-de-route)
- [Crédits et licence](#crédits-et-licence)
- [English](#english)

Documentation détaillée : [guide d'utilisation](docs/GUIDE.md) · [documentation technique](docs/TECHNIQUE.md) · [historique des versions](CHANGELOG.md)

---

## Fonctionnalités

### Lecture

- Livres au format `.txt` lus depuis la carte microSD (convertisseur EPUB → TXT fourni).
- Mise en page automatique, 4 tailles de texte, accents gérés.
- Pourcentage lu, reprise à la bonne page même après une coupure de courant.
- Jusqu'à 8 marque-pages par livre et recherche dans le livre (sans tenir compte des accents ni des majuscules).
- **« Où j'en étais ? »** : l'IA résume les dernières pages lues avant de reprendre.
- **Lecture à voix haute** avec passage automatique à la page suivante ; la voix (française ou anglaise) est choisie
  d'après la langue du livre.
- Statistiques : pages et temps de lecture par jour, rythme, date de fin estimée.

### Assistant vocal

- Bouton maintenu → on parle → la réponse s'affiche (et est lue à voix haute avec le serveur maison).
- L'IA reçoit le passage affiché : elle peut expliquer un mot, un personnage, un contexte historique,
  sans dévoiler la suite du livre.
- Elle écoute et répond dans la langue choisie sur l'appareil (français ou anglais).
- **Commandes vocales** : « mets un réveil à 7 h 30 », « ouvre le livre… », « lance le morpion »,
  « mets un minuteur de 10 minutes », « monte le volume »…

### Applications

| | | |
|---|---|---|
| 📚 Livres | 💬 Assistant IA | 🌤️ Météo (4 jours) |
| 📅 Calendrier | 🎵 Audio (MP3 / WAV) | ⏰ Alarme (4 alarmes, répétitions) |
| ⏳ Minuteur et chronomètre | 🎙️ Dictaphone | 📝 Notes dictées par l'IA |
| 📊 Statistiques | 🎲 Jeux (5 jeux) | 📁 Fichiers (explorateur SD) |
| 🫧 Niveau à bulle | 📶 Réseau (scan et connexion Wi-Fi) | ⚙️ Réglages |
| 🌙 Veille | ⏻ Éteindre | |

Jeux : morpion et Puissance 4 (contre la liseuse ou à deux), Memory, Pierre-feuille-ciseaux, Pendu
(mots français ou anglais selon la langue).

### Système

- Écran de bienvenue « Verso » à chaque allumage, juste après le logo.
- Interface en **français ou en anglais** : choix au premier allumage, modifiable dans Réglages > Langue.
- Écran d'accueil à icônes avec barre d'état (heure, Wi-Fi, batterie).
- Tutoriel au premier allumage, que l'on peut revoir dans les Réglages.
- Son d'allumage synthétisé par l'appareil (désactivable).
- Veille profonde avec le logo affiché ; les alarmes et le minuteur réveillent l'appareil.
- Écran « carte microSD insérée / retirée ».
- Rotation automatique de l'écran grâce au capteur de mouvement.

<details>
<summary><b>Plus de captures d'écran</b></summary>

| Accueil (page 2) | Accueil (page 3) | Bibliothèque |
|---|---|---|
| ![](docs/images/accueil2.png) | ![](docs/images/accueil3.png) | ![](docs/images/livres.png) |

| Alarmes | Calendrier | Statistiques |
|---|---|---|
| ![](docs/images/alarmes.png) | ![](docs/images/calendrier.png) | ![](docs/images/stats.png) |

| Jeux | Morpion | Pendu |
|---|---|---|
| ![](docs/images/jeux.png) | ![](docs/images/morpion2.png) | ![](docs/images/pendu.png) |

| Choix de la langue | Réglages | Tutoriel |
|---|---|---|
| ![](docs/images/langue.png) | ![](docs/images/reglages.png) | ![](docs/images/tuto1.png) |

Ces images sont produites par un simulateur d'écran sur ordinateur : le rendu réel sur l'encre électronique peut
légèrement différer (polices, espacements).

</details>

---

## Matériel et boîtier

### Où acheter la carte

La carte se commande directement chez Waveshare :
**[ESP32-S3-ePaper-3.97 sur waveshare.com](https://www.waveshare.com/esp32-s3-epaper-3.97.htm)**
(documentation : [docs.waveshare.com/ESP32-S3-ePaper-3.97](https://docs.waveshare.com/ESP32-S3-ePaper-3.97)).

| Version | Référence (SKU) | Remarque |
|---|---|---|
| ESP32-S3-ePaper-3.97 | 33552 | La carte seule |
| ESP32-S3-ePaper-3.97-EN | 33810 | Variante de la carte |
| ESP32-S3-ePaper-3.97-Kit | 33811 | Kit de base : batterie, câble USB, carte microSD 16 Go et lecteur de carte |

Vérifie sur la page produit le contenu exact de chaque version (batterie, haut-parleur) avant de commander.

### Ce qu'il faut en plus

| Élément | Détail |
|---|---|
| Haut-parleur | 8 Ω, 1 W, à brancher sur la carte (indispensable pour le son et les alarmes) |
| Batterie | LiPo 3,7 V avec connecteur MX1.25 (pour l'utiliser sans câble) |
| Carte microSD | Formatée en FAT32, 32 Go ou moins de préférence |
| Câble USB-C | Un câble qui transporte les **données** (pour envoyer le programme) |
| Optionnel | Un PC ou un Raspberry Pi 4/5 pour le serveur IA maison |

### Caractéristiques de la carte

| Élément | Détail |
|---|---|
| Processeur | ESP32-S3 (module ESP32-S3-WROOM-1-N16R8 : 16 Mo de flash, 8 Mo de PSRAM), Wi-Fi et Bluetooth |
| Écran | E-paper 3,97 pouces, 800 × 480, noir et blanc |
| Audio | Codec ES8311, micro intégré, sortie haut-parleur |
| Capteurs | QMI8658 (accéléromètre et gyroscope), SHTC3 (température et humidité) |
| Commandes | Molette 3 directions, bouton PWR, bouton BOOT |
| Alimentation | Puce de gestion d'alimentation et de batterie intégrée |

La carte n'a pas de magnétomètre : une boussole n'est donc pas possible sans module supplémentaire.

### Boîtier imprimé en 3D

<!-- À COMPLÉTER : nom, auteur et lien du modèle 3D utilisé -->
Le boîtier utilisé pour ce projet est un modèle imprimé en 3D : **(https://makerworld.com/fr/models/3180226-folloup#profileId-3596844)**.

---

## Les commandes

| Commande | Un appui | Deux appuis rapides | Appui maintenu |
|---|---|---|---|
| **Molette** | Haut / bas : se déplacer · Appui : valider | – | – |
| **Bouton du haut** (PWR) | Valider | Mise en veille (logo affiché) | Allumer / éteindre (géré par la carte) |
| **Bouton du bas** (BOOT) | Retour | Menu note dictée / dictaphone | Raccourci au choix : Assistant IA, Note dictée ou Dictaphone |

Pour réveiller l'appareil : la molette ou le bouton du bas.

---

## Premier démarrage

Au tout premier allumage, la liseuse guide l'utilisateur pas à pas :

| 1. Logo | 2. Bienvenue | 3. Langue | 4. Guide |
|---|---|---|---|
| ![](docs/images/veille.png) | ![](docs/images/bienvenue.png) | ![](docs/images/langue.png) | ![](docs/images/tuto1.png) |
| Logo 2LEP | Page « Verso » (4 s, un appui pour passer) | Français ou English | 8 écrans : commandes, accueil, lecture, assistant, Wi-Fi, veille |

Aux allumages suivants : logo, page Verso, puis directement l'accueil (ou le livre en cours, à la bonne page).
La langue se change dans **Réglages > Langue** et le guide se revoit dans **Réglages > Revoir le tutoriel**.

---

## Installation rapide

Le [guide d'utilisation](docs/GUIDE.md) détaille chaque étape pour un débutant complet.

1. **Arduino IDE 2** : installe le paquet de cartes *esp32 by Espressif Systems* (3.x) et les bibliothèques
   **GxEPD2** (1.6.5 ou plus) et **U8g2_for_Adafruit_GFX**.
2. **Configuration** : dans le dossier `Verso/`, copie `config.example.h` en **`config.h`** et remplis-le
   (Wi-Fi, mode d'IA, clé Groq, ville pour la météo).
3. **Réglages de carte** dans le menu *Outils* :

   | Réglage | Valeur |
   |---|---|
   | Carte | ESP32S3 Dev Module |
   | USB CDC On Boot | Enabled |
   | Flash Size | 16MB (128Mb) |
   | Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
   | PSRAM | **OPI PSRAM** (obligatoire) |

4. Ouvre `Verso/Verso.ino` et **téléverse**.
5. Au premier allumage, choisis la langue, puis suis le tutoriel.
6. Sur la carte microSD (FAT32), crée un dossier `livres` et copie-y des fichiers `.txt`.

Optionnel : pour lire les MP3, ajoute le décodeur libre [minimp3](https://github.com/lieff/minimp3) dans `Verso/` :

```bash
curl -L -o Verso/minimp3.h https://raw.githubusercontent.com/lieff/minimp3/master/minimp3.h
```

---

## Les trois façons de faire tourner l'IA

| | **En ligne (Groq)** | **Serveur sur PC** | **Serveur sur Raspberry Pi** |
|---|---|---|---|
| `MODE_IA` dans `config.h` | `1` | `2` | `2` |
| Coût | Gratuit (avec des limites quotidiennes) | Gratuit | Gratuit |
| Ordinateur allumé | Non | Oui | Le Raspberry, en permanence |
| Reconnaissance vocale | Whisper (Groq) | faster-whisper, en local | faster-whisper, en local |
| Modèle de langage | `openai/gpt-oss-120b` | Ollama `gemma3:4b` (ou Claude, payant) | Ollama `gemma3:1b` |
| Réponse lue à voix haute | Non (texte seulement) | Oui (edge-tts) | Oui (edge-tts) |
| Délai d'une réponse (environ) | quelques secondes | 5 à 15 s | 30 s à 2 min |
| Vie privée | Voix et passage envoyés à Groq | Tout reste chez soi, sauf la synthèse vocale | Pareil que sur PC |

Le serveur maison (`serveur_pc/serveur_2lep.py`) s'installe par double-clic sous Windows, avec un script automatique
sur Raspberry Pi, et en trois commandes sous Linux et Mac.

---

## Organisation du dépôt

```
2lep-verso/
├── Verso/             Programme de la liseuse (sketch Arduino)
│   ├── Verso.ino      Point d'entrée
│   ├── config.example.h     Modèle de configuration → à copier en config.h
│   ├── appareil.h           Démarrage et boucle principale
│   ├── ui.h                 Écran, boutons, barre d'état, icônes, listes, clavier, veille
│   ├── langue.h             Traductions français → anglais
│   ├── applis.h             Livres, audio, fichiers, météo, calendrier, alarmes, réglages, accueil
│   ├── applis2.h            Minuteur, dictaphone, notes, statistiques, niveau, tutoriel
│   ├── jeux.h               Les cinq jeux
│   ├── reseau.h             Wi-Fi, IA en ligne (Groq) et serveur maison
│   ├── audio.h              Codec ES8311, haut-parleur, micro, alimentation
│   ├── extras.h             Statistiques, marque-pages, minuteur, capteur de mouvement
│   ├── pagineur.h           Découpe du texte en pages (C++ pur, testable sur PC)
│   ├── enligne.h            Petit lecteur JSON, WAV, météo, dates (C++ pur)
│   ├── logo.h               Logo 2LEP affiché au démarrage et en veille
│   └── bienvenue.h          Écran de bienvenue « Verso » (à chaque allumage)
├── serveur_pc/              Serveur IA maison (Python)
│   ├── serveur_2lep.py      Le serveur
│   ├── convertir_livre.py   EPUB / TXT → TXT propre pour la liseuse
│   ├── convertir_audio.py   Conversion de sons
│   ├── installer_raspberry.sh
│   ├── 1_installer.bat, 2_lancer_serveur.bat, 3_convertir_livre.bat   (Windows)
│   └── requirements.txt
└── docs/
    ├── GUIDE.md             Guide d'utilisation pas à pas
    ├── TECHNIQUE.md         Brochage, architecture, protocoles, traductions
    └── images/              Captures d'écran
```

---

## État du projet

Projet personnel en cours de développement. Le programme compile et ses parties « pures » (mise en page, lecteur
JSON, météo, commandes vocales, IA des jeux) sont testées sur ordinateur, et chaque écran est vérifié dans un
simulateur, en français et en anglais. Certaines parties dépendent du matériel et restent à valider sur la vraie carte :

| Partie | État |
|---|---|
| Affichage, accueil, menus, lecture de livres | Utilisé sur l'appareil |
| Wi-Fi, connexion au serveur maison | Utilisé sur l'appareil |
| Alarmes | Se déclenchent, mais sans son pour l'instant |
| Haut-parleur et micro | À valider (silence total signalé, cause en cours de recherche) |
| IA en ligne (Groq), météo | À valider (une erreur 400 de la météo a été signalée) |
| Bouton du haut (lu via la puce d'alimentation), veille profonde | À valider |
| Rotation automatique, niveau à bulle | À valider |
| Interface anglaise, jeux, tutoriel, applications ajoutées en 4.x et 5.0 | Vérifiés au simulateur |
| Lecture MP3 | Nécessite `minimp3.h` |

Les retours sont les bienvenus : ouvrez une *issue* en joignant les lignes de **Réglages > Infos système**.

---

## Feuille de route

- [x] Interface en français et en anglais
- [ ] Synthèse vocale en ligne sans serveur maison
- [ ] Lecture directe des fichiers EPUB sur l'appareil
- [ ] Boussole avec un module magnétomètre externe
- [ ] Polices plus grandes et police à empattements pour la lecture

---

## Crédits et licence

Créé par **William Delépine** — **2LEP**.

Le code est publié sous licence [MIT](LICENSE). Le nom et le logo 2LEP (`Verso/logo.h`, `docs/images`) ne sont
pas couverts par cette licence et restent la propriété de leur auteur.

Bibliothèques et services utilisés :
[GxEPD2](https://github.com/ZinggJM/GxEPD2) ·
[U8g2_for_Adafruit_GFX](https://github.com/olikraus/U8g2_for_Adafruit_GFX) ·
[Arduino-ESP32](https://github.com/espressif/arduino-esp32) ·
[minimp3](https://github.com/lieff/minimp3) ·
[faster-whisper](https://github.com/SYSTRAN/faster-whisper) ·
[Ollama](https://ollama.com) ·
[edge-tts](https://github.com/rany2/edge-tts) ·
[Groq](https://console.groq.com) ·
[Open-Meteo](https://open-meteo.com)

---

## English

**2LEP Verso** turns the **Waveshare ESP32-S3-ePaper-3.97** board into a full e-book reader with a push-to-talk AI
assistant: hold a button, ask a question about the page on screen ("what does this word mean?", "who is this
character?"), and the answer appears. It also comes with 17 apps: weather, alarms, music player, voice recorder,
dictated notes, games, reading statistics, bubble level and more.

The interface is available in **English and French**: you choose at first start, and can change it any time in
Settings > Language. The assistant then listens and answers in English.

![Screens in English](docs/images/galerie_en.png)

### Highlights

- TXT books from microSD (EPUB → TXT converter included), 4 text sizes, resume after power loss, 8 bookmarks per
  book, search, reading statistics.
- "Where was I?": the AI summarizes the last pages you read. Read-aloud with automatic page turns.
- Voice commands: "set an alarm for 7:30", "open the book…", "start tic-tac-toe", "start a 10 minute timer"…
- Deep sleep with the logo on screen, alarms and timer wake the device, auto screen rotation.

### Where to buy

The board is sold by Waveshare: **[ESP32-S3-ePaper-3.97](https://www.waveshare.com/esp32-s3-epaper-3.97.htm)**
(SKU 33552 board, 33810 EN variant, 33811 kit). You also need an 8 Ω 1 W speaker, a 3.7 V LiPo battery with an
MX1.25 connector, a FAT32 microSD card and a USB-C data cable. Check the product page for what each version includes.

### Quick start

1. Arduino IDE 2 with *esp32 by Espressif Systems* 3.x, plus the **GxEPD2** and **U8g2_for_Adafruit_GFX** libraries.
2. In `Verso/`, copy `config.example.h` to `config.h` and fill it in (Wi-Fi, AI mode, Groq key, weather location).
3. Board settings: *ESP32S3 Dev Module*, USB CDC On Boot *Enabled*, Flash *16MB*,
   Partition *16M Flash (3MB APP/9.9MB FATFS)*, PSRAM **OPI PSRAM**.
4. Open `Verso/Verso.ino` and upload. At first start you get the 2LEP logo, the Verso welcome page, the language
   choice (pick English) and an 8-screen getting-started guide.
5. Put `.txt` books in a `livres` folder on the microSD card.

### AI options

| | Online (Groq) | Home server (PC) | Home server (Raspberry Pi) |
|---|---|---|---|
| `MODE_IA` | `1` | `2` | `2` |
| Cost | Free (daily limits) | Free | Free |
| Speech to text | Whisper on Groq | faster-whisper, local | faster-whisper, local |
| Language model | `openai/gpt-oss-120b` | Ollama `gemma3:4b` | Ollama `gemma3:1b` |
| Spoken answers | No | Yes (edge-tts) | Yes (edge-tts) |

The detailed guides ([GUIDE.md](docs/GUIDE.md), [TECHNIQUE.md](docs/TECHNIQUE.md)) are in French. Code comments are
in French too; the translation table lives in `Verso/langue.h`.

### License

Code under the [MIT License](LICENSE). The 2LEP name and logo are not covered by the license.
Created by **William Delépine** (2LEP).
