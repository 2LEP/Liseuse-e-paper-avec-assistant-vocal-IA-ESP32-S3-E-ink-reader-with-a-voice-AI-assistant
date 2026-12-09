# Historique des versions

## 5.0

- **Interface en anglais** : choix Français / English au premier allumage et dans Réglages > Langue, changement immédiat.
  Tous les écrans, messages, le tutoriel, les jours, les mois, la météo et les jeux sont traduits (pendu avec des mots anglais).
- Assistant en anglais : reconnaissance vocale, consignes de l'IA et réponses dans la langue choisie (Groq et serveur maison).
- Serveur maison : voix anglaise, lecture à voix haute avec une voix choisie selon la langue du livre, en-tête `X-Langue`.
- Nouvelle identité **2LEP** : logo 2LEP au démarrage et en veille, projet renommé « 2LEP Verso » (dossier `Verso`,
  serveur `serveur_2lep.py`). Les réglages, marque-pages et alarmes des versions précédentes sont conservés.
- Écran de bienvenue « 2LEP Verso » à chaque allumage, juste après le logo (4 s, ou un appui pour passer).
- Accueil : seule la date s'affiche en haut (plus de « 2LEP Verso » tant que l'heure n'est pas connue).
- Application Gyroscope retirée (peu utile avec le rafraîchissement lent de l'encre électronique) : 17 applications.
- Guide de démarrage : schéma des trois commandes et petite liseuse montrant le bouton à utiliser.
- Logo 2LEP redessiné avec des bords nets ; logo vectoriel fourni dans `docs/logo`.
- Alarme et minuteur : la sonnerie est jouée en continu avec l'ampli allumé tout du long (comme la musique), plus forte, et coupe la musique en cours. Démarrage de l'ampli allongé pour ne plus perdre les sons courts.
- Suppression de l'ancien point d'accès `/bonjour` du serveur.

## 4.2

- Bouton du bas : un appui fait « retour » dans tous les écrans (dans un livre, il le ferme en gardant la page).
- Tutoriel de 8 écrans au premier allumage, à revoir dans Réglages > Revoir le tutoriel.
- Textes d'aide mis à jour pour les nouveaux boutons.
- Publication sur GitHub : `config.h` remplacé par `config.example.h` (les réglages personnels ne sont plus suivis
  par Git), message clair si `config.h` manque, documentation réorganisée.

## 4.1

- Bouton du haut (PWR) : un appui valide, deux appuis mettent en veille avec le logo.
- Bouton du bas (BOOT) : maintenu, raccourci au choix (Assistant IA, Note dictée, Dictaphone) ; deux appuis ouvrent
  le menu note dictée / dictaphone.
- « Bonjour Enigma » remplacé par un son d'allumage synthétisé par l'appareil, adapté à tout utilisateur.
- Nouvelles applications : Niveau à bulle et Gyroscope.
- Message explicite quand le serveur maison est une ancienne version (erreur 404).

## 4.0

- Dictaphone et Notes dictées.
- « Où j'en étais ? » : résumé par l'IA des dernières pages lues.
- Marque-pages (8 par livre) et recherche dans le livre.
- Statistiques de lecture.
- Minuteur et chronomètre.
- Rotation automatique de l'écran.
- Lecture à voix haute avec changement de page automatique.
- Crédit du créateur dans Réglages > Infos système.
- Météo : message d'erreur détaillé et coordonnées acceptées avec une virgule.

## 3.x

- Commandes vocales : réveil, ouverture d'un livre, d'une application ou d'un jeu, volume, minuteur.
- Écran de lecture audio façon lecteur de musique, prise en charge des MP3.
- Réglage des alarmes par roues, répétitions.
- Morpion (contre la liseuse ou à deux), Puissance 4, Memory, Pierre-feuille-ciseaux, Pendu.
- Écrans « carte microSD insérée / retirée ».
- Correction du texte qui dépassait à droite de l'écran.

## 2.x

- Écran d'accueil à icônes avec barre d'état (heure, Wi-Fi, batterie).
- Applications Météo, Calendrier, Audio, Alarme, Fichiers, Réseau, Jeux, Réglages.
- Veille profonde, reprise du livre après extinction, pourcentage de lecture, taille du texte réglable.
- Mode IA en ligne (Groq) sans PC.

## 1.x

- Première version : lecture de livres `.txt`, assistant vocal via un serveur sur PC, logo au démarrage.
- Serveur maison gratuit avec Ollama, installation sur Raspberry Pi.
