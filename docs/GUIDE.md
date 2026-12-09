# Guide d'utilisation de la 2LEP Verso

Pour la carte **Waveshare ESP32-S3-ePaper-3.97**. Ce guide part de zéro : suis les étapes dans l'ordre.

[← Retour au README](../README.md)

## Sommaire

1. [Comment ça marche](#comment-ça-marche)
2. [Ce qu'il te faut](#ce-quil-te-faut)
3. [Étape 1 : installer Arduino IDE](#étape-1--installer-arduino-ide)
4. [Étape 2 : configurer et envoyer le programme](#étape-2--configurer-et-envoyer-le-programme)
5. [Étape 3 : mettre des livres sur la carte SD](#étape-3--mettre-des-livres-sur-la-carte-sd)
6. [Étape 4 : choisir où tourne l'IA](#étape-4--choisir-où-tourne-lia)
7. [Utiliser la liseuse](#utiliser-la-liseuse)
8. [Les applications](#les-applications)
9. [Réglages avancés](#réglages-avancés)
10. [Dépannage](#dépannage)
11. [Vie privée](#vie-privée)

---

## Comment ça marche

La liseuse affiche les livres, gère les menus et les applications toute seule. Pour l'assistant vocal, elle enregistre
ta voix et l'envoie par Wi-Fi à une IA, de l'une de ces deux façons :

- **IA en ligne (Groq)** : la liseuse contacte directement Groq sur Internet. Aucun PC à laisser allumé.
- **Serveur maison** : un petit programme Python tourne sur ton PC ou sur un Raspberry Pi, sur le même Wi-Fi.
  Il transforme la voix en texte, interroge l'IA (Ollama, gratuite, sur ta machine) et renvoie une réponse parlée.

La lecture, les jeux, le réveil et la plupart des applications fonctionnent sans Wi-Fi.

## Ce qu'il te faut

- La carte, son haut-parleur branché, et un câble USB-C **qui transporte les données** (certains câbles ne font que charger).
- Une carte microSD formatée en **FAT32** (32 Go ou moins de préférence).
- Un Wi-Fi en **2,4 GHz** (la carte ne voit pas le 5 GHz).
- Un ordinateur pour envoyer le programme (Windows, Mac ou Linux).
- Rien à payer : l'IA en ligne Groq a une offre gratuite, et le serveur maison utilise des modèles gratuits.

---

## Étape 1 : installer Arduino IDE

1. Télécharge et installe **Arduino IDE 2** : https://www.arduino.cc/en/software/
2. Menu **Outils > Carte > Gestionnaire de cartes** : cherche `esp32` et installe
   **« esp32 by Espressif Systems »** (version 3.2 ou plus récente). C'est long, c'est normal.
3. Menu **Outils > Gérer les bibliothèques** : installe ces deux bibliothèques (accepte les dépendances si on te le propose) :
   - **GxEPD2** (de Jean-Marc Zingg), version 1.6.5 ou plus récente
   - **U8g2_for_Adafruit_GFX** (de oliver)

> **Linux en Flatpak (Bazzite, Fedora Silverblue…)** : l'IDE ne voit pas tous les disques. Place le projet dans
> `~/Arduino/Verso` et, si l'envoi est refusé sur `/dev/ttyACM0`, ajoute ton utilisateur au groupe `dialout`.

## Étape 2 : configurer et envoyer le programme

1. Télécharge ce dépôt (bouton vert **Code > Download ZIP** sur GitHub) et décompresse-le.
   Copie le dossier `Verso` dans ton dossier de croquis Arduino (souvent `Documents/Arduino` ou `~/Arduino`).
2. Dans le dossier `Verso`, **copie `config.example.h` et renomme la copie en `config.h`**.
3. Ouvre `Verso/Verso.ino` dans Arduino IDE, puis l'onglet **config.h**, et remplis (garde les guillemets) :
   - `WIFI_NOM` et `WIFI_MDP` : ton Wi-Fi.
   - `MODE_IA` et `GROQ_CLE` : voir l'[étape 4](#étape-4--choisir-où-tourne-lia).
   - `METEO_VILLE`, `METEO_LATITUDE`, `METEO_LONGITUDE` : ta ville (cherche « latitude longitude » + ta ville).
     La virgule ou le point sont acceptés.
4. Branche la carte en USB. Dans le menu **Outils**, règle :

   | Réglage | Valeur |
   |---|---|
   | Carte | **ESP32S3 Dev Module** |
   | Port | celui qui apparaît quand tu branches la carte |
   | USB CDC On Boot | **Enabled** |
   | Flash Size | **16MB (128Mb)** |
   | Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
   | PSRAM | **OPI PSRAM** |

5. Clique sur la flèche **→ (Téléverser)**. La première compilation prend plusieurs minutes.
6. La carte redémarre : le logo 2LEP s'affiche, un petit son est joué, puis l'écran de bienvenue **Verso**
   (il revient à chaque allumage, un appui le fait passer) et, la première fois, l'écran **Langue / Language**.
   Choisis Français ou English avec la molette et valide avec le bouton du haut : le **tutoriel** suit.

Si le port n'apparaît pas ou si l'envoi échoue : maintiens le bouton **BOOT** enfoncé, rebranche l'USB, relâche BOOT,
puis relance le téléversement. À la fin, redémarre la carte.

**Mettre à jour** plus tard : remplace tous les fichiers du dossier `Verso` sauf ton `config.h`, puis téléverse.

## Étape 3 : mettre des livres sur la carte SD

1. Sur la carte microSD, crée un dossier nommé `livres`.
2. Copie dedans des fichiers **.txt**, avec des noms simples (`Les_Miserables.txt`).
3. Un **.epub** sans DRM ? Convertis-le avec `serveur_pc/convertir_livre.py` (ou glisse-le sur
   `3_convertir_livre.bat` sous Windows) : un `.txt` propre est créé à côté. Les livres protégés (Kindle, Kobo…) ne
   peuvent pas être convertis.
4. Insère la carte : un écran « Carte microSD insérée » confirme qu'elle est lue.

Autres dossiers utilisés : `musique` (MP3 et WAV), `dictaphone` (enregistrements), `notes` (notes dictées).
Des milliers de livres libres sont disponibles sur le [Projet Gutenberg](https://www.gutenberg.org) et
[Ebooks libres et gratuits](https://www.ebooksgratuits.com).

## Étape 4 : choisir où tourne l'IA

### Option A : IA en ligne avec Groq (`MODE_IA 1`, conseillé pour commencer)

1. Crée un compte sur https://console.groq.com puis une clé dans **API Keys** (elle commence par `gsk_`).
2. Dans `config.h` : `#define MODE_IA 1` et colle la clé dans `GROQ_CLE`.
3. Téléverse.

La réponse est affichée (pas lue à voix haute). L'offre gratuite a des limites quotidiennes, largement suffisantes
pour un usage de lecture, que Groq peut modifier. **Ne publie jamais ta clé** : `config.h` est exclu de Git pour ça.

### Option B : serveur sur ton PC (`MODE_IA 2`)

1. Installe **Ollama** (https://ollama.com) puis, dans un terminal : `ollama pull gemma3:4b`.
2. Installe **Python 3.12** (sous Windows, coche « Add python.exe to PATH »).
3. Installe et lance le serveur :
   - **Windows** : double-clic sur `serveur_pc/1_installer.bat` (une fois), puis sur `2_lancer_serveur.bat`.
     Autorise les **réseaux privés** si le pare-feu le demande.
   - **Linux / Mac** :
     ```bash
     cd serveur_pc
     python3 -m venv venv          # avec Python 3.12 (ou : uv venv --python 3.12)
     venv/bin/pip install -r requirements.txt
     venv/bin/python serveur_2lep.py
     ```
4. Le serveur affiche une ligne `#define SERVEUR_IP "192.168.1.XX"` : recopie-la dans `config.h`,
   mets `#define MODE_IA 2`, puis téléverse.

La toute première question est lente : le modèle de reconnaissance vocale (environ 500 Mo) est téléchargé une fois,
dans `serveur_pc/modeles`. Le dossier du serveur peut être placé sur n'importe quel disque.

Pour utiliser Claude à la place d'Ollama (payant), mets `MOTEUR_IA = "claude"` en haut de `serveur_2lep.py` et place
ta clé API dans un fichier `serveur_pc/cle_api.txt` (lui aussi exclu de Git).

### Option C : serveur sur un Raspberry Pi 4 ou 5

Avec **Raspberry Pi OS 64 bits** et 4 Go de mémoire minimum (8 Go conseillés) :

1. Copie le dossier `serveur_pc` sur le Raspberry (`scp -r serveur_pc pi@ADRESSE_DU_PI:~/`).
2. Lance `bash ~/serveur_pc/installer_raspberry.sh` (20 à 40 minutes).
3. Recopie l'adresse affichée dans `SERVEUR_IP`, `MODE_IA 2`, puis téléverse.

Le serveur démarre ensuite tout seul avec le Raspberry et choisit des modèles légers (`gemma3:1b`, Whisper `base`).
Compte 30 secondes à 2 minutes par question. Réserve une adresse fixe pour le Raspberry dans ta box.

> **Lecture à voix haute** : quel que soit le mode, la voix qui lit les livres est fabriquée par le serveur maison.
> Il doit être lancé et `SERVEUR_IP` doit être correct.

---

## Utiliser la liseuse

### Les commandes

| Commande | Un appui | Deux appuis rapides | Appui maintenu |
|---|---|---|---|
| **Molette** | Haut / bas : se déplacer · Appui : valider | – | – |
| **Bouton du haut** (PWR) | Valider | Mise en veille | Allumer / éteindre |
| **Bouton du bas** (BOOT) | Retour | Menu note dictée / dictaphone | Raccourci choisi dans Réglages |

- Le « retour » réagit avec un tiers de seconde de délai : l'appareil attend de voir si un deuxième appui arrive.
- Le raccourci du bouton du bas maintenu se choisit dans **Réglages > Bouton du bas maintenu** :
  Assistant IA (par défaut), Note dictée ou Dictaphone.
- Pour réveiller l'appareil : la molette ou le bouton du bas (le bouton du haut ne peut pas réveiller la carte).

### Poser une question à l'IA

1. Maintiens le **bouton du bas** : un bip aigu signale le début de l'écoute. Parle à 20–30 cm de la carte.
2. Relâche : « Je réfléchis... » s'affiche, puis la réponse arrive.
3. Maintiens à nouveau le bouton du bas sur l'écran de réponse pour poser une autre question.

Exemples : « Que veut dire ce mot ? », « Qui est ce personnage ? », « Résume-moi cette page »,
« Mets un réveil à 6 h 45 en semaine », « Ouvre le livre de Darwin », « Lance un minuteur de 20 minutes ».

### Lire un livre

- La molette tourne les pages. En bas : page, total et pourcentage lu.
- La page est enregistrée à chaque changement : après une veille ou une coupure, le livre se rouvre au même endroit.
- Le bouton du bas ferme le livre (la page est gardée).
- Le bouton du haut ouvre le **menu du livre** : lire à voix haute, « Où j'en étais ? », poser un marque-page,
  mes marque-pages, chercher un mot, taille du texte, revenir au début, quitter.

### Changer de langue

L'interface existe en français et en anglais. Le choix est proposé au premier allumage, puis dans
**Réglages > Langue** (première ligne). Le changement est immédiat, sans redémarrage. Avec l'anglais :

- tous les écrans, messages, le tutoriel et les jeux passent en anglais (le pendu utilise des mots anglais) ;
- l'assistant comprend les questions posées en anglais et répond en anglais ;
- avec le serveur maison, la réponse est lue par une voix anglaise.

Le texte des livres n'est jamais traduit. Pour la lecture à voix haute, le serveur choisit la voix française ou
anglaise d'après la langue du livre.

### Veille et extinction

- **Deux appuis rapides sur le bouton du haut** : veille, le logo reste affiché.
- La liseuse s'endort aussi seule après quelques minutes sans appui (5 par défaut, réglable).
- En veille, la consommation est très faible mais pas nulle. Les alarmes et le minuteur réveillent l'appareil.
- Pour couper complètement : application **Éteindre**.

---

## Les applications

| Application | Ce qu'elle fait |
|---|---|
| **Livres** | Les fichiers `.txt` du dossier `livres`, avec le pourcentage déjà lu. |
| **Assistant IA** | Rappel du mode d'emploi et des commandes vocales. |
| **Météo** | Temps actuel, vent, humidité, prévisions sur 4 jours, température intérieure. |
| **Calendrier** | Date, heure et calendrier du mois ; la molette change de mois. |
| **Audio** | Lit les MP3 et WAV du dossier `musique`, avec un écran de lecture (pochette, progression, volume). |
| **Alarme** | Jusqu'à 4 alarmes : interrupteur, réglage par roues, répétition (une fois, tous les jours, semaine, week-end). |
| **Minuteur** | Minuteur (sonne même en veille) et chronomètre. |
| **Dictaphone** | Enregistre des notes vocales en WAV dans `dictaphone`, pour les réécouter ou les supprimer. |
| **Notes** | Tu dictes, l'IA écrit, le texte s'ajoute à `notes/notes.txt`. |
| **Statistiques** | Pages et temps de lecture du jour, des 7 derniers jours et au total, rythme, date de fin estimée. |
| **Jeux** | Morpion et Puissance 4 (contre la liseuse ou à deux), Memory, Pierre-feuille-ciseaux, Pendu. |
| **Fichiers** | Explore la carte SD et ouvre les textes et les sons. |
| **Niveau** | Niveau à bulle : pose la liseuse à plat. |
| **Réseau** | Liste les Wi-Fi visibles et s'y connecte avec un clavier à l'écran. Le réseau choisi est mémorisé. |
| **Réglages** | Langue (français / anglais), taille du texte, veille, volume, son de démarrage, test du haut-parleur, rotation automatique, résumé à l'ouverture, raccourci du bouton du bas, tutoriel, infos système. |
| **Veille** | Endort la liseuse. |
| **Éteindre** | Coupe complètement l'alimentation. |

**Clavier à l'écran** : la molette choisit une ligne (appui), puis un caractère (appui). Le bouton du bas revient
à la ligne, puis annule.

**MP3** : ajoute une fois le décodeur `minimp3.h` dans le dossier `Verso` puis téléverse :

```bash
curl -L -o ~/Arduino/Verso/minimp3.h https://raw.githubusercontent.com/lieff/minimp3/master/minimp3.h
```

**Rotation automatique** : à activer dans Réglages en tenant la liseuse droite. Si tu la retournes tête en bas,
l'écran et la molette suivent (le mode paysage n'est pas géré).

**Heure** : la météo, le calendrier et les alarmes ont besoin que la liseuse ait reçu l'heure par Wi-Fi au moins une
fois depuis l'allumage.

---

## Réglages avancés

Dans `Verso/config.h` (puis téléverser) :

| Réglage | Rôle |
|---|---|
| `ROTATION_ECRAN` | `3` par défaut ; mets `1` si l'image est à l'envers |
| `INVERSER_MOLETTE` | `1` si haut et bas sont inversés |
| `VOLUME`, `GAIN_MICRO` | Son trop faible ou trop fort, micro trop sensible ou pas assez |
| `DUREE_MAX_QUESTION_S` | Durée maximale d'une question |
| `PAGES_AVANT_NETTOYAGE` | Un rafraîchissement complet de l'écran toutes les N pages |
| `AMPLI_PIN`, `MICRO_NUMERIQUE` | Brochage audio, en cas de problème de son |

En haut de `serveur_pc/serveur_2lep.py` (puis relancer le serveur) :

| Réglage | Rôle |
|---|---|
| `MOTEUR_IA` | `ollama` (gratuit, local) ou `claude` (en ligne, payant) |
| `MODELE_OLLAMA` | Modèle Ollama (`gemma3:4b` par défaut) |
| `MODELE_VOIX_TEXTE` | Modèle Whisper : `base` (rapide), `small`, `medium` (précis) |
| `VOIX`, `VOIX_EN` | Voix française et anglaise (`fr-FR-DeniseNeural`, `en-US-AriaNeural`…) |
| `REPONSE_PARLEE` | `False` pour des réponses affichées seulement |
| `MOTS_MAX` | Longueur visée des réponses |

---

## Dépannage

Commence toujours par **Réglages > Infos système** : version, Wi-Fi, IA, carte SD, son, mémoire, batterie.

| Problème | Quoi faire |
|---|---|
| Erreur « config.h absent » | Copie `config.example.h` en `config.h` dans le dossier `Verso`. |
| Erreur « GxEPD2_BW.h » ou « GxEPD2_397_GDEM0397T81 » | Installe ou mets à jour GxEPD2 (1.6.5 minimum). |
| Erreur « PSRAM desactivee » | Outils > PSRAM > **OPI PSRAM**, puis téléverse. |
| Erreur sur `u8g2_font_fur25_tf` ou `fur30` | Ouvre une *issue* : il suffit de changer deux polices. |
| « Pas assez de mémoire », micro indisponible | PSRAM non activée (voir plus haut). |
| Image à l'envers | `ROTATION_ECRAN` à `1` (ou `3`). |
| « Carte SD absente » | Carte en FAT32, bien enfoncée, 32 Go ou moins. |
| Accents remplacés par des « ? » | Passe le fichier dans `convertir_livre.py`. |
| « Pas de Wi-Fi » | Nom et mot de passe exacts, réseau en 2,4 GHz, ou choisis le réseau dans l'application Réseau. |
| « Serveur injoignable » | Serveur lancé, bonne `SERVEUR_IP`, pare-feu autorisé, même Wi-Fi (pas le réseau « invités »). |
| « Ancienne version du serveur » / erreur 404 | Remplace `serveur_2lep.py` par celui du dépôt et relance-le. |
| Météo : erreur 400 | Vérifie `METEO_LATITUDE` (-90 à 90) et `METEO_LONGITUDE` (-180 à 180). |
| Aucun son | Réglages > **Tester le haut-parleur**. Haut-parleur branché ? Sinon, essaie un autre `AMPLI_PIN`. |
| Le serveur affiche `entendu : ''` | Monte `GAIN_MICRO` à 7 ; si rien ne change, essaie `MICRO_NUMERIQUE 1`. |

Pour voir les messages de la carte : Arduino IDE, **Outils > Moniteur série**, vitesse 115200.

---

## Vie privée

- **Mode Groq** : ta voix, ta question et le passage affiché sont envoyés à Groq.
- **Serveur maison avec Ollama** : la voix, la question et le passage restent sur ta machine. Seul le texte à lire
  à voix haute est envoyé au service de synthèse vocale de Microsoft (via edge-tts) ; désactive-le avec
  `REPONSE_PARLEE = False`.
- **Serveur maison avec Claude** : la question et le passage sont envoyés à Anthropic.
- La météo interroge Open-Meteo avec les coordonnées de `config.h`.
- `config.h` et `cle_api.txt` sont exclus de Git : tes mots de passe et clés ne sont jamais publiés.
