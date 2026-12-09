# Documentation technique

Comment le programme est construit, pour qui veut le comprendre, le modifier ou l'adapter à une autre carte.

[← Retour au README](../README.md)

---

## Brochage de la carte

Toutes les broches sont définies dans `Verso/config.h` (modèle : `config.example.h`).

| Fonction | Broches (GPIO) |
|---|---|
| Écran e-paper (SPI) | BUSY 3 · DC 9 · CS 10 · SCLK 11 · MOSI 12 · RST 46 |
| Bus I2C | SDA 41 · SCL 42 |
| Audio I2S | MCLK 13 · BCLK 14 · LRCK 47 · sortie vers le codec 48 · entrée micro 21 |
| Amplificateur du haut-parleur | 39 |
| Carte microSD (SD_MMC 4 bits) | CLK 16 · CMD 17 · D0 15 · D1 7 · D2 8 · D3 18 |
| Molette | haut 4 · appui 5 · bas 6 |
| Bouton BOOT (bouton du bas) | 0 |
| Bouton PWR (bouton du haut) | non relié à un GPIO : lu par la puce d'alimentation en I2C |

### Composants I2C

| Adresse | Composant | Usage |
|---|---|---|
| `0x18` | ES8311 | Codec audio (haut-parleur et micro), initialisé registre par registre |
| `0x34` | Puce de gestion d'alimentation (type AXP2101) | Alimentations, batterie, USB, bouton PWR, extinction |
| `0x6B` / `0x6A` | QMI8658 | Accéléromètre et gyroscope (rotation automatique, niveau à bulle) |
| `0x70` | SHTC3 | Température et humidité intérieures (application Météo) |

Registres de la puce d'alimentation utilisés :

| Registre | Usage |
|---|---|
| `0x90` | Activation des sorties LDO (bits 0 à 2) |
| `0xA4` | Pourcentage de batterie |
| `0x00` bit 5 | Câble USB branché |
| `0x10` bit 0 | Extinction complète |
| `0x41` / `0x49` | Activation et lecture de l'interruption du bouton PWR (bit 1 : appui) |

---

## Environnement de compilation

- Arduino IDE 2 et le paquet *esp32 by Espressif Systems* 3.x.
- Carte **ESP32S3 Dev Module**, USB CDC On Boot activé, flash 16 Mo,
  partition *16M Flash (3MB APP/9.9MB FATFS)*, **PSRAM OPI** obligatoire.
- Bibliothèques : GxEPD2 (classe `GxEPD2_397_GDEM0397T81`), U8g2_for_Adafruit_GFX.
  Les autres (`ESP_I2S`, `SD_MMC`, `Preferences`, `HTTPClient`, `WiFiClientSecure`) sont fournies avec le paquet ESP32.
- Optionnel : `minimp3.h`, détecté automatiquement avec `__has_include`.

Deux garde-fous arrêtent la compilation avec un message clair : `config.h` absent, ou PSRAM non activée.

---

## Organisation du programme

Le sketch est découpé en fichiers d'en-tête inclus dans cet ordre : `Verso.ino` → `appareil.h` → `ui.h`
(qui inclut `config.h`, `langue.h`, `logo.h`, `audio.h`, `pagineur.h`, `enligne.h`) → `reseau.h` → `extras.h` → `applis.h`
(qui inclut `jeux.h` et `applis2.h`).

| Fichier | Contenu |
|---|---|
| `appareil.h` | `demarrerAppareil()` : cause du réveil, broches, alimentation, réglages, Wi-Fi, heure (NTP), écran, logo, son, carte SD, choix de la langue et tutoriel au premier allumage, reprise du livre. `boucleAppareil()` affiche l'accueil. |
| `logo.h`, `bienvenue.h` | Logo 2LEP et écran de bienvenue, en images 1 bit par pixel (1 = noir). |
| `langue.h` | Table des traductions français → anglais et fonction `tr()`. |
| `ui.h` | Écran et polices, barre d'état, icônes dessinées en code, lecture des boutons, attente centrale, listes, visionneuse de texte, réglage de nombre, clavier, veille. |
| `audio.h` | Puce d'alimentation, codec ES8311, volume, ampli, lecture et enregistrement 16 kHz mono 16 bits, bips, son d'allumage synthétisé. |
| `pagineur.h` | C++ pur : décodage UTF-8, remplacement des caractères absents des polices, découpe en lignes et en pages, recherche sans accents. |
| `enligne.h` | C++ pur : petit lecteur JSON, en-tête WAV, textes et icônes météo, calculs de dates. |
| `reseau.h` | Wi-Fi et réseaux mémorisés, application Réseau, appels à Groq, dialogue avec le serveur maison, question vocale. |
| `extras.h` | Statistiques de lecture, marque-pages, minuteur (conservé en veille), capteur de mouvement et rotation automatique. |
| `applis.h` | Livres et lecteur, lecteur audio (tâche de fond), carte SD insérée/retirée, Fichiers, Assistant, Météo, Calendrier, Alarmes, Réglages, commandes vocales, raccourcis, accueil. |
| `applis2.h` | Minuteur et chronomètre, Dictaphone, Notes dictées, Statistiques, Niveau, tutoriel. |
| `jeux.h` | Morpion, Puissance 4 (la liseuse gagne si elle peut, bloque sinon, évite les coups dangereux et préfère le centre), Memory, Pierre-feuille-ciseaux, Pendu. |

### Principe : des boucles imbriquées

Chaque écran est une fonction qui contient sa propre boucle : elle dessine, attend une commande, réagit, et revient
à l'écran précédent par un simple `return`. Il n'y a pas de machine à états globale : la pile d'appels sert d'historique
de navigation, et le bouton du bas (« retour ») correspond à un `return`.

Toutes les attentes passent par `attendreTouche()`, qui pendant ce temps :

- traite les raccourcis du bouton du bas (assistant, note dictée, dictaphone) ;
- fait sonner les alarmes et le minuteur ;
- détecte l'insertion ou le retrait de la carte SD ;
- applique la rotation automatique ;
- coupe l'alimentation de l'écran après 20 s d'inactivité, puis met la carte en veille profonde après le délai réglé.

Les commandes sont représentées par l'énumération `Touche` :
`T_HAUT`, `T_BAS`, `T_OK`, `T_RETOUR`, `T_PARLER` (bas maintenu), `T_MENU` (bas, deux appuis),
`T_VEILLE` (haut, deux appuis), `T_RAFRAICHIR`.

### Affichage

- Rafraîchissement partiel pour la navigation, complet toutes les `PAGES_AVANT_NETTOYAGE` pages pour effacer
  les traces de l'encre électronique.
- Texte avec U8g2 (polices Helvetica, accents compris). La largeur de chaque caractère est mesurée par son avance
  réelle, avec une marge de sécurité à droite.
- Le livre entier est chargé en PSRAM (6 Mo maximum) puis découpé en pages.

### Audio

- Codec ES8311 configuré à la main, I2S à 16 kHz, mono, 16 bits.
- Le lecteur audio tourne dans une tâche FreeRTOS séparée (WAV et MP3), avec rééchantillonnage logiciel
  vers 16 kHz.
- Le volume ne peut pas descendre sous un minimum au démarrage, et l'alarme force un volume élevé.

### Veille profonde

- Réveil par la molette ou le bouton BOOT (GPIO 0, 4, 5, 6, sur niveau bas) et par minuterie pour les alarmes
  et le minuteur.
- La broche de l'ampli est maintenue pendant la veille pour éviter les bruits.
- Le bouton PWR ne peut pas réveiller la carte : il n'est pas relié à une broche capable de le faire.

### Réglages enregistrés

Les réglages sont stockés dans la mémoire flash avec `Preferences` (espace de noms `enigma`, nom interne conservé pour garder les réglages des anciennes versions) :

| Clé | Contenu |
|---|---|
| `langue` | Langue de l'interface (0 = français, 1 = anglais) |
| `taille`, `veille`, `volume` | Taille du texte, délai de veille, volume |
| `son_dem`, `rot_auto`, `resume`, `raccourci` | Son d'allumage, rotation auto, résumé à l'ouverture, raccourci du bouton du bas |
| `tuto_vu` | Tutoriel déjà vu |
| `wifi_s`, `wifi_p`, `kn`, `ks<n>`, `kp<n>` | Wi-Fi choisi et réseaux mémorisés |
| `reprise`, `dernier`, `m<hash>` | Livre à rouvrir, dernier livre, marque-pages par livre |
| `alarmes`, `al_fait`, `stats` | Alarmes, dernière alarme sonnée, statistiques de lecture |
| `imu_axe`, `imu_signe`, `niv_tour`, `niv_miroir` | Calibrage du capteur de mouvement et du niveau |
| `dict_n` | Compteur des enregistrements du dictaphone |

### Traductions

Les textes sont écrits en français dans le code, entourés de `tr("...")`. En anglais, `tr()` cherche le texte dans
la table de `langue.h` (recherche par empreinte FNV-1a, calculée une fois) et renvoie la traduction ; un texte absent
de la table reste en français. Les fonctions de dessin (`ecrire`, `largeurTexte`, `tronquer`) passent aussi par
`tr()`, ce qui traduit automatiquement les textes des tables (noms des applications, tailles, jours, mois, météo).
Le texte des livres est dessiné avec `ecrireBrut()`, qui ne traduit jamais.

Pour corriger une traduction, modifier la ligne anglaise dans `langue.h`. Pour ajouter un texte : l'écrire en
français dans le code avec `tr("...")`, puis ajouter la paire `{"français", "English"}` dans la table.
Les formats de `snprintf` (`%d`, `%s`…) doivent être identiques dans les deux langues.

Les listes sans équivalent mot à mot (initiales des jours, mots du pendu) utilisent `SELON_LANGUE(fr, en)`.

### Carte microSD

| Dossier | Contenu |
|---|---|
| `livres/` | Livres `.txt` (UTF-8 conseillé) |
| `musique/` | Sons `.mp3` et `.wav` |
| `dictaphone/` | Enregistrements WAV, nommés par date et heure |
| `notes/notes.txt` | Notes dictées |

---

## Intelligence artificielle

### Mode 1 : Groq, directement depuis la liseuse

1. Le son (WAV 16 kHz) est envoyé en `multipart/form-data` à
   `https://api.groq.com/openai/v1/audio/transcriptions` (modèle `whisper-large-v3-turbo`).
   La langue de reconnaissance (`fr` ou `en`) suit le réglage Langue.
2. Le texte obtenu, le titre du livre et le passage affiché sont envoyés à
   `https://api.groq.com/openai/v1/chat/completions` (modèle `openai/gpt-oss-120b`).
3. La réponse JSON est lue par un petit analyseur écrit pour l'occasion (pas de bibliothèque JSON).

### Mode 2 : serveur maison

Le serveur (`serveur_pc/serveur_2lep.py`) n'utilise que la bibliothèque standard de Python pour la partie web.
Les traitements longs se font en arrière-plan : la liseuse reçoit tout de suite `202 bien recu`, puis vient
chercher le résultat toutes les 2 secondes sur `/reponse`.

| Méthode et chemin | Corps envoyé | Réponse |
|---|---|---|
| `GET /ping` | – | `ok` |
| `POST /question` | Passage du livre (longueur dans `X-Ctx-Len`) suivi du son PCM ; en-têtes `X-Livre`, `X-Consignes`, `X-Langue` | `202`, puis résultat sur `/reponse` |
| `GET /reponse` | – | `202` en cours · `200` texte de la réponse · `500` erreur |
| `GET /audio` | – | Réponse parlée en PCM 16 kHz (ou `204` si désactivée) |
| `POST /voix` | Texte d'une page | Voix en PCM 16 kHz (lecture à voix haute) |
| `POST /transcrire` | Son PCM | Texte transcrit (notes dictées) |
| `POST /demande` | Texte ; consignes dans `X-Consignes` | `202`, puis résultat sur `/reponse` (résumé « Où j'en étais ? ») |

L'en-tête `X-Langue` (`fr` ou `en`), envoyé sur `/question`, `/demande`, `/transcrire` et `/voix`, choisit la langue
de la reconnaissance vocale, des consignes de l'IA et de la voix. Pour `/voix`, la voix suit la langue du texte du livre.

Chaîne de traitement : faster-whisper (voix → texte) → Ollama ou Claude (réponse) → edge-tts (texte → voix)
→ décodage en PCM avec PyAV.

### Commandes vocales

La liseuse ajoute aux consignes de l'IA la liste des actions possibles, des livres et des morceaux présents.
Quand la demande correspond à une action, l'IA répond par une seule ligne, que `executerAction()` exécute :

| Ligne renvoyée par l'IA | Effet |
|---|---|
| `ACTION: ALARME HH:MM UNEFOIS` | Règle une alarme (`QUOTIDIEN`, `SEMAINE`, `WEEKEND` possibles) |
| `ACTION: LIVRE n` | Ouvre le livre numéro n |
| `ACTION: MUSIQUE n` | Joue le morceau numéro n |
| `ACTION: APPLI nom` | Ouvre une application |
| `ACTION: JEU nom` | Lance un jeu |
| `ACTION: VOLUME n` | Règle le volume (0 à 100) |
| `ACTION: LIREVOIX` | Lit le livre ouvert à voix haute |
| `ACTION: RESUME` | Résume ce qui a été lu (« Où j'en étais ? ») |
| `ACTION: MINUTEUR n` | Lance un minuteur de n minutes |

---

## Vérifications

Chaque version est vérifiée sur ordinateur avant publication :

- compilation de tout le programme contre des versions simulées des bibliothèques Arduino (aucune erreur ni
  avertissement) ;
- tests des parties en C++ pur (`pagineur.h`, `enligne.h`) : mise en page, JSON, météo, coordonnées, recherche ;
- simulateur d'écran qui exécute les vraies fonctions de dessin et produit les images de `docs/images` ;
- tests automatiques des commandes vocales et de l'IA du Puissance 4.

Ces outils ne sont pas encore inclus dans le dépôt. Ils ne remplacent pas un essai sur la carte : le son, les
capteurs et la veille ne peuvent être validés que sur le vrai matériel.
