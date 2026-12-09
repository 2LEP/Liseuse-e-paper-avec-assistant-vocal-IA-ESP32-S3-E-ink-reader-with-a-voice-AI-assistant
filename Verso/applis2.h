// Applications : minuteur et chronometre, dictaphone, notes dictees, statistiques de lecture.
// Ce fichier est inclus par applis.h.
#pragma once

// ------------------------------------------------------------------ minuteur et chronometre
static void lancerMinuteur(int minutes) {
  minuteurDuree = (uint32_t)minutes * 60;
  minuteurFin = (uint32_t)time(nullptr) + minuteurDuree;
  char b[160];
  struct tm t;
  if (heureActuelle(t)) {
    int fin = (t.tm_hour * 60 + t.tm_min + minutes) % 1440;
    snprintf(b, sizeof(b), tr("Minuteur lancé : %d min.\n\nIl sonnera à %02d:%02d, même si la liseuse est en veille."), minutes, fin / 60, fin % 60);
  } else {
    snprintf(b, sizeof(b), tr("Minuteur lancé : %d min.\n\nIl sonnera même si la liseuse est en veille."), minutes);
  }
  voirTexte(b);
}

// Trois boutons cote a cote. sel : 0, 1 ou 2.
static void boutonsTrois(int y, const char* a, const char* b, const char* c, int sel) {
  const char* noms[3] = {a, b, c};
  for (int i = 0; i < 3; i++) {
    int x = 20 + i * 150;
    if (sel == i) {
      ecran.fillRoundRect(x, y, 140, 56, 12, GxEPD_BLACK);
      ecrireCentre(x + 70, y + 36, noms[i], POLICE_TITRE, GxEPD_WHITE);
    } else {
      for (int k = 0; k < 2; k++) ecran.drawRoundRect(x + k, y + k, 140 - 2 * k, 56 - 2 * k, 12, GxEPD_BLACK);
      ecrireCentre(x + 70, y + 36, noms[i], POLICE_TITRE);
    }
  }
}

static void chronometre() {
  bool marche = false;
  uint32_t cumul = 0, depart = 0;         // en millisecondes
  int sel = 0;                            // 0 = demarrer/arreter, 1 = remise a zero, 2 = quitter
  uint32_t vu = 0xFFFFFFFF;
  bool complet = true;
  for (;;) {
    uint32_t s = (cumul + (marche ? millis() - depart : 0)) / 1000;
    if (complet || s != vu) {
      if (!complet && s % 60 != 0) compteurPartiel = 0;        // pas de flash a chaque seconde, un par minute
      afficher([&]() {
        enTete(tr("Chronomètre"));
        char b[16];
        if (s >= 3600) snprintf(b, sizeof(b), "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
        else snprintf(b, sizeof(b), "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
        int taille = s >= 3600 ? 9 : 12;
        grosTexte((ecran.width() - (int)strlen(b) * 6 * taille + taille) / 2, 250, b, taille);
        ecrireCentre(ecran.width() / 2, 420, marche ? tr("en marche") : (s ? tr("arrêté") : tr("prêt")), POLICE_TITRE);
        boutonsTrois(520, marche ? tr("Arrêter") : tr("Démarrer"), tr("Zéro"), tr("Quitter"), sel);
        aideBas(tr("Molette : choisir  -  Appui : valider"));
      }, complet);
      vu = s;
      complet = false;
    }
    if (marche) derniereActivite = millis();                   // pas de veille pendant le chronometrage
    Touche t = attendreTouche(marche ? 150 : 0);
    if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_RETOUR) return;
    else if (t == T_HAUT) { sel = (sel + 2) % 3; vu = 0xFFFFFFFF; }
    else if (t == T_BAS) { sel = (sel + 1) % 3; vu = 0xFFFFFFFF; }
    else if (t == T_OK) {
      if (sel == 0) {
        if (marche) cumul += millis() - depart; else depart = millis();
        marche = !marche;
      } else if (sel == 1) {
        cumul = 0;
        depart = millis();
      } else {
        return;
      }
      vu = 0xFFFFFFFF;
    }
  }
}

static void appMinuteur() {
  int choix = 1;
  for (;;) {
    char etat[32];
    snprintf(etat, sizeof(etat), "%s", tr("régler"));
    long reste = minuteurReste();
    if (reste > 0) snprintf(etat, sizeof(etat), tr("reste %ld min"), (reste + 59) / 60);
    std::vector<Entree> e = {{reste > 0 ? tr("Arrêter le minuteur") : tr("Minuteur"), etat}, {tr("Chronomètre"), ""}};
    int c = choisir(tr("Minuteur et chronomètre"), e, choix);
    if (c < 0) return;
    if (c == 1) chronometre();
    else if (reste > 0) minuteurFin = 0;
    else lancerMinuteur(reglerNombre(tr("Minuteur : nombre de minutes"), 5, 1, 180));
  }
}

// ------------------------------------------------------------------ dictaphone
static bool aucunBouton() { return !unBoutonEnfonce(); }

// Enregistre le micro dans un fichier WAV jusqu'a un appui (10 minutes au plus).
static void enregistrerNoteVocale() {
  if (!audioPret) { voirTexte(std::string(tr("Le micro n'est pas disponible : ")) + tr(audioEtat) + "."); return; }
  if (!sdOk) { voirTexte(tr("Il faut une carte SD pour enregistrer.")); return; }
  if (!SD_MMC.exists("/dictaphone")) SD_MMC.mkdir("/dictaphone");
  char nom[64];
  struct tm t;
  if (heureActuelle(t)) {
    snprintf(nom, sizeof(nom), "/dictaphone/note_%04d-%02d-%02d_%02dh%02dm%02d.wav", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
  } else {
    int n = (int)prefs.getInt("dict_n", 0) + 1;
    prefs.putInt("dict_n", n);
    snprintf(nom, sizeof(nom), "/dictaphone/note_%03d.wav", n);
  }
  afficher([&]() {
    enTete(tr("Dictaphone"));
    dessinMicro(ecran.width() / 2, 230);
    ecrireCentre(ecran.width() / 2, 370, tr("Enregistrement en cours"), POLICE_GRANDE);
    ecrireCentre(ecran.width() / 2, 430, tr("Parle près de la liseuse."), POLICE_TITRE);
    ecrireCentre(ecran.width() / 2, 470, tr("Appuie sur un bouton pour arrêter."), POLICE_TITRE);
    ecrireCentre(ecran.width() / 2, 530, tr("(10 minutes au maximum)"), POLICE_ICONE);
  }, true);
  attendreRelache();
  File f = SD_MMC.open(nom, FILE_WRITE);
  if (!f) { voirTexte(tr("Impossible de créer le fichier sur la carte SD.")); return; }
  static uint8_t bloc[4096];
  memset(bloc, 0, 44);
  f.write(bloc, 44);                                   // place de l'en-tete, rempli a la fin
  audioBip(880, 90);
  uint32_t t0 = millis();
  while (millis() - t0 < 120) i2s.readBytes((char*)bloc, sizeof(bloc));      // vide l'ancien son
  uint32_t total = 0;
  const uint32_t maxi = 10UL * 60 * FREQ_AUDIO * 2;
  while (total < maxi && !unBoutonEnfonce()) {
    size_t n = i2s.readBytes((char*)bloc, sizeof(bloc)) & ~(size_t)1;
    if (n == 0) continue;
    if (f.write(bloc, n) != n) break;                  // carte pleine ou retiree
    total += (uint32_t)n;
  }
  uint8_t enTeteWav[44];
  wavEnTete(enTeteWav, total, FREQ_AUDIO);
  f.seek(0);
  f.write(enTeteWav, 44);
  f.close();
  audioBip(660, 90);
  attendreRelache();
  derniereActivite = millis();
  char b[96];
  snprintf(b, sizeof(b), tr("Note enregistrée : %lu min %02lu s."), (unsigned long)(total / (FREQ_AUDIO * 2) / 60), (unsigned long)(total / (FREQ_AUDIO * 2) % 60));
  voirTexte(b);
}

static void appDictaphone() {
  int choix = 1;
  for (;;) {
    std::vector<std::string> dossiers;
    std::vector<Fichier> fichiers;
    listerDossier("/dictaphone", dossiers, fichiers);
    std::vector<Entree> e = {{tr("Nouvel enregistrement"), ""}};
    std::vector<std::string> chemins;
    for (int i = (int)fichiers.size() - 1; i >= 0; i--) {          // les plus recents d'abord
      if (!finitPar(fichiers[i].nom, ".wav")) continue;
      uint32_t s = fichiers[i].taille > 44 ? (uint32_t)((fichiers[i].taille - 44) / (FREQ_AUDIO * 2)) : 0;
      char d[16];
      snprintf(d, sizeof(d), "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
      std::string titre = titreDe(fichiers[i].nom);
      if (titre.compare(0, 5, "note ") == 0) titre = titre.substr(5);
      e.push_back({titre, d});
      chemins.push_back("/dictaphone/" + fichiers[i].nom);
    }
    int c = choisir(tr("Dictaphone"), e, choix);
    if (c < 0) return;
    if (c == 0) { enregistrerNoteVocale(); continue; }
    int action = 1;
    std::vector<Entree> a = {{tr("Écouter"), ""}, {tr("Supprimer"), ""}};
    int r = choisir(e[c].texte.c_str(), a, action);
    if (r == 0) { std::vector<std::string> un = {chemins[c - 1]}; ecranLecteur(un, 0); }
    else if (r == 1) SD_MMC.remove(chemins[c - 1].c_str());
  }
}

// ------------------------------------------------------------------ notes dictees
#define FICHIER_NOTES "/notes/notes.txt"

static void dicterNote() {
  if (!audioPret || !tampon) { voirTexte(std::string(tr("Le micro n'est pas disponible : ")) + tr(audioEtat) + "."); return; }
  if (!sdOk) { voirTexte(tr("Il faut une carte SD pour garder les notes.")); return; }
  afficher([&]() {
    enTete(tr("Dicter une note"));
    dessinMicro(ecran.width() / 2, 230);
    ecrireCentre(ecran.width() / 2, 370, tr("Parle après le bip"), POLICE_GRANDE);
    ecrireCentre(ecran.width() / 2, 430, tr("Appuie sur un bouton quand tu as fini."), POLICE_TITRE);
    char b[48];
    snprintf(b, sizeof(b), tr("(%d secondes au maximum)"), DUREE_MAX_QUESTION_S);
    ecrireCentre(ecran.width() / 2, 490, b, POLICE_ICONE);
  }, true);
  attendreRelache();
  audioBip(880, 90);
  size_t n = audioEnregistrer(tampon + CTX_MAX, AUDIO_MAX, aucunBouton);
  audioBip(660, 70);
  attendreRelache();
  if (n < (size_t)FREQ_AUDIO) return;                  // moins d'une demi-seconde : rien
  bandeau(tr("J'écris ta note..."));
  std::string texte, erreur;
  if (!transcrireAudio(n, texte, erreur)) { voirTexte(erreur); return; }
  if (texte.size() < 2) { voirTexte(tr("Je n'ai rien entendu. Réessaie en parlant plus près de la liseuse.")); return; }
  if (!SD_MMC.exists("/notes")) SD_MMC.mkdir("/notes");
  File f = SD_MMC.open(FICHIER_NOTES, FILE_APPEND);
  if (!f) { voirTexte(tr("Impossible d'écrire sur la carte SD.\n\nVoici quand même ta note :\n\n") + texte); return; }
  char date[40] = "";
  struct tm t;
  if (heureActuelle(t)) snprintf(date, sizeof(date), "[%02d/%02d/%04d %02d:%02d] ", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min);
  std::string ligne = std::string(date) + texte + "\n\n";
  f.write((const uint8_t*)ligne.data(), ligne.size());
  f.close();
  voirTexte(tr("Note enregistrée :\n\n") + texte);
}

static void appNotes() {
  int choix = 1;
  for (;;) {
    std::vector<Entree> e = {{tr("Dicter une note"), ""}, {tr("Lire mes notes"), ""}, {tr("Effacer toutes les notes"), ""}};
    int c = choisir(tr("Notes"), e, choix);
    if (c < 0) return;
    if (c == 0) dicterNote();
    else if (c == 1) {
      std::string contenu;
      File f = sdOk ? SD_MMC.open(FICHIER_NOTES, FILE_READ) : File();
      if (f) {
        size_t taille = f.size();
        size_t debut = taille > 60000 ? taille - 60000 : 0;        // les 60 000 derniers caracteres
        f.seek(debut);
        static uint8_t bloc[2048];
        int n;
        while ((n = f.read(bloc, sizeof(bloc))) > 0) contenu.append((const char*)bloc, (size_t)n);
        f.close();
      }
      voirTexte(rogner(contenu).empty() ? std::string(tr("Aucune note pour l'instant.\n\nChoisis « Dicter une note » pour en ajouter une.")) : contenu);
    } else {
      int sur = 0;
      std::vector<Entree> a = {{tr("Oui, tout effacer"), ""}};
      if (choisir(tr("Effacer toutes les notes ?"), a, sur) == 0 && sdOk) SD_MMC.remove(FICHIER_NOTES);
    }
  }
}

// ------------------------------------------------------------------ statistiques de lecture
static std::string dureeLisible(uint32_t secondes) {
  char b[32];
  if (secondes >= 3600) snprintf(b, sizeof(b), tr("%u h %02u min"), (unsigned)(secondes / 3600), (unsigned)(secondes / 60 % 60));
  else snprintf(b, sizeof(b), tr("%u min"), (unsigned)(secondes / 60));
  return b;
}

static void appStats() {
  statsEnAttente++;
  statsEnregistrer();
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(tr("Statistiques de lecture"));
      struct tm t;
      bool heure = heureActuelle(t);
      int aujourdhui = heure ? joursDepuis2000(t.tm_year + 1900, t.tm_yday) : 0;
      char b[96];
      // aujourd'hui
      uint32_t pagesJour = 0, secJour = 0, pages7 = 0;
      int valeurs[7] = {0};
      for (int i = 0; i < 7; i++) {
        const JourLecture& j = stats.jours[i];
        if (!j.jour || !heure) continue;
        int ecart = aujourdhui - j.jour;
        if (ecart == 0) { pagesJour = j.pages; secJour = j.secondes; }
        if (ecart >= 0 && ecart < 7) { valeurs[6 - ecart] = j.pages; pages7 += j.pages; }
      }
      ecrire(MARGE_X, 122, tr("Aujourd'hui"), POLICE_ICONE);
      if (heure) snprintf(b, sizeof(b), tr("%u pages  -  %s"), (unsigned)pagesJour, dureeLisible(secJour).c_str());
      else snprintf(b, sizeof(b), "%s", tr("Date inconnue (Wi-Fi nécessaire)"));
      ecrire(MARGE_X, 158, b, POLICE_GRANDE);

      // les 7 derniers jours, en barres
      ecrire(MARGE_X, 210, tr("Pages lues, 7 derniers jours"), POLICE_ICONE);
      const int X0 = 40, BAS = 400, HMAX = 140, L = 58;
      int maxi = 1;
      for (int i = 0; i < 7; i++) maxi = max(maxi, valeurs[i]);
      static const char* const INIT_FR[7] = {"L", "M", "M", "J", "V", "S", "D"};
      static const char* const INIT_EN[7] = {"M", "T", "W", "T", "F", "S", "S"};
      const char* const* INIT = SELON_LANGUE(INIT_FR, INIT_EN);
      for (int i = 0; i < 7; i++) {
        int x = X0 + i * L;
        int h = valeurs[i] * HMAX / maxi;
        if (valeurs[i] > 0) {
          ecran.fillRect(x + 6, BAS - max(h, 4), L - 22, max(h, 4), GxEPD_BLACK);
          snprintf(b, sizeof(b), "%d", valeurs[i]);
          ecrireCentre(x + 6 + (L - 22) / 2, BAS - max(h, 4) - 6, b, POLICE_PETITE);
        }
        if (heure) ecrireCentre(x + 6 + (L - 22) / 2, BAS + 24, INIT[((t.tm_wday + 6) % 7 + 1 + i) % 7], POLICE_ICONE);
      }
      ecran.drawFastHLine(X0, BAS, 7 * L - 10, GxEPD_BLACK);

      // totaux
      ecrire(MARGE_X, 470, tr("Depuis le début"), POLICE_ICONE);
      snprintf(b, sizeof(b), tr("%u pages  -  %s"), (unsigned)stats.pages, dureeLisible(stats.secondes).c_str());
      ecrire(MARGE_X, 502, b, POLICE_TITRE);

      // livre en cours
      ecrire(MARGE_X, 560, tr("Dernier livre lu"), POLICE_ICONE);
      if (stats.titre[0]) {
        ecrire(MARGE_X, 592, tronquer(stats.titre, ecran.width() - 2 * MARGE_X, POLICE_TITRE).c_str(), POLICE_TITRE);
        snprintf(b, sizeof(b), tr("Il reste %u pages"), (unsigned)stats.pagesRestantes);
        ecrire(MARGE_X, 626, b, POLICE_TITRE);
        if (heure && pages7 > 0 && stats.pagesRestantes > 0) {
          // rythme : moyenne des 7 derniers jours
          uint32_t jours = (stats.pagesRestantes * 7 + pages7 - 1) / pages7;
          time_t fin = time(nullptr) + (time_t)jours * 86400;
          struct tm tf;
          localtime_r(&fin, &tf);
          snprintf(b, sizeof(b), tr("Rythme : %.1f pages par jour"), pages7 / 7.0);
          ecrire(MARGE_X, 676, b, POLICE_TITRE);
          if (jours <= 1) snprintf(b, sizeof(b), "%s", tr("Fin estimée : demain au plus tard"));
          else snprintf(b, sizeof(b), tr("Fin estimée : dans %u jours, le %d %s"), (unsigned)jours, tf.tm_mday, tr(NOMS_MOIS[tf.tm_mon]));
          ecrire(MARGE_X, 710, b, POLICE_TITRE);
        } else if (stats.pagesRestantes == 0) {
          ecrire(MARGE_X, 676, tr("Livre terminé, bravo !"), POLICE_TITRE);
        } else {
          ecrire(MARGE_X, 676, tr("Fin estimée : pas encore assez de lecture"), POLICE_ICONE);
        }
      } else {
        ecrire(MARGE_X, 592, tr("Aucun livre lu pour l'instant."), POLICE_TITRE);
      }
      aideBas(tr("Appui sur la molette : accueil"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_OK || t == T_RETOUR) return;
    if (t == T_RAFRAICHIR) complet = true;
  }
}

// ------------------------------------------------------------------ niveau a bulle
// Cette application utilise le capteur de mouvement de la carte (accelerometre).
static std::string avecVirgule(const char* format, double valeur) {
  char b[24];
  snprintf(b, sizeof(b), format, valeur);
  for (char* p = b; *p; p++) if (*p == '.') *p = ',';
  return b;
}

static void appNiveau() {
  if (!imuAdresse && !imuDemarrer()) { voirTexte(tr("Le capteur de mouvement de la carte ne répond pas : le niveau à bulle n'est pas disponible.")); return; }
  i2cEcrire(imuAdresse, 0x08, 0x01);
  delay(100);
  int tour = (int)prefs.getInt("niv_tour", 0) & 3;      // l'orientation du capteur n'est pas connue :
  bool miroir = prefs.getBool("niv_miroir", false);     // on peut tourner / inverser l'affichage
  bool complet = true;
  int n = 0;
  for (;;) {
    int16_t a[3] = {0, 0, 16384};
    bool ok = imuLire(a);
    float norme = sqrtf((float)a[0] * a[0] + (float)a[1] * a[1] + (float)a[2] * a[2]);
    if (norme < 1.0f) norme = 1.0f;
    float x = a[0] / norme, y = a[1] / norme, z = a[2] / norme;
    for (int k = 0; k < tour; k++) { float tmp = x; x = -y; y = tmp; }
    if (miroir) x = -x;
    float inclinaison = atan2f(sqrtf(x * x + y * y), fabsf(z)) * 180.0f / PI;
    if (!complet && (++n % 40) != 0) compteurPartiel = 0;          // pas de flash a chaque mise a jour
    afficher([&]() {
      enTete(tr("Niveau à bulle"));
      const int cx = ecran.width() / 2, cy = 320, R = 170, RB = 34;
      ecran.fillCircle(cx, cy, R, GxEPD_BLACK);
      ecran.fillCircle(cx, cy, R - 6, GxEPD_WHITE);
      ecran.fillRect(cx - R, cy - 1, 2 * R, 2, GxEPD_BLACK);
      ecran.fillRect(cx - 1, cy - R, 2, 2 * R, GxEPD_BLACK);
      ecran.fillCircle(cx, cy, RB + 10, GxEPD_BLACK);              // cible au centre
      ecran.fillCircle(cx, cy, RB + 6, GxEPD_WHITE);
      // la bulle : elle atteint le bord a 20 degres d'inclinaison
      float echelle = (R - RB - 8) / sinf(20.0f * PI / 180.0f);
      float bx = x * echelle, by = y * echelle;
      float d = sqrtf(bx * bx + by * by), maxi = (float)(R - RB - 8);
      if (d > maxi) { bx *= maxi / d; by *= maxi / d; }
      ecran.fillCircle(cx + (int)lroundf(bx), cy + (int)lroundf(by), RB, GxEPD_BLACK);
      ecran.fillCircle(cx + (int)lroundf(bx) - 10, cy + (int)lroundf(by) - 10, 7, GxEPD_WHITE);   // reflet

      if (!ok) {
        ecrireCentre(cx, 560, tr("Capteur illisible"), POLICE_GRANDE);
      } else if (fabsf(z) < 0.5f) {
        ecrireCentre(cx, 560, tr("Pose la liseuse à plat"), POLICE_GRANDE);
      } else {
        std::string t = inclinaison < 0.6f ? std::string(tr("De niveau")) : tr("Inclinaison : ") + avecVirgule("%.1f", inclinaison) + "°";
        ecrireCentre(cx, 560, t.c_str(), POLICE_GRANDE);
        std::string detail = tr("Gauche-droite : ") + avecVirgule("%+.1f", asinf(constrain(x, -1.0f, 1.0f)) * 180.0f / PI) +
                             tr("°     Haut-bas : ") + avecVirgule("%+.1f", asinf(constrain(y, -1.0f, 1.0f)) * 180.0f / PI) + "°";
        ecrireCentre(cx, 610, detail.c_str(), POLICE_ICONE);
      }
      ecrireCentre(cx, 690, tr("Si la bulle part du mauvais côté :"), POLICE_PETITE);
      ecrireCentre(cx, 712, tr("molette vers le haut = tourner, vers le bas = inverser"), POLICE_PETITE);
      aideBas(tr("Appui sur la molette : accueil"));
    }, complet);
    complet = false;
    Touche t = attendreTouche(700);
    if (t == T_OK || t == T_RETOUR) break;
    if (t == T_HAUT) { tour = (tour + 1) & 3; prefs.putInt("niv_tour", tour); }
    else if (t == T_BAS) { miroir = !miroir; prefs.putBool("niv_miroir", miroir); }
    else if (t == T_RAFRAICHIR) complet = true;
  }
  if (!rotationAuto) imuArreter();
}


// ------------------------------------------------------------------ tutoriel de premiere utilisation
// Ecrit un texte en revenant a la ligne tout seul. '\n' force un retour a la ligne. Renvoie le y suivant.
static int ecrireParagraphe(int x, int y, int largeur, const std::string& texte, const uint8_t* police, int interligne) {
  std::string ligne, mot;
  auto sortirLigne = [&]() { if (!ligne.empty()) ecrire(x, y, ligne.c_str(), police); y += interligne; ligne.clear(); };
  for (size_t i = 0; i <= texte.size(); i++) {
    char c = i < texte.size() ? texte[i] : ' ';
    if (c != ' ' && c != '\n') { mot += c; continue; }
    if (!mot.empty()) {
      std::string essai = ligne.empty() ? mot : ligne + " " + mot;
      if (largeurTexte(essai.c_str(), police) > largeur && !ligne.empty()) { sortirLigne(); ligne = mot; }
      else ligne = essai;
      mot.clear();
    }
    if (c == '\n') sortirLigne();
  }
  if (!ligne.empty()) sortirLigne();
  return y;
}

struct PageTuto {
  const char* titre;
  const char* texte;
};

static const PageTuto PAGES_TUTO[] = {
  {"Bienvenue !",
   "Ce petit guide t'explique comment utiliser ta liseuse en deux minutes.\n\n"
   "Pour passer à la page suivante, tourne la molette vers le bas ou appuie sur le bouton du haut."},
  {"Les trois commandes",
   "Ces trois commandes suffisent pour tout faire."},
  {"L'accueil",
   "L'accueil montre les applications, sur trois pages : continue de tourner la molette pour passer d'une page à l'autre.\n\n"
   "En haut de l'écran : l'heure, le Wi-Fi et la batterie.\n\n"
   "Dans chaque application, le bouton du bas ramène en arrière."},
  {"Lire un livre",
   "Copie des fichiers .txt dans le dossier « livres » de la carte microSD, puis ouvre Livres.\n\n"
   "La molette tourne les pages. La page est retenue, même si la liseuse s'éteint.\n\n"
   "Pendant la lecture, valide pour ouvrir le menu : lecture à voix haute, marque-pages, recherche, taille du texte."},
  {"L'assistant",
   "Maintiens le bouton du bas, parle après le bip, puis relâche.\n\n"
   "Tu peux poser une question sur la page que tu lis, ou demander :\n"
   "« Mets un réveil à 7 h 30 »\n« Ouvre tel livre »\n« Lance le morpion »\n\n"
   "L'assistant a besoin du Wi-Fi."},
  {"Le Wi-Fi",
   "Ouvre l'application Réseau pour choisir ton Wi-Fi et saisir son mot de passe.\n\n"
   "Le Wi-Fi sert à l'assistant, à la météo, et à mettre la liseuse à l'heure.\n\n"
   "La lecture des livres fonctionne sans Wi-Fi."},
  {"Veille et extinction",
   "Deux clics rapides sur le bouton du haut : la liseuse s'endort et affiche le logo. Elle s'endort aussi toute seule après quelques minutes.\n\n"
   "Pour la réveiller : appuie sur la molette ou sur le bouton du bas.\n\n"
   "Pour l'éteindre complètement : application Éteindre."},
  {"C'est parti !",
   "Tu sais l'essentiel.\n\n"
   "Dans Réglages, tu peux changer la taille du texte, le délai de veille, le volume, et revoir ce guide quand tu veux.\n\n"
   "Valide pour commencer. Bonne lecture !"},
};
#define NB_PAGES_TUTO ((int)(sizeof(PAGES_TUTO) / sizeof(PAGES_TUTO[0])))

// Les commandes de la liseuse : la molette en haut du bord gauche,
// le bouton du haut et le bouton du bas l'un sous l'autre, en haut du bord droit.
enum CommandeTuto { CMD_AUCUNE, CMD_HAUT, CMD_MOLETTE, CMD_BAS };

// Dessine la liseuse (boitier, ecran, commandes). 'actif' = commande mise en noir (CMD_AUCUNE = toutes en noir).
// Renvoie dans yc[] la hauteur du centre de chaque commande.
static void dessinBoitier(int x0, int y0, int L, int H, int actif, int yc[4], int epais) {
  for (int k = 0; k < epais; k++) ecran.drawRoundRect(x0 + k, y0 + k, L - 2 * k, H - 2 * k, L / 7 - k, GxEPD_BLACK);
  int m = L / 9;
  ecran.drawRect(x0 + m, y0 + m + 2, L - 2 * m, H - 2 * m - L / 6, GxEPD_BLACK);
  int nb = (H - 2 * m - L / 6 - 16) / (L / 9 + 4);
  for (int i = 0; i < nb; i++)
    ecran.fillRect(x0 + m + 7, y0 + m + 12 + i * (L / 9 + 4), (i % 4 == 3) ? (L - 2 * m) / 2 : L - 2 * m - 14, L > 100 ? 3 : 1, GxEPD_BLACK);
  const int hM = max(H / 7, 20), hB = max(H / 11, 13), ep = L > 100 ? 12 : 8;   // molette et boutons
  yc[CMD_MOLETTE] = y0 + H / 4;
  yc[CMD_HAUT] = y0 + H / 6;
  yc[CMD_BAS] = yc[CMD_HAUT] + hB + H / 30;
  for (int c = CMD_HAUT; c <= CMD_BAS; c++) {
    bool plein = (actif == CMD_AUCUNE || actif == c);
    int h = (c == CMD_MOLETTE) ? hM : hB;
    int x = (c == CMD_MOLETTE) ? x0 - ep + 2 : x0 + L - 2;
    if (plein) ecran.fillRoundRect(x, yc[c] - h / 2, ep, h, 3, GxEPD_BLACK);
    else ecran.drawRoundRect(x, yc[c] - h / 2, ep, h, 3, GxEPD_BLACK);
  }
}

// Petite liseuse dans le cadre d'une page du guide, une fleche montre la commande 'quoi'.
static void dessinMiniAppareil(int cx, int cy, int quoi) {
  const int L = 56, H = 94, x0 = cx - L / 2, y0 = cy - H / 2;
  int yc[4];
  dessinBoitier(x0, y0, L, H, quoi, yc, 3);
  int y = yc[quoi];
  if (quoi == CMD_MOLETTE) {                                  // fleche venant de la gauche
    int xa = x0 - 10;
    ecran.fillTriangle(xa, y, xa - 12, y - 8, xa - 12, y + 8, GxEPD_BLACK);
    ecran.fillRect(xa - 30, y - 3, 18, 7, GxEPD_BLACK);
  } else {                                                    // fleche venant de la droite
    int xa = x0 + L + 9;
    ecran.fillTriangle(xa, y, xa + 12, y - 8, xa + 12, y + 8, GxEPD_BLACK);
    ecran.fillRect(xa + 12, y - 3, 18, 7, GxEPD_BLACK);
  }
}

// Petit rond noir numerote, pour relier une commande du schema a sa legende.
static void pastille(int cx, int cy, int n) {
  ecran.fillCircle(cx, cy, 15, GxEPD_BLACK);
  char t[2] = {(char)('0' + n), 0};
  ecrireCentre(cx, cy + 7, t, POLICE_TITRE, GxEPD_WHITE);
}

// Schema complet des trois commandes, avec leur role (page 2 du guide).
static void dessinCommandes() {
  const int L = 150, H = 250, x0 = (480 - L) / 2, y0 = 116;
  int yc[4];
  dessinBoitier(x0, y0, L, H, CMD_AUCUNE, yc, 4);
  // reperes numerotes : 1 = molette (a gauche), 2 = bouton du haut, 3 = bouton du bas (a droite)
  for (int k = -1; k <= 1; k++) {
    ecran.drawLine(x0 - 54, yc[CMD_MOLETTE] + k, x0 - 12, yc[CMD_MOLETTE] + k, GxEPD_BLACK);
    ecran.drawLine(x0 + L + 12, yc[CMD_HAUT] + k, x0 + L + 46, yc[CMD_HAUT] - 22 + k, GxEPD_BLACK);
    ecran.drawLine(x0 + L + 12, yc[CMD_BAS] + k, x0 + L + 46, yc[CMD_BAS] + 22 + k, GxEPD_BLACK);
  }
  pastille(x0 - 70, yc[CMD_MOLETTE], 1);
  pastille(x0 + L + 60, yc[CMD_HAUT] - 22, 2);
  pastille(x0 + L + 60, yc[CMD_BAS] + 22, 3);

  struct Legende { const char* nom; const char* l1; const char* l2; const char* l3; };
  const Legende R[3] = {
    {tr("Molette"), tr("Tourner : se déplacer"), tr("Appuyer : valider"), ""},
    {tr("Bouton du haut"), tr("1 clic : valider"), tr("2 clics : mise en veille"), ""},
    {tr("Bouton du bas"), tr("1 clic : retour"), tr("Maintenu : parler à l'IA"), tr("2 clics : note / dictaphone")},
  };
  int y = 410;
  for (int i = 0; i < 3; i++) {
    pastille(MARGE_X + 20, y - 6, i + 1);
    ecrire(MARGE_X + 48, y, R[i].nom, POLICE_TITRE);
    std::string details = std::string(R[i].l1) + "   " + R[i].l2;
    ecrire(MARGE_X + 48, y + 26, details.c_str(), POLICE_ICONE);
    if (*R[i].l3) { ecrire(MARGE_X + 48, y + 50, R[i].l3, POLICE_ICONE); y += 24; }
    y += 82;
  }
}

static void dessinTuto(int page, int cx, int cy) {
  switch (page) {
    case 0: dessinMiniAppareil(cx, cy, CMD_MOLETTE); break;      // tourner la molette pour avancer
    case 1: dessinRouage(cx, cy); break;
    case 2:
      for (int i = 0; i < 6; i++) ecran.fillRoundRect(cx - 50 + (i % 3) * 36, cy - 32 + (i / 3) * 36, 28, 28, 6, GxEPD_BLACK);
      break;
    case 3: dessinLivre(cx, cy); break;
    case 4: dessinMiniAppareil(cx, cy, CMD_BAS); break;          // maintenir le bouton du bas pour parler
    case 5: dessinWifi(cx, cy + 36, 18); break;
    case 6:                                                       // deux clics sur le bouton du haut
      dessinMiniAppareil(cx, cy, CMD_HAUT);
      ecrire(cx + 40, cy + 2, "x2", POLICE_TITRE);
      break;
    default:                                              // coche
      for (int k = -4; k <= 4; k++) {
        ecran.drawLine(cx - 36, cy + k, cx - 10, cy + 28 + k, GxEPD_BLACK);
        ecran.drawLine(cx - 10, cy + 28 + k, cx + 38, cy - 30 + k, GxEPD_BLACK);
      }
  }
}

// Guide affiche au premier allumage. On peut le revoir dans Reglages > Revoir le tutoriel.
static void tutoriel() {
  int page = 0;
  bool complet = true;
  attendreRelache();
  for (;;) {
    afficher([&]() {
      char b[32];
      snprintf(b, sizeof(b), tr("Guide de démarrage  %d/%d"), page + 1, NB_PAGES_TUTO);
      ecrire(MARGE_X, 30, b, POLICE_ICONE);
      if (page == 1) {                                      // page des commandes : grand schema
        ecrireCentre(ecran.width() / 2, 82, tr(PAGES_TUTO[page].titre), POLICE_GRANDE);
        ecran.drawFastHLine(MARGE_X, 98, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
        dessinCommandes();
      } else {
        const int T = 120, x = (ecran.width() - T) / 2, y = 52;
        for (int k = 0; k < 3; k++) ecran.drawRoundRect(x + k, y + k, T - 2 * k, T - 2 * k, 24 - k, GxEPD_BLACK);
        dessinTuto(page, x + T / 2, y + T / 2);
        ecrireCentre(ecran.width() / 2, 222, tr(PAGES_TUTO[page].titre), POLICE_GRANDE);
        ecran.drawFastHLine(MARGE_X, 240, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
        ecrireParagraphe(MARGE_X + 6, 282, ecran.width() - 2 * MARGE_X - 12, tr(PAGES_TUTO[page].texte), POLICE_TITRE, 30);
      }
      for (int p = 0; p < NB_PAGES_TUTO; p++) {             // points de progression
        int px = ecran.width() / 2 - (NB_PAGES_TUTO - 1) * 11 + p * 22;
        ecran.fillCircle(px, 744, 7, GxEPD_BLACK);
        if (p != page) ecran.fillCircle(px, 744, 4, GxEPD_WHITE);
      }
      aideBas(page + 1 < NB_PAGES_TUTO ? tr("Molette ou bouton du haut : suite  -  Bas : retour")
                                       : tr("Bouton du haut ou appui sur la molette : terminer"));
    }, complet);
    complet = false;
    Touche t = attendreTouche(0, false);
    if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_BAS || t == T_OK) {
      if (page + 1 < NB_PAGES_TUTO) page++;
      else if (t == T_OK) break;
    } else if (t == T_HAUT || t == T_RETOUR) {
      if (page > 0) page--;
    }
  }
  prefs.putBool("tuto_vu", true);
}
