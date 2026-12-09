// Complements du lecteur : statistiques de lecture, marque-pages, recherche, resume par l'IA,
// rotation automatique de l'ecran, minuteur. Ce fichier est inclus par applis.h.
#pragma once

// ------------------------------------------------------------------ statistiques de lecture
struct JourLecture {
  uint16_t jour;          // nombre de jours depuis le 1er janvier 2000 (0 = case vide)
  uint16_t pages;
  uint32_t secondes;
};
struct Stats {
  uint32_t marque;        // sert a reconnaitre des donnees valides
  uint32_t secondes;      // temps total de lecture
  uint32_t pages;         // pages tournees au total
  JourLecture jours[7];   // les 7 derniers jours de lecture
  uint32_t pagesRestantes;
  char titre[40];         // dernier livre lu
};
#define STATS_MARQUE 0x454E4731u
static Stats stats;
static int statsEnAttente = 0;
static uint32_t statsInstant = 0;

static void statsCharger() {
  memset(&stats, 0, sizeof(stats));
  if (prefs.getBytesLength("stats") == sizeof(stats)) prefs.getBytes("stats", &stats, sizeof(stats));
  if (stats.marque != STATS_MARQUE) { memset(&stats, 0, sizeof(stats)); stats.marque = STATS_MARQUE; }
}

static void statsEnregistrer() {
  if (statsEnAttente == 0) return;
  prefs.putBytes("stats", &stats, sizeof(stats));
  statsEnAttente = 0;
}

// Numero du jour d'aujourd'hui, ou 0 si la liseuse ne connait pas la date.
static int jourActuel() {
  struct tm t;
  if (!heureActuelle(t)) return 0;
  return joursDepuis2000(t.tm_year + 1900, t.tm_yday);
}

// Case des statistiques pour aujourd'hui (la plus ancienne est reutilisee). nullptr si date inconnue.
static JourLecture* statsAujourdhui() {
  int j = jourActuel();
  if (j <= 0) return nullptr;
  int plusAncien = 0;
  for (int i = 0; i < 7; i++) {
    if (stats.jours[i].jour == j) return &stats.jours[i];
    if (stats.jours[i].jour < stats.jours[plusAncien].jour) plusAncien = i;
  }
  stats.jours[plusAncien] = {(uint16_t)j, 0, 0};
  return &stats.jours[plusAncien];
}

static void statsDebutLecture() { statsInstant = millis(); }

// Appelee a chaque changement de page. Le temps passe sur une page est plafonne a 3 minutes
// (au-dela, on considere que le lecteur a pose la liseuse).
static void statsPageTournee(bool versLAvant) {
  uint32_t duree = min((uint32_t)(millis() - statsInstant), (uint32_t)180000) / 1000;
  statsInstant = millis();
  JourLecture* j = statsAujourdhui();
  stats.secondes += duree;
  if (j) j->secondes += duree;
  if (versLAvant) {
    stats.pages++;
    if (j) j->pages++;
  }
  stats.pagesRestantes = (uint32_t)max(0, livre.nbPages() - pageLivre - 1);
  strncpy(stats.titre, titreLivre.c_str(), sizeof(stats.titre) - 1);
  stats.titre[sizeof(stats.titre) - 1] = 0;
  if (++statsEnAttente >= 5) statsEnregistrer();           // on n'ecrit pas en memoire a chaque page
}

// ------------------------------------------------------------------ marque-pages
#define NB_MARQUES 8
#define MARQUE_VIDE 0xFFFFFFFFu

static String cleLivre(char prefixe, const std::string& chemin);

// Lit les marque-pages d'un livre (positions dans le texte, triees). Renvoie leur nombre.
static int marquesLire(const std::string& chemin, uint32_t* m) {
  for (int i = 0; i < NB_MARQUES; i++) m[i] = MARQUE_VIDE;
  String cle = cleLivre('m', chemin);
  if (prefs.getBytesLength(cle.c_str()) == NB_MARQUES * sizeof(uint32_t)) prefs.getBytes(cle.c_str(), m, NB_MARQUES * sizeof(uint32_t));
  std::sort(m, m + NB_MARQUES);
  int n = 0;
  while (n < NB_MARQUES && m[n] != MARQUE_VIDE) n++;
  return n;
}

static void marquesEcrire(const std::string& chemin, uint32_t* m) {
  std::sort(m, m + NB_MARQUES);
  prefs.putBytes(cleLivre('m', chemin).c_str(), m, NB_MARQUES * sizeof(uint32_t));
}

// ------------------------------------------------------------------ minuteur
// Heure de fin du minuteur (en secondes). Gardee pendant la veille, perdue a l'extinction.
RTC_DATA_ATTR static uint32_t minuteurFin = 0;
RTC_DATA_ATTR static uint32_t minuteurDuree = 0;

static long minuteurReste() {               // secondes restantes, 0 si aucun minuteur
  if (!minuteurFin) return 0;
  long r = (long)minuteurFin - (long)time(nullptr);
  return r < 1 ? 1 : r;
}

// ------------------------------------------------------------------ rotation automatique (capteur de mouvement QMI8658)
static uint8_t imuAdresse = 0;
static bool rotationAuto = false;
static int imuAxe = -1, imuSigne = 1;       // reglage fait quand on active la rotation automatique

static bool imuDemarrer() {
  static const uint8_t ADRESSES[2] = {0x6B, 0x6A};
  for (int i = 0; i < 2; i++) {
    if (i2cLire(ADRESSES[i], 0x00) == 0x05) {         // identifiant de la puce
      imuAdresse = ADRESSES[i];
      i2cEcrire(imuAdresse, 0x02, 0x40);              // lecture de plusieurs registres a la suite
      i2cEcrire(imuAdresse, 0x03, 0x07);              // accelerometre : +/- 2 g, environ 60 mesures par seconde
      i2cEcrire(imuAdresse, 0x08, 0x01);              // accelerometre seul
      return true;
    }
  }
  return false;
}

static void imuArreter() {
  if (imuAdresse) i2cEcrire(imuAdresse, 0x08, 0x00);
}

static bool imuLire(int16_t a[3]) {
  if (!imuAdresse) return false;
  Wire.beginTransmission(imuAdresse);
  Wire.write(0x35);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)imuAdresse, 6) != 6) return false;
  for (int i = 0; i < 3; i++) {
    int bas = Wire.read(), haut = Wire.read();
    a[i] = (int16_t)(bas | (haut << 8));
  }
  return true;
}


#define IMU_SEUIL 9000      // environ 0,55 g : la liseuse est nettement redressee

// A appeler en tenant la liseuse droite, dans le sens de lecture : memorise ou est "le bas".
static bool imuCalibrer() {
  int16_t a[3];
  if (!imuAdresse && !imuDemarrer()) return false;
  delay(80);
  if (!imuLire(a)) return false;
  int axe = 0;
  for (int i = 1; i < 3; i++) if (abs(a[i]) > abs(a[axe])) axe = i;
  if (abs(a[axe]) < IMU_SEUIL) return false;
  // On ramene le reglage au sens "normal" de l'ecran.
  imuAxe = axe;
  imuSigne = (a[axe] > 0 ? 1 : -1) * (ecranRetourne ? -1 : 1);
  prefs.putInt("imu_axe", imuAxe);
  prefs.putInt("imu_signe", imuSigne);
  return true;
}

static void appliquerRotation() {
  ecran.setRotation(ecranRetourne ? (ROTATION_ECRAN + 2) % 4 : ROTATION_ECRAN);
}

// Sens dans lequel la liseuse est tenue : 1 = normal, -1 = retournee, 0 = a plat ou indetermine.
static int imuSens() {
  int16_t a[3];
  if (!rotationAuto || imuAxe < 0 || !imuLire(a)) return 0;
  int v = a[imuAxe] * imuSigne;
  return v > IMU_SEUIL ? 1 : (v < -IMU_SEUIL ? -1 : 0);
}

// Appelee regulierement : vrai si l'ecran vient d'etre retourne (il faut alors redessiner).
static bool rotationChangee() {
  static uint32_t dernier = 0;
  static int confirmations = 0;
  if (!rotationAuto || millis() - dernier < 1200) return false;
  dernier = millis();
  int sens = imuSens();
  bool voulu = sens == 0 ? ecranRetourne : (sens < 0);
  if (voulu == ecranRetourne) { confirmations = 0; return false; }
  if (++confirmations < 2) return false;              // deux mesures de suite pour eviter les faux mouvements
  confirmations = 0;
  ecranRetourne = voulu;
  appliquerRotation();
  return true;
}

// Au demarrage : met tout de suite l'ecran dans le bon sens.
static void rotationAuDemarrage() {
  rotationAuto = prefs.getBool("rot_auto", false);
  imuAxe = (int)prefs.getInt("imu_axe", -1);
  imuSigne = (int)prefs.getInt("imu_signe", 1);
  if (!rotationAuto) return;
  if (!imuDemarrer()) { rotationAuto = false; return; }
  delay(80);
  ecranRetourne = imuSens() < 0;
  appliquerRotation();
}

// Appelee juste avant la mise en veille.
static void avantVeille() {
  statsEnAttente++;
  statsEnregistrer();
  imuArreter();
}
