// Les applications : livres, fichiers, audio, meteo, calendrier, alarme, jeux, reglages, accueil.
#pragma once
#include "reseau.h"

// Lecture des MP3 : activee seulement si le fichier minimp3.h (decodeur libre) est dans le dossier
// du programme. Voir le guide, section Audio, pour l'ajouter en une commande.
#if __has_include("minimp3.h")
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"
#define AVEC_MP3 1
#else
#define AVEC_MP3 0
#endif

// ------------------------------------------------------------------ carte SD
static std::string enMinuscules(std::string s) {
  for (auto& c : s) c = (char)tolower((unsigned char)c);
  return s;
}

static bool finitPar(const std::string& s, const char* fin) {
  std::string m = enMinuscules(s);
  size_t n = strlen(fin);
  return m.size() >= n && m.compare(m.size() - n, n, fin) == 0;
}

struct Fichier {
  std::string nom;
  size_t taille;
};

// Contenu d'un dossier de la carte SD (tries par nom). Les fichiers caches (".xxx") sont ignores.
static void listerDossier(const std::string& chemin, std::vector<std::string>& dossiers, std::vector<Fichier>& fichiers) {
  dossiers.clear();
  fichiers.clear();
  if (!sdOk) return;
  File d = SD_MMC.open(chemin.c_str());
  if (!d || !d.isDirectory()) return;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    String n = f.name();
    int s = n.lastIndexOf('/');
    if (s >= 0) n = n.substring(s + 1);
    if (n.startsWith(".") || n.startsWith("System Volume")) continue;
    if (f.isDirectory()) dossiers.push_back(std::string(n.c_str()));
    else fichiers.push_back({std::string(n.c_str()), (size_t)f.size()});
    if (dossiers.size() + fichiers.size() >= 300) break;
  }
  std::sort(dossiers.begin(), dossiers.end());
  std::sort(fichiers.begin(), fichiers.end(), [](const Fichier& a, const Fichier& b) { return a.nom < b.nom; });
}

static std::string tailleLisible(size_t octets) {
  char b[24];
  if (octets >= 1024 * 1024) snprintf(b, sizeof(b), "%.1f Mo", octets / 1048576.0);
  else snprintf(b, sizeof(b), "%u Ko", (unsigned)((octets + 1023) / 1024));
  return b;
}

// "/livres/Mon_livre.txt" -> "Mon livre"
static std::string titreDe(const std::string& chemin) {
  size_t s = chemin.find_last_of('/');
  std::string n = s == std::string::npos ? chemin : chemin.substr(s + 1);
  size_t p = n.find_last_of('.');
  if (p != std::string::npos && p > 0) n = n.substr(0, p);
  std::replace(n.begin(), n.end(), '_', ' ');
  return nettoyer(n);
}

#include "extras.h"

// ------------------------------------------------------------------ lecteur de livres
static String cleLivre(char prefixe, const std::string& chemin) {
  uint32_t h = 2166136261u;
  for (unsigned char c : chemin) { h ^= c; h *= 16777619u; }
  char k[12];
  snprintf(k, sizeof(k), "%c%08x", prefixe, (unsigned)h);
  return String(k);
}

static void fermerLivre() {
  if (texteLivre) free(texteLivre);
  texteLivre = nullptr;
  livre.txt = nullptr;
  livre.len = 0;
  livre.pages.clear();
  titreLivre.clear();
  cheminLivre.clear();
}

static void paginerLivre(size_t position) {
  livre.larg = largeurs;
  livre.largeurMax = pageTexte.largeurMax;
  livre.lignesParPage = pageTexte.lignesParPage;
  livre.paginer();
  pageLivre = (position < livre.len) ? livre.pageDe(position) : 0;
}

static bool chargerLivre(const std::string& chemin, std::string& erreur) {
  fermerLivre();
  if (!sdOk) { erreur = tr("Carte SD absente."); return false; }
  File f = SD_MMC.open(chemin.c_str(), FILE_READ);
  if (!f) { erreur = tr("Impossible d'ouvrir ce fichier."); return false; }
  size_t taille = f.size();
  if (taille == 0) { f.close(); erreur = tr("Ce fichier est vide."); return false; }
  if (taille > TAILLE_MAX_LIVRE) { f.close(); erreur = tr("Ce livre est trop gros (6 Mo maximum)."); return false; }
  texteLivre = (uint8_t*)ps_malloc(taille);
  if (!texteLivre && taille < 120000) texteLivre = (uint8_t*)malloc(taille);     // petit fichier : memoire normale
  if (!texteLivre) {
    f.close();
    erreur = psramFound() ? tr("Pas assez de mémoire pour ce livre.")
                          : tr("La mémoire étendue (PSRAM) n'est pas activée, ce livre ne peut pas être chargé.\n\nDans Arduino IDE : Outils > PSRAM > OPI PSRAM, puis téléverse à nouveau.");
    return false;
  }
  size_t lu = 0;
  while (lu < taille) {
    int n = f.read(texteLivre + lu, min((size_t)32768, taille - lu));
    if (n <= 0) break;
    lu += (size_t)n;
  }
  f.close();
  livre.txt = texteLivre;
  livre.len = lu;
  cheminLivre = chemin;
  titreLivre = titreDe(chemin);
  paginerLivre(prefs.getUInt(cleLivre('p', chemin).c_str(), 0));
  return true;
}

static int pourcentLivre() {
  return livre.nbPages() > 0 ? (pageLivre + 1) * 100 / livre.nbPages() : 0;
}

static void retenirPosition() {
  prefs.putUInt(cleLivre('p', cheminLivre).c_str(), livre.pages[pageLivre]);
  prefs.putUChar(cleLivre('q', cheminLivre).c_str(), (uint8_t)pourcentLivre());
}

static void dessinerLivre(bool complet, const char* pied = nullptr) {
  afficher([&]() {
    char d[40];
    snprintf(d, sizeof(d), "%d/%d   %d %%", pageLivre + 1, livre.nbPages(), pourcentLivre());
    dessinerPage(livre, pageLivre, pied ? std::string(pied) : titreLivre, d);
  }, complet);
}

// "Ou j'en etais ?" : l'IA resume les dernieres pages lues avant la page affichee.
static bool resumeOuverture = false;       // reglage : proposer le resume a chaque ouverture d'un livre

static void ouJenEtais() {
  if (!texteLivre || livre.nbPages() == 0) { voirTexte(tr("Ouvre d'abord un livre.")); return; }
  size_t fin = livre.pages[pageLivre];
  if (fin < 300) { voirTexte(tr("Tu es au tout début du livre : il n'y a encore rien à résumer.")); return; }
  size_t debut = fin > 8000 ? fin - 8000 : 0;
  while (debut < fin && (texteLivre[debut] & 0xC0) == 0x80) debut++;       // pas au milieu d'un caractere
  bandeau(tr("Je relis les dernières pages..."));
  const std::string consignes =
    tr("Tu aides un lecteur à reprendre un livre. On te donne le passage qu'il a lu juste avant de s'arrêter. Résume en 5 à 7 phrases simples ce qui s'y passe (personnages, lieux, situation ou idées), en français, en texte simple, sans markdown ni liste. Termine par une phrase qui dit où il en est exactement. N'invente rien et ne révèle rien de la suite du livre.");
  std::string demande = tr("Livre : ") + titreLivre + tr("\n\nPassage lu juste avant :\n<<<\n") +
                        nettoyer(std::string((const char*)texteLivre + debut, fin - debut)) + "\n>>>";
  std::string reponse, erreur;
  if (demanderTexteIA(consignes, demande, reponse, erreur)) voirTexte(tr("Où j'en étais\n\n") + reponse);
  else if (!erreur.empty()) voirTexte(erreur);
}

// Debut d'une page, sur une ligne (pour la liste des marque-pages).
static std::string extraitPage(int page) {
  size_t debut = livre.pages[page], fin = min(livre.finDePage(page), debut + 60);
  std::string e = nettoyer(std::string((const char*)texteLivre + debut, fin - debut));
  for (auto& c : e) if (c == '\n' || c == '\r') c = ' ';
  return rogner(e);
}

static void retenirPosition();

static void menuMarquePages() {
  int choix = 1;
  for (;;) {
    uint32_t m[NB_MARQUES];
    int n = marquesLire(cheminLivre, m);
    std::vector<Entree> e;
    for (int i = 0; i < n; i++) {
      int page = livre.pageDe(m[i]);
      e.push_back({extraitPage(page), "p. " + std::to_string(page + 1)});
    }
    if (n > 0) e.push_back({tr("Effacer tous les marque-pages"), ""});
    int c = choisir(tr("Marque-pages"), e, choix, tr("Aucun marque-page dans ce livre.\nPour en poser un : menu du livre,\n\"Poser un marque-page ici\"."));
    if (c < 0) return;
    if (c == n) {
      for (int i = 0; i < NB_MARQUES; i++) m[i] = MARQUE_VIDE;
      marquesEcrire(cheminLivre, m);
      continue;
    }
    int action = 1;
    std::vector<Entree> a = {{tr("Aller à cette page"), ""}, {tr("Supprimer ce marque-page"), ""}};
    int r = choisir((tr("Marque-page, page ") + std::to_string(livre.pageDe(m[c]) + 1)).c_str(), a, action);
    if (r == 0) { pageLivre = livre.pageDe(m[c]); retenirPosition(); return; }
    if (r == 1) { m[c] = MARQUE_VIDE; marquesEcrire(cheminLivre, m); }
  }
}

static void poserMarquePage() {
  uint32_t m[NB_MARQUES];
  int n = marquesLire(cheminLivre, m);
  uint32_t ici = livre.pages[pageLivre];
  for (int i = 0; i < n; i++) if (livre.pageDe(m[i]) == pageLivre) { bandeau(tr("Il y a déjà un marque-page ici")); delay(900); return; }
  if (n >= NB_MARQUES) { voirTexte(tr("Ce livre a déjà 8 marque-pages. Supprimes-en un pour en poser un nouveau.")); return; }
  m[n] = ici;
  marquesEcrire(cheminLivre, m);
  bandeau(tr("Marque-page posé"));
  delay(900);
}

// Cherche un mot dans le livre, a partir de la page suivante (puis reprend au debut).
static std::string derniereRecherche;
static void chercherDansLivre() {
  std::string mot = derniereRecherche;
  if (!saisirTexte(tr("Chercher dans le livre"), mot)) return;
  mot = rogner(mot);
  if (mot.empty()) return;
  derniereRecherche = mot;
  bandeau(tr("Recherche..."));
  std::string plie = plierTexte(mot);
  size_t depart = livre.finDePage(pageLivre);
  size_t trouve = chercherPlie(texteLivre, livre.len, depart, plie);
  bool reprise = false;
  if (trouve == (size_t)-1) { trouve = chercherPlie(texteLivre, min(livre.len, depart + plie.size()), 0, plie); reprise = true; }
  if (trouve == (size_t)-1) { voirTexte("« " + mot + tr(" » n'apparaît pas dans ce livre.")); return; }
  int page = livre.pageDe(trouve);
  if (reprise && page == pageLivre) { voirTexte("« " + mot + tr(" » n'apparaît que sur cette page.")); return; }
  pageLivre = page;
  retenirPosition();
  if (reprise) { bandeau(tr("Fin du livre atteinte : reprise au début")); delay(1200); }
}

// Lit le livre a voix haute a partir de la page affichee : la voix (fabriquee par le serveur
// du PC) lit la page, puis la liseuse tourne la page toute seule et continue.
// Un appui sur n'importe quel bouton arrete la lecture.
static void lireAVoixHaute() {
  if (!texteLivre || livre.nbPages() == 0) { voirTexte(tr("Ouvre d'abord un livre.")); return; }
  attendreRelache();
  bool complet = true;
  for (;;) {
    dessinerLivre(complet, tr("Lecture à voix haute  -  un appui pour arrêter"));
    complet = false;
    size_t debut = livre.pages[pageLivre], fin = livre.finDePage(pageLivre);
    std::string texte = rogner(nettoyer(std::string((const char*)texteLivre + debut, fin - debut)));
    if (!texte.empty()) {
      std::string erreur;
      int r = direTexte(texte, erreur);
      derniereActivite = millis();                       // pas de mise en veille pendant la lecture
      if (r < 0) {
        if (erreur != tr(SERVEUR_ANCIEN)) erreur += tr("\n\nLa lecture à voix haute a besoin du serveur lancé sur le PC (serveur_2lep.py), avec la bonne adresse dans SERVEUR_IP.");
        voirTexte(erreur);
        return;
      }
      if (r == 0) { attendreRelache(); return; }         // arretee par un appui
    }
    if (pageLivre + 1 >= livre.nbPages()) { voirTexte(tr("Fin du livre.")); return; }
    pageLivre++;
    retenirPosition();
    statsPageTournee(true);
  }
}

// Ouvre un fichier texte et le fait lire. Revient quand on quitte le livre.
// La page est enregistree a chaque changement : on la retrouve meme apres extinction.
static void lire(const std::string& chemin) {
  bandeau(tr("Ouverture..."));
  std::string erreur;
  if (!chargerLivre(chemin, erreur)) { voirTexte(erreur); return; }
  prefs.putString("reprise", chemin.c_str());       // pour reprendre ici apres une veille
  prefs.putString("dernier", chemin.c_str());
  if (resumeOuverture && pageLivre > 0) ouJenEtais();
  statsDebutLecture();
  bool complet = true;
  for (;;) {
    dessinerLivre(complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_HAUT) { if (pageLivre > 0) { pageLivre--; retenirPosition(); statsPageTournee(false); } }
    else if (t == T_BAS) { if (pageLivre + 1 < livre.nbPages()) { pageLivre++; retenirPosition(); statsPageTournee(true); } }
    else if (t == T_RAFRAICHIR) {
      complet = true;
      if (cheminLivre != chemin) {                   // une commande vocale a ouvert autre chose entre-temps
        if (!chargerLivre(chemin, erreur)) return;
        prefs.putString("reprise", chemin.c_str());
      }
    }
    else if (t == T_RETOUR) {                        // bouton du bas : on quitte le livre (la page est gardee)
      retenirPosition();
      statsPageTournee(false);
      statsEnAttente++;
      statsEnregistrer();
      fermerLivre();
      prefs.putString("reprise", "");
      return;
    }
    else if (t == T_OK) {                            // petit menu du livre
      int c = 0;
      for (;;) {
        uint32_t marques[NB_MARQUES];
        int nbMarques = marquesLire(cheminLivre, marques);
        std::vector<Entree> m = {{tr("Lire à voix haute"), tr("à partir de cette page")},
                                 {tr("Où j'en étais ?"), tr("résumé par l'IA")},
                                 {tr("Poser un marque-page ici"), ""},
                                 {tr("Mes marque-pages"), std::to_string(nbMarques)},
                                 {tr("Chercher un mot"), derniereRecherche},
                                 {tr("Taille du texte"), NOMS_TAILLES[tailleTexte]},
                                 {tr("Revenir au début du livre"), ""},
                                 {tr("Quitter le livre"), ""}};
        char titre[64];
        snprintf(titre, sizeof(titre), tr("Page %d sur %d  -  %d %%"), pageLivre + 1, livre.nbPages(), pourcentLivre());
        int r = choisir(titre, m, c);
        if (r < 0) break;                            // "Retour" : on reprend la lecture
        if (r == 0) { lireAVoixHaute(); break; }
        else if (r == 1) { ouJenEtais(); break; }
        else if (r == 2) { poserMarquePage(); break; }
        else if (r == 3) { int avant = pageLivre; menuMarquePages(); if (pageLivre != avant) break; }
        else if (r == 4) { int avant = pageLivre; chercherDansLivre(); if (pageLivre != avant) break; }
        else if (r == 5) {
          size_t position = livre.pages[pageLivre];
          tailleTexte = (tailleTexte + 1) % 4;
          prefs.putInt("taille", tailleTexte);
          preparerPolices();
          paginerLivre(position);
        } else if (r == 6) {
          pageLivre = 0;
          retenirPosition();
          break;
        } else {
          retenirPosition();
          statsPageTournee(false);
          statsEnAttente++;
          statsEnregistrer();
          fermerLivre();
          prefs.putString("reprise", "");
          return;
        }
      }
      statsDebutLecture();
      complet = true;
    }
  }
}

static void appLivres() {
  int choix = -1;
  std::string dernier = prefs.getString("dernier", "").c_str();
  for (;;) {
    std::vector<std::string> dossiers;
    std::vector<Fichier> fichiers;
    if (sdOk && !SD_MMC.exists("/livres")) SD_MMC.mkdir("/livres");
    listerDossier("/livres", dossiers, fichiers);
    std::vector<Entree> e;
    std::vector<std::string> chemins;
    for (const auto& f : fichiers) {
      if (!finitPar(f.nom, ".txt")) continue;
      std::string chemin = "/livres/" + f.nom;
      int pct = prefs.getUChar(cleLivre('q', chemin).c_str(), 255);
      e.push_back({titreDe(chemin), pct <= 100 ? std::to_string(pct) + " %" : std::string("")});
      chemins.push_back(chemin);
      if (choix < 0 && chemin == dernier) choix = (int)chemins.size();      // dernier livre lu
    }
    int c = choisir(tr("Livres"), e, choix,
                    sdOk ? tr("Aucun livre.\nCopie des fichiers .txt dans le dossier\n\"livres\" de la carte SD.")
                         : tr("Carte SD absente.\nInsère une carte microSD (FAT32)\npuis redémarre la liseuse."));
    if (c < 0) return;
    lire(chemins[c]);
  }
}

// ------------------------------------------------------------------ lecteur audio (fichiers WAV)
static uint16_t octets16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t octets32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

// Le son est joue par une tache de fond : l'ecran et les boutons restent utilisables pendant la musique.
struct Lecteur {
  File f;
  uint32_t frequence = FREQ_AUDIO;
  int canaux = 1;
  bool mp3 = false;
  volatile uint32_t total = 0;        // octets a lire dans le fichier
  volatile uint32_t lus = 0;          // octets deja lus
  volatile uint32_t secJouees = 0;    // secondes deja jouees
  volatile uint32_t secTotal = 0;     // duree du morceau (estimee pour un MP3)
  volatile bool actif = false;        // la tache tourne
  volatile bool pause = false;
  volatile bool arret = false;        // demande d'arret
  volatile bool fini = false;         // le morceau est alle jusqu'au bout
};
static Lecteur lecteur;

static bool estAudio(const std::string& nom) {
  return finitPar(nom, ".wav") || finitPar(nom, ".mp3");
}

// Envoie des echantillons 16 bits au haut-parleur, en les ramenant a 16 kHz mono
// (moyenne : stereo -> mono et changement de frequence).
static uint32_t reechPos = 0;
static void jouerTrames(const uint8_t* entree, uint32_t n, int canaux, uint32_t frequence) {
  static int16_t sortie[1024];
  const int trame = canaux * 2;
  const uint32_t pas = (uint32_t)(((uint64_t)frequence << 16) / FREQ_AUDIO);
  int no = 0;
  while ((reechPos >> 16) < n) {
    uint32_t a = reechPos >> 16, b = min((reechPos + pas) >> 16, n);
    if (b <= a) b = a + 1;
    long somme = 0;
    for (uint32_t k = a; k < b; k++) {
      const uint8_t* p = entree + k * trame;
      int v = (int16_t)octets16(p);
      if (canaux == 2) v = (v + (int16_t)octets16(p + 2)) / 2;
      somme += v;
    }
    sortie[no++] = (int16_t)(somme / (long)(b - a));
    reechPos += pas;
    if (no == 1024) { i2s.write((const uint8_t*)sortie, sizeof(sortie)); no = 0; }
  }
  reechPos -= n << 16;
  if (no > 0) i2s.write((const uint8_t*)sortie, (size_t)no * 2);
}

// Fichier WAV ou PCM : renvoie vrai si le morceau est alle jusqu'au bout.
static bool boucleWav() {
  static uint8_t entree[4096];
  const int trame = lecteur.canaux * 2;
  while (!lecteur.arret) {
    if (lecteur.pause) { delay(30); continue; }
    uint32_t reste = lecteur.total - lecteur.lus;
    size_t veut = min((size_t)reste, sizeof(entree));
    veut -= veut % trame;
    if (veut == 0) return true;
    int lu = lecteur.f.read(entree, veut);
    if (lu <= 0) return true;
    lecteur.lus += (uint32_t)lu;
    jouerTrames(entree, (uint32_t)lu / trame, lecteur.canaux, lecteur.frequence);
    lecteur.secJouees = lecteur.lus / (lecteur.frequence * (uint32_t)trame);
  }
  return false;
}

#if AVEC_MP3
static bool boucleMp3() {
  static mp3dec_t decodeur;
  static uint8_t entree[8192];
  static mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
  mp3dec_init(&decodeur);
  size_t dispo = 0;
  uint64_t echantillons = 0;
  bool finFichier = false, forcer = false;
  while (!lecteur.arret) {
    if (lecteur.pause) { delay(30); continue; }
    if ((dispo < 4096 || forcer) && !finFichier && dispo < sizeof(entree)) {
      int lu = lecteur.f.read(entree + dispo, sizeof(entree) - dispo);
      if (lu <= 0) finFichier = true;
      else { dispo += (size_t)lu; lecteur.lus += (uint32_t)lu; }
      forcer = false;
    }
    if (dispo == 0) return true;
    mp3dec_frame_info_t info;
    int n = mp3dec_decode_frame(&decodeur, entree, (int)dispo, pcm, &info);
    if (info.frame_bytes <= 0) {                      // pas de trame complete dans le tampon
      if (finFichier || dispo >= sizeof(entree)) return true;
      forcer = true;
      continue;
    }
    dispo -= (size_t)info.frame_bytes;
    memmove(entree, entree + info.frame_bytes, dispo);
    if (n > 0 && info.hz > 0 && (info.channels == 1 || info.channels == 2)) {
      jouerTrames((const uint8_t*)pcm, (uint32_t)n, info.channels, (uint32_t)info.hz);
      echantillons += (uint64_t)n;
      lecteur.secJouees = (uint32_t)(echantillons / (uint64_t)info.hz);
      if (lecteur.secJouees >= 3 && lecteur.lus > 0)   // duree totale estimee d'apres l'avancement dans le fichier
        lecteur.secTotal = (uint32_t)((uint64_t)lecteur.secJouees * lecteur.total / lecteur.lus);
    }
  }
  return false;
}
#endif

static void tacheAudio(void*) {
  reechPos = 0;
  bool bout;
#if AVEC_MP3
  bout = lecteur.mp3 ? boucleMp3() : boucleWav();
#else
  bout = boucleWav();
#endif
  audioSilence(120);
  lecteur.fini = bout;
  lecteur.actif = false;
  vTaskDelete(NULL);
}

static void lecteurArreter() {
  if (lecteur.actif) {
    lecteur.arret = true;
    lecteur.pause = false;
    uint32_t t = millis();
    while (lecteur.actif && millis() - t < 2000) delay(10);
  }
  ampli(false);
  if (lecteur.f) lecteur.f.close();
}

// Ouvre un fichier .wav (16 bits, mono ou stereo) ou .pcm (16 kHz mono) et lance la lecture.
static bool lecteurLancer(const std::string& chemin, std::string& erreur) {
  lecteurArreter();
  if (!audioPret) { erreur = std::string(tr("Le son n'est pas disponible : ")) + tr(audioEtat) + "."; return false; }
  if (!sdOk) { erreur = tr("Carte SD absente."); return false; }
  lecteur.f = SD_MMC.open(chemin.c_str(), FILE_READ);
  if (!lecteur.f) { erreur = tr("Impossible d'ouvrir ce fichier."); return false; }
  lecteur.frequence = FREQ_AUDIO;
  lecteur.canaux = 1;
  lecteur.total = (uint32_t)lecteur.f.size();
  lecteur.lus = 0;
  lecteur.secJouees = lecteur.secTotal = 0;
  lecteur.mp3 = finitPar(chemin, ".mp3");
  if (lecteur.mp3) {
#if AVEC_MP3
    uint8_t h[10];                                   // saute l'etiquette ID3 (titre, pochette...) du debut
    if (lecteur.f.read(h, 10) == 10 && memcmp(h, "ID3", 3) == 0) {
      uint32_t n = ((uint32_t)(h[6] & 0x7F) << 21) | ((uint32_t)(h[7] & 0x7F) << 14) | ((uint32_t)(h[8] & 0x7F) << 7) | (uint32_t)(h[9] & 0x7F);
      lecteur.f.seek(10 + n);
      lecteur.lus = 10 + n;
    } else {
      lecteur.f.seek(0);
    }
#else
    lecteur.f.close();
    erreur = tr("La lecture des MP3 n'est pas encore activée.\n\nIl faut ajouter le fichier minimp3.h dans le dossier du programme puis téléverser (une commande, voir le guide, section Audio).");
    return false;
#endif
  } else if (finitPar(chemin, ".wav")) {
    File& f = lecteur.f;
    uint8_t h[16];
    bool ok = f.read(h, 12) == 12 && memcmp(h, "RIFF", 4) == 0 && memcmp(h + 8, "WAVE", 4) == 0;
    bool format = false, donnees = false;
    while (ok && !donnees && f.read(h, 8) == 8) {
      uint32_t n = octets32(h + 4);
      if (memcmp(h, "fmt ", 4) == 0) {
        uint8_t d[16];
        if (n < 16 || f.read(d, 16) != 16) break;
        format = octets16(d) == 1 && octets16(d + 14) == 16 && (octets16(d + 2) == 1 || octets16(d + 2) == 2);
        lecteur.canaux = octets16(d + 2);
        lecteur.frequence = octets32(d + 4);
        f.seek(f.position() + (n - 16) + (n & 1));
      } else if (memcmp(h, "data", 4) == 0) {
        lecteur.total = n;
        donnees = true;
      } else {
        f.seek(f.position() + n + (n & 1));
      }
    }
    if (!ok || !format || !donnees || lecteur.frequence < 4000 || lecteur.frequence > 96000) {
      f.close();
      erreur = tr("Ce fichier WAV n'est pas pris en charge.\n\nIl faut un WAV non compressé en 16 bits.");
      return false;
    }
  }
  if (!lecteur.mp3) {
    lecteur.lus = 0;
    lecteur.secTotal = lecteur.total / (lecteur.frequence * (uint32_t)lecteur.canaux * 2);
  }
  lecteur.pause = lecteur.arret = lecteur.fini = false;
  lecteur.actif = true;
  ampli(true);
  // Le decodage MP3 a besoin de beaucoup plus de memoire de travail que le WAV.
  xTaskCreatePinnedToCore(tacheAudio, "audio", lecteur.mp3 ? 32768 : 6144, nullptr, 4, nullptr, 0);
  return true;
}

// Les six commandes du lecteur : 0 precedent, 1 pause/lecture, 2 suivant, 3 volume -, 4 volume +, 5 fermer
static void dessinCommande(int id, int x, int y, bool sel, bool enPause) {
  uint16_t c = sel ? GxEPD_WHITE : GxEPD_BLACK;
  int r = id == 1 ? 36 : 30;
  ecran.fillCircle(x, y, r, GxEPD_BLACK);
  if (!sel) ecran.fillCircle(x, y, r - 3, GxEPD_WHITE);
  switch (id) {
    case 0: ecran.fillRect(x - 13, y - 12, 5, 24, c); ecran.fillTriangle(x + 12, y - 12, x + 12, y + 12, x - 7, y, c); break;
    case 1:
      if (enPause) ecran.fillTriangle(x - 9, y - 16, x - 9, y + 16, x + 16, y, c);
      else { ecran.fillRect(x - 12, y - 14, 8, 28, c); ecran.fillRect(x + 4, y - 14, 8, 28, c); }
      break;
    case 2: ecran.fillRect(x + 8, y - 12, 5, 24, c); ecran.fillTriangle(x - 12, y - 12, x - 12, y + 12, x + 7, y, c); break;
    case 3: ecran.fillRect(x - 11, y - 2, 22, 5, c); break;
    case 4: ecran.fillRect(x - 11, y - 2, 22, 5, c); ecran.fillRect(x - 2, y - 11, 5, 22, c); break;
    default:
      for (int k = -2; k <= 2; k++) {
        ecran.drawLine(x - 10 + k, y - 10, x + 10 + k, y + 10, c);
        ecran.drawLine(x + 10 + k, y - 10, x - 10 + k, y + 10, c);
      }
  }
}

static void dessinerLecteur(const std::string& titre, int numero, int nombre, int sel, bool complet) {
  afficher([&]() {
    enTete(tr("Lecture en cours"));
    // "pochette" : carre noir avec une note blanche
    const int cx = ecran.width() / 2, cy = 235;
    ecran.fillRoundRect(cx - 125, cy - 125, 250, 250, 26, GxEPD_BLACK);
    ecran.fillCircle(cx - 44, cy + 56, 26, GxEPD_WHITE);
    ecran.fillCircle(cx + 50, cy + 38, 26, GxEPD_WHITE);
    ecran.fillRect(cx - 30, cy - 70, 12, 128, GxEPD_WHITE);
    ecran.fillRect(cx + 64, cy - 88, 12, 128, GxEPD_WHITE);
    for (int k = 0; k < 26; k++) ecran.drawLine(cx - 30, cy - 70 + k, cx + 75, cy - 88 + k, GxEPD_WHITE);

    ecrireCentre(cx, 415, tronquer(titre, ecran.width() - 2 * MARGE_X, POLICE_GRANDE).c_str(), POLICE_GRANDE);
    char b[48];
    snprintf(b, sizeof(b), tr("Morceau %d sur %d"), numero, nombre);
    ecrireCentre(cx, 450, b, POLICE_ICONE);

    // barre de progression
    const int X0 = 40, L = ecran.width() - 80, Y = 495;
    uint32_t fait = lecteur.secJouees, duree = lecteur.secTotal;
    int p = lecteur.total ? (int)((uint64_t)lecteur.lus * L / lecteur.total) : 0;
    ecran.fillRoundRect(X0, Y, L, 8, 4, GxEPD_BLACK);
    ecran.fillRoundRect(X0 + 2, Y + 2, L - 4, 4, 2, GxEPD_WHITE);
    ecran.fillRoundRect(X0, Y, max(p, 8), 8, 4, GxEPD_BLACK);
    ecran.fillCircle(X0 + p, Y + 4, 10, GxEPD_BLACK);
    snprintf(b, sizeof(b), "%u:%02u", (unsigned)(fait / 60), (unsigned)(fait % 60));
    ecrire(X0, Y + 40, b, POLICE_ICONE);
    snprintf(b, sizeof(b), "%u:%02u", (unsigned)(duree / 60), (unsigned)(duree % 60));
    ecrireDroite(X0 + L, Y + 40, b, POLICE_ICONE);

    // commandes
    static const char* const NOMS[6] = {"Préc.", "Pause", "Suiv.", "Vol. -", "Vol. +", "Fermer"};
    for (int i = 0; i < 6; i++) {
      int x = 45 + i * 78;
      dessinCommande(i, x, 610, i == sel, lecteur.pause);
      ecrireCentre(x, 670, (i == 1 && lecteur.pause) ? tr("Lecture") : NOMS[i], POLICE_PETITE);
    }
    // volume
    ecrire(X0, 728, tr("Volume"), POLICE_ICONE);
    for (int i = 0; i < 10; i++) {
      int x = 130 + i * 31;
      if (volumeActuel >= (i + 1) * 10) ecran.fillRoundRect(x, 712, 24, 18, 4, GxEPD_BLACK);
      else ecran.drawRoundRect(x, 712, 24, 18, 4, GxEPD_BLACK);
    }
    aideBas(tr("Molette : choisir une commande  -  Appui : valider"));
  }, complet);
}

// Ecran du lecteur : joue la liste a partir du morceau 'index'. Revient quand on ferme.
static void ecranLecteur(const std::vector<std::string>& chemins, int index) {
  int sel = 1;
  attendreRelache();
  for (;;) {
    if (index < 0) index = 0;
    if (index >= (int)chemins.size()) break;
    std::string erreur;
    if (!lecteurLancer(chemins[index], erreur)) { voirTexte(erreur); break; }
    std::string titre = titreDe(chemins[index]);
    bool complet = true, changer = false;
    uint32_t dernier = 0;
    while (!changer) {
      if (complet || millis() - dernier > 15000) {             // l'avancement est mis a jour toutes les 15 s
        dessinerLecteur(titre, index + 1, (int)chemins.size(), sel, complet);
        complet = false;
        dernier = millis();
      }
      derniereActivite = millis();                              // pas de mise en veille pendant la musique
      Touche t = attendreTouche(1000, false);
      if (lecteur.fini) { index++; changer = true; break; }     // morceau termine : suivant
      if (t == T_RIEN || t == T_PARLER) continue;
      if (t == T_RAFRAICHIR) { complet = true; continue; }
      if (t == T_RETOUR) { lecteurArreter(); prefs.putInt("volume", volumeActuel); return; }
      if (t == T_HAUT) sel = (sel + 5) % 6;
      else if (t == T_BAS) sel = (sel + 1) % 6;
      else if (t == T_OK) {
        if (sel == 0) { if (lecteur.secJouees < 4 && index > 0) index--; changer = true; }
        else if (sel == 1) { lecteur.pause = !lecteur.pause; ampli(!lecteur.pause); }
        else if (sel == 2) { index++; changer = true; }
        else if (sel == 3) audioVolume(max(20, volumeActuel - 10));
        else if (sel == 4) audioVolume(volumeActuel + 10);
        else { lecteurArreter(); prefs.putInt("volume", volumeActuel); return; }
      }
      dernier = 0;                                              // redessine tout de suite
    }
    lecteurArreter();
  }
  lecteurArreter();
  prefs.putInt("volume", volumeActuel);
  derniereActivite = millis();
}

static void appAudio() {
  int choix = -1;
  for (;;) {
    std::vector<std::string> dossiers;
    std::vector<Fichier> fichiers;
    if (sdOk && !SD_MMC.exists("/musique")) SD_MMC.mkdir("/musique");
    listerDossier("/musique", dossiers, fichiers);
    std::vector<Entree> e;
    std::vector<std::string> chemins;
    for (const auto& f : fichiers) {
      if (!estAudio(f.nom)) continue;
      e.push_back({titreDe(f.nom), tailleLisible(f.taille)});
      chemins.push_back("/musique/" + f.nom);
    }
    int c = choisir(tr("Audio"), e, choix,
                    sdOk ? tr("Aucun fichier audio.\nCopie des fichiers .mp3 ou .wav dans\nle dossier \"musique\" de la carte SD.")
                         : tr("Carte SD absente."));
    if (c < 0) return;
    ecranLecteur(chemins, c);
  }
}

// ------------------------------------------------------------------ carte SD inseree / retiree
// Quand il n'y a pas de carte, une tache de fond essaie regulierement de la demarrer.
// Quand il y en a une, l'ecran principal verifie de temps en temps qu'elle repond encore.
static volatile int sdEvenement = 0;        // 1 = une carte vient d'etre inseree
static bool sdUnBit = false;                // mode de liaison qui a fonctionne

static void tacheCarteSD(void*) {
  for (;;) {
    if (sdOk) { delay(500); continue; }
    bool ok = SD_MMC.begin("/sdcard", sdUnBit);
    if (!ok) {
      SD_MMC.end();
      sdUnBit = !sdUnBit;
      ok = SD_MMC.begin("/sdcard", sdUnBit);
      if (!ok) SD_MMC.end();
    }
    if (ok) { sdEvenement = 1; sdOk = true; }
    else delay(2500);
  }
}

// Dessin d'une carte microSD noire avec une fleche blanche (vers le haut = inseree, vers le bas = retiree).
static void dessinCarteSD(int cx, int cy, bool versLeHaut) {
  ecran.fillRoundRect(cx - 95, cy - 130, 190, 260, 16, GxEPD_BLACK);
  ecran.fillTriangle(cx + 96, cy - 131, cx + 96, cy - 78, cx + 43, cy - 131, GxEPD_WHITE);     // coin coupe
  ecran.fillRect(cx + 78, cy - 44, 18, 36, GxEPD_WHITE);                                       // encoche
  ecran.fillTriangle(cx + 78, cy - 8, cx + 96, cy - 8, cx + 96, cy + 14, GxEPD_WHITE);
  const int ax = cx - 10;
  if (versLeHaut) {
    ecran.fillTriangle(ax, cy - 80, ax - 58, cy - 4, ax + 58, cy - 4, GxEPD_WHITE);
    ecran.fillRect(ax - 22, cy - 4, 44, 84, GxEPD_WHITE);
  } else {
    ecran.fillRect(ax - 22, cy - 80, 44, 84, GxEPD_WHITE);
    ecran.fillTriangle(ax, cy + 80, ax - 58, cy + 4, ax + 58, cy + 4, GxEPD_WHITE);
  }
}

static void ecranCarteSD(bool inseree) {
  int nbLivres = 0;
  if (inseree) {
    std::vector<std::string> dossiers;
    std::vector<Fichier> fichiers;
    listerDossier("/livres", dossiers, fichiers);
    for (const auto& f : fichiers) if (finitPar(f.nom, ".txt")) nbLivres++;
  }
  afficher([&]() {
    barreEtat();
    dessinCarteSD(ecran.width() / 2, 310, inseree);
    ecrireCentre(ecran.width() / 2, 520, inseree ? tr("Carte microSD insérée") : tr("Carte microSD retirée"), POLICE_GRANDE);
    char b[64];
    if (inseree) snprintf(b, sizeof(b), tr("%d livre%s sur la carte"), nbLivres, nbLivres > 1 ? "s" : "");
    else snprintf(b, sizeof(b), "%s", tr("Les livres et la musique ne sont plus disponibles"));
    ecrireCentre(ecran.width() / 2, 565, b, POLICE_ICONE);
  }, true);
  uint32_t t = millis();
  while (millis() - t < 2500 && !unBoutonEnfonce()) delay(20);    // 2,5 secondes, ou un appui
  attendreRelache();
}

// Appelee regulierement pendant l'attente d'un appui. Vrai si un ecran a ete affiche.
static bool carteSdChangee() {
  static uint32_t dernier = 0;
  static int echecs = 0;
  static uint8_t secteur[512];
  if (sdEvenement == 1) {
    sdEvenement = 0;
    ecranCarteSD(true);
    return true;
  }
  if (!sdOk || lecteur.actif || millis() - dernier < 2000) return false;
  dernier = millis();
  if (SD_MMC.readRAW(secteur, 0)) { echecs = 0; return false; }    // la carte repond
  if (++echecs < 2) return false;                                   // deux echecs de suite : elle est partie
  echecs = 0;
  lecteurArreter();
  SD_MMC.end();
  sdOk = false;
  ecranCarteSD(false);
  return true;
}

// ------------------------------------------------------------------ fichiers (explorateur de la carte SD)
static void appFichiers() {
  std::string chemin = "/";
  int choix = -1;
  for (;;) {
    std::vector<std::string> dossiers;
    std::vector<Fichier> fichiers;
    listerDossier(chemin, dossiers, fichiers);
    std::vector<Entree> e;
    for (const auto& d : dossiers) e.push_back({"[" + d + "]", tr("dossier")});
    for (const auto& f : fichiers) e.push_back({f.nom, tailleLisible(f.taille)});
    std::string titre = tr("Fichiers : ") + chemin;
    int c = choisir(titre.c_str(), e, choix, sdOk ? tr("Ce dossier est vide.") : tr("Carte SD absente."));
    if (c < 0) {
      if (chemin == "/") return;
      size_t s = chemin.find_last_of('/', chemin.size() - 2);       // remonte d'un dossier
      chemin = chemin.substr(0, s + 1);
      choix = -1;
      continue;
    }
    if (c < (int)dossiers.size()) {
      chemin += dossiers[c] + "/";
      choix = -1;
      continue;
    }
    std::string complet = chemin + fichiers[c - dossiers.size()].nom;
    if (finitPar(complet, ".txt")) lire(complet);
    else if (estAudio(complet) || finitPar(complet, ".pcm")) { std::vector<std::string> un = {complet}; ecranLecteur(un, 0); }
    else voirTexte(tr("Ce type de fichier ne peut pas être ouvert.\n\nLa liseuse lit les textes (.txt) et les sons (.mp3, .wav)."));
  }
}

// ------------------------------------------------------------------ assistant IA
static void appAssistant() {
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(tr("Assistant IA"));
      dessinBulle(ecran.width() / 2, 190);
      const char* lignes[] = {
        tr("1. Maintiens le bouton du bas."),
        tr("2. Au bip, parle."),
        tr("3. Relâche le bouton."),
        "",
        tr("Pose une question, ou demande :"),
        tr("« Mets un réveil à 7 h 30 »"),
        tr("« Ouvre le livre ... »"),
        tr("« Lance le morpion »"),
        tr("« Mets la météo »"),
      };
      for (int i = 0; i < 9; i++) ecrire(MARGE_X + 10, 320 + i * 44, lignes[i], POLICE_TITRE);
      aideBas(MODE_IA == 1 ? tr("IA en ligne (Groq)  -  Appui sur la molette : accueil") : tr("IA sur le serveur maison  -  Appui sur la molette : accueil"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_OK || t == T_RETOUR) return;
    if (t == T_RAFRAICHIR) complet = true;
  }
}

// ------------------------------------------------------------------ meteo
struct Meteo {
  bool ok = false;
  std::string erreur;
  double temp = 0, vent = 0, humidite = 0;
  int code = 0;
  int nbJours = 0;
  double maxi[4], mini[4], codes[4];
  std::string dates[4];
};
static Meteo meteo;

// Capteur de temperature et d'humidite de la carte (SHTC3). Faux s'il ne repond pas.
static bool capteurInterieur(float& temperature, float& humidite) {
  const uint8_t adr = 0x70;
  Wire.beginTransmission(adr); Wire.write(0x35); Wire.write(0x17);       // reveil
  if (Wire.endTransmission() != 0) return false;
  delay(2);
  Wire.beginTransmission(adr); Wire.write(0x78); Wire.write(0x66);       // mesure
  if (Wire.endTransmission() != 0) return false;
  delay(20);
  if (Wire.requestFrom((int)adr, 6) != 6) return false;
  uint8_t d[6];
  for (int i = 0; i < 6; i++) d[i] = (uint8_t)Wire.read();
  Wire.beginTransmission(adr); Wire.write(0xB0); Wire.write(0x98);       // veille
  Wire.endTransmission();
  temperature = -45.0f + 175.0f * (float)((d[0] << 8) | d[1]) / 65536.0f;
  humidite = 100.0f * (float)((d[3] << 8) | d[4]) / 65536.0f;
  return temperature > -40.0f && temperature < 85.0f;
}

// Nettoie une coordonnee ecrite dans config.h : accepte "46.098" comme "46,098".
static std::string coordonnee(const char* brut) {
  std::string s;
  for (const char* p = brut; *p; p++) {
    char c = *p == ',' ? '.' : *p;
    if ((c >= '0' && c <= '9') || c == '.' || c == '-') s += c;
  }
  return s;
}

static void meteoCharger() {
  meteo = Meteo();
  if (!wifiPret(8000)) { meteo.erreur = tr("Pas de Wi-Fi."); return; }
  std::string lat = coordonnee(CHAINE(METEO_LATITUDE)), lon = coordonnee(CHAINE(METEO_LONGITUDE));
  std::string url = "https://api.open-meteo.com/v1/forecast?latitude=" + lat + "&longitude=" + lon +
                    "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m"
                    "&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=4";
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.begin(client, url.c_str());
  http.setConnectTimeout(8000);
  http.setTimeout(20000);
  int code = http.GET();
  String corps = (code > 0) ? http.getString() : String();
  http.end();
  if (code != 200) {
    std::string raison;
    if (code > 0) jsonExtraire(std::string(corps.c_str()), "reason", raison);
    if (code <= 0) meteo.erreur = tr("Service météo injoignable. Vérifie la connexion Internet du Wi-Fi.");
    else meteo.erreur = tr("Le service météo a refusé la demande (erreur ") + std::to_string(code) + ").\n\n" + raison +
                        tr("\n\nCoordonnées envoyées : latitude ") + lat + tr(", longitude ") + lon +
                        tr(".\n\nVérifie METEO_LATITUDE et METEO_LONGITUDE dans config.h : la latitude va de -90 à 90, la longitude de -180 à 180 (pour la France : latitude entre 41 et 51, longitude entre -5 et 10).");
    return;
  }
  std::string s = corps.c_str();
  size_t c = jsonObjet(s, "current"), d = jsonObjet(s, "daily");
  double v;
  if (c == std::string::npos || d == std::string::npos || !jsonNombre(s, "temperature_2m", c, meteo.temp)) {
    meteo.erreur = tr("Réponse météo illisible.");
    return;
  }
  if (jsonNombre(s, "weather_code", c, v)) meteo.code = (int)v;
  jsonNombre(s, "wind_speed_10m", c, meteo.vent);
  jsonNombre(s, "relative_humidity_2m", c, meteo.humidite);
  int n = jsonTableau(s, "temperature_2m_max", d, meteo.maxi, 4);
  n = min(n, jsonTableau(s, "temperature_2m_min", d, meteo.mini, 4));
  n = min(n, jsonTableau(s, "weather_code", d, meteo.codes, 4));
  n = min(n, jsonTableauTextes(s, "time", d, meteo.dates, 4));
  meteo.nbJours = n;
  meteo.ok = true;
}

static void dessinerMeteo(bool complet) {
  afficher([&]() {
    std::string titre = std::string(tr("Météo - ")) + METEO_VILLE;
    enTete(titre.c_str());
    char b[80];
    if (!meteo.ok) {
      ecrire(MARGE_X, 140, meteo.erreur.empty() ? tr("Chargement...") : meteo.erreur.c_str(), POLICE_TITRE);
    } else {
      dessinMeteo(120, 170, 70, meteo.code);
      snprintf(b, sizeof(b), "%.0f", meteo.temp);
      grosTexte(250, 120, b, 9);
      ecrire(250 + (int)strlen(b) * 54 + 6, 150, "°C", POLICE_GRANDE);
      ecrire(MARGE_X, 300, meteoTexte(meteo.code), POLICE_GRANDE);
      snprintf(b, sizeof(b), tr("Vent %.0f km/h   Humidité %.0f %%"), meteo.vent, meteo.humidite);
      ecrire(MARGE_X, 345, b, POLICE_TITRE);
    }
    float ti, hi;
    if (capteurInterieur(ti, hi)) {
      snprintf(b, sizeof(b), tr("Intérieur : %.1f °C   %.0f %%"), ti, hi);
      ecrire(MARGE_X, 395, b, POLICE_TITRE);
    }
    ecran.drawFastHLine(MARGE_X, 420, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
    for (int i = 1; meteo.ok && i < meteo.nbJours; i++) {             // jours suivants
      int y = 480 + (i - 1) * 100;
      int a = atoi(meteo.dates[i].substr(0, 4).c_str());
      int m = meteo.dates[i].size() >= 7 ? atoi(meteo.dates[i].substr(5, 2).c_str()) : 1;
      int j = meteo.dates[i].size() >= 10 ? atoi(meteo.dates[i].substr(8, 2).c_str()) : 1;
      if (m < 1 || m > 12) m = 1;
      dessinMeteo(70, y, 34, (int)meteo.codes[i]);
      std::string jour = tr(NOMS_JOURS[jourSemaine(a, m, j)]);
      jour[0] = (char)toupper((unsigned char)jour[0]);
      ecrire(140, y - 6, jour.c_str(), POLICE_TITRE);
      snprintf(b, sizeof(b), "%.0f° / %.0f°   %s", meteo.mini[i], meteo.maxi[i], tr(meteoTexte((int)meteo.codes[i])));
      ecrire(140, y + 28, b, POLICE_ICONE);
    }
    aideBas(tr("Molette : actualiser  -  Appui : accueil"));
  }, complet);
}

static void appMeteo() {
  bool charger = true;
  for (;;) {
    if (charger) { bandeau(tr("Chargement de la météo...")); meteoCharger(); }
    charger = false;
    if (!meteo.ok) { voirTexte(meteo.erreur); return; }        // explication complete de l'erreur
    dessinerMeteo(true);
    Touche t = attendreTouche();
    if (t == T_OK || t == T_RETOUR) return;
    if (t == T_HAUT || t == T_BAS) charger = true;
  }
}

// ------------------------------------------------------------------ calendrier (avec l'heure)
static void appCalendrier() {
  int decalage = 0;             // 0 = mois en cours, -1 = mois precedent, +1 = mois suivant...
  int minuteVue = -1;
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(tr("Calendrier"));
      struct tm t;
      if (!heureActuelle(t)) {
        minuteVue = -1;
        ecrire(MARGE_X, 140, tr("Date et heure indisponibles."), POLICE_TITRE);
        ecrire(MARGE_X, 180, tr("Elles sont reçues par Internet : vérifie le Wi-Fi"), POLICE_ICONE);
        ecrire(MARGE_X, 206, tr("dans l'application Réseau."), POLICE_ICONE);
      } else {
        minuteVue = t.tm_min;
        char b[80];
        snprintf(b, sizeof(b), "%02d:%02d", t.tm_hour, t.tm_min);
        grosTexte((ecran.width() - 5 * 48 + 8) / 2, 100, b, 8);
        snprintf(b, sizeof(b), "%s %d %s %d", tr(NOMS_JOURS[(t.tm_wday + 6) % 7]), t.tm_mday, tr(NOMS_MOIS[t.tm_mon]), t.tm_year + 1900);
        ecrireCentre(ecran.width() / 2, 205, b, POLICE_TITRE);

        int mois0 = t.tm_year * 12 + t.tm_mon + decalage;          // mois affiche
        int an = mois0 / 12 + 1900, mois = mois0 % 12 + 1;
        ecran.drawFastHLine(MARGE_X, 232, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
        snprintf(b, sizeof(b), "%s %d", tr(NOMS_MOIS[mois - 1]), an);
        b[0] = (char)toupper((unsigned char)b[0]);
        ecrireCentre(ecran.width() / 2, 282, b, POLICE_GRANDE);
        const int X0 = 30, Y0 = 340, CL = 60, CH = 62;
        static const char* const INIT_FR[7] = {"L", "M", "M", "J", "V", "S", "D"};
        static const char* const INIT_EN[7] = {"M", "T", "W", "T", "F", "S", "S"};
        const char* const* INIT = SELON_LANGUE(INIT_FR, INIT_EN);
        for (int c = 0; c < 7; c++) ecrireCentre(X0 + c * CL + CL / 2, Y0, INIT[c], POLICE_TITRE);
        ecran.drawFastHLine(X0, Y0 + 14, 7 * CL, GxEPD_BLACK);
        int col = jourSemaine(an, mois, 1), ligne = 0;
        for (int j = 1; j <= joursDansMois(an, mois); j++) {
          int cx = X0 + col * CL + CL / 2, cy = Y0 + 60 + ligne * CH;
          snprintf(b, sizeof(b), "%d", j);
          if (decalage == 0 && j == t.tm_mday) {
            ecran.fillRoundRect(cx - 26, cy - 30, 52, 42, 8, GxEPD_BLACK);
            ecrireCentre(cx, cy, b, POLICE_TITRE, GxEPD_WHITE);
          } else {
            ecrireCentre(cx, cy, b, POLICE_TITRE);
          }
          if (++col == 7) { col = 0; ligne++; }
        }
      }
      aideBas(tr("Molette : mois précédent / suivant  -  Appui : accueil"));
    }, complet);
    complet = false;
    Touche t = attendreTouche(5000);
    if (t == T_OK || t == T_RETOUR) return;
    if (t == T_HAUT) decalage--;
    else if (t == T_BAS) decalage++;
    else if (t == T_RAFRAICHIR) complet = true;
    else {                                        // rien : met l'heure a jour quand la minute change
      struct tm maintenant;
      while (!(heureActuelle(maintenant) && maintenant.tm_min != minuteVue)) {
        t = attendreTouche(5000);
        if (t != T_RIEN) break;
      }
      if (t == T_OK || t == T_RETOUR) return;
      if (t == T_HAUT) decalage--;
      else if (t == T_BAS) decalage++;
      else if (t == T_RAFRAICHIR) complet = true;
    }
  }
}

// ------------------------------------------------------------------ alarmes
struct Alarme {
  uint8_t utilisee, active, h, m, jours;      // jours : un bit par jour (lundi = bit 0), 0 = une seule fois
};
#define NB_ALARMES 4
static Alarme alarmes[NB_ALARMES];
static int alarmeSonnante = -1;

static void alarmesCharger() {
  memset(alarmes, 0, sizeof(alarmes));
  if (prefs.getBytesLength("alarmes") == sizeof(alarmes)) prefs.getBytes("alarmes", alarmes, sizeof(alarmes));
}

static void alarmesEnregistrer() {
  prefs.putBytes("alarmes", alarmes, sizeof(alarmes));
  prefs.putInt("al_fait", -1);
}

static const uint8_t REPETITIONS[4] = {0x7F, 0x1F, 0x60, 0x00};
static const char* repetitionTexte(uint8_t jours) {
  if (jours == 0x7F) return tr("Tous les jours");
  if (jours == 0x1F) return tr("Du lundi au vendredi");
  if (jours == 0x60) return tr("Le week-end");
  return tr("Une seule fois");
}

static bool alarmeConcerne(const Alarme& a, int jour) {       // jour : 0 = lundi
  return a.jours == 0 || ((a.jours >> jour) & 1);
}

static bool alarmeDue() {
  static uint32_t dernierControle = 0;
  if (millis() - dernierControle < 1000) return false;
  dernierControle = millis();
  if (minuteurFin) {                                           // le minuteur est-il termine ?
    uint32_t maintenant = (uint32_t)time(nullptr);
    if (maintenant >= minuteurFin || minuteurFin - maintenant > minuteurDuree + 120) {
      minuteurFin = 0;
      alarmeSonnante = -2;
      return true;
    }
  }
  struct tm t;
  bool heureLue = false;
  for (int i = 0; i < NB_ALARMES; i++) {
    const Alarme& a = alarmes[i];
    if (!a.utilisee || !a.active) continue;
    if (!heureLue) { if (!heureActuelle(t)) return false; heureLue = true; }
    if (t.tm_hour != a.h || t.tm_min != a.m || !alarmeConcerne(a, (t.tm_wday + 6) % 7)) continue;
    if (prefs.getInt("al_fait", -1) == t.tm_yday * 1440 + a.h * 60 + a.m) continue;
    alarmeSonnante = i;
    return true;
  }
  return false;
}

// Secondes avant la prochaine sonnerie (0 si aucune alarme ou heure inconnue).
static long secondesAvantAlarme() {
  struct tm t;
  long mieux = 0;
  bool heureLue = false;
  for (int i = 0; i < NB_ALARMES; i++) {
    const Alarme& a = alarmes[i];
    if (!a.utilisee || !a.active) continue;
    if (!heureLue) { if (!heureActuelle(t)) break; heureLue = true; }
    long maintenant = t.tm_hour * 3600L + t.tm_min * 60L + t.tm_sec;
    for (int d = 0; d <= 7; d++) {
      if (!alarmeConcerne(a, ((t.tm_wday + 6) % 7 + d) % 7)) continue;
      long delai = d * 86400L + a.h * 3600L + a.m * 60L - maintenant;
      if (delai <= 5) continue;
      if (mieux == 0 || delai < mieux) mieux = delai;
      break;
    }
  }
  long reste = minuteurReste();                                // le minuteur reveille aussi la liseuse
  if (reste > 0 && (mieux == 0 || reste < mieux)) mieux = reste;
  return mieux ? mieux + 2 : 0;
}

static void sonnerAlarme() {
  bool minuteur = alarmeSonnante == -2;
  if (!minuteur && (alarmeSonnante < 0 || alarmeSonnante >= NB_ALARMES)) return;
  struct tm t;
  bool heureConnue = heureActuelle(t);
  int h = heureConnue ? t.tm_hour : 0, mn = heureConnue ? t.tm_min : 0;
  if (!minuteur) {
    Alarme& a = alarmes[alarmeSonnante];
    h = a.h;
    mn = a.m;
    if (heureConnue) prefs.putInt("al_fait", t.tm_yday * 1440 + a.h * 60 + a.m);
    if (a.jours == 0) { a.active = 0; prefs.putBytes("alarmes", alarmes, sizeof(alarmes)); }   // une seule fois
  }
  if (lecteur.actif) lecteurArreter();                         // coupe la musique (une seule source de son a la fois)
  afficher([&]() {
    enTete(minuteur ? tr("Minuteur terminé") : tr("Alarme"));
    dessinReveil(ecran.width() / 2, 230);
    char b[12];
    snprintf(b, sizeof(b), "%02d:%02d", h, mn);
    if (!minuteur || heureConnue) grosTexte((ecran.width() - 5 * 60 + 10) / 2, 350, b, 10);
    ecrireCentre(ecran.width() / 2, 520, tr("Appuie sur un bouton pour arrêter"), POLICE_TITRE);
  }, true);
  int volumeAvant = volumeActuel;
  audioVolume(max(volumeAvant, 90));                           // une alarme sonne fort, quel que soit le volume regle
  if (audioPret) {
    audioSonnerie(unBoutonEnfonce, 180000UL);                  // 3 minutes au plus, un appui l'arrete
  } else {
    uint32_t debut = millis();                                 // pas de son possible : on attend juste un appui
    while (!unBoutonEnfonce() && millis() - debut < 180000UL) delay(20);
  }
  audioVolume(volumeAvant);
  attendreRelache();
}

// Interrupteur facon telephone.
static void dessinInterrupteur(int x, int y, bool actif) {
  if (actif) {
    ecran.fillRoundRect(x, y, 70, 36, 18, GxEPD_BLACK);
    ecran.fillCircle(x + 52, y + 18, 13, GxEPD_WHITE);
  } else {
    ecran.fillRoundRect(x, y, 70, 36, 18, GxEPD_BLACK);
    ecran.fillRoundRect(x + 3, y + 3, 64, 30, 15, GxEPD_WHITE);
    ecran.fillCircle(x + 18, y + 18, 11, GxEPD_BLACK);
  }
}

// Reglage de l'heure avec deux "roues" (heures puis minutes), comme sur un telephone.
static void choisirHeure(int& h, int& m) {
  int etape = 0;                  // 0 = heures, 1 = minutes
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(etape == 0 ? tr("Régler les heures") : tr("Régler les minutes"));
      static const int DY[5] = {170, 236, 330, 470, 536};
      static const int TAILLE[5] = {3, 4, 10, 4, 3};
      for (int col = 0; col < 2; col++) {
        int cx = col == 0 ? 135 : 345;
        int valeur = col == 0 ? h : m, modulo = col == 0 ? 24 : 60;
        for (int k = 0; k < 5; k++) {
          char b[4];
          snprintf(b, sizeof(b), "%02d", (valeur + (k - 2) + modulo) % modulo);
          grosTexte(cx - TAILLE[k] * 6 + TAILLE[k] / 2, DY[k], b, TAILLE[k]);
        }
        int ep = col == etape ? 6 : 2;                    // la roue active a des traits epais
        ecran.fillRect(cx - 80, 308, 160, ep, GxEPD_BLACK);
        ecran.fillRect(cx - 80, 428 - ep, 160, ep, GxEPD_BLACK);
        const char* nom = col == 0 ? tr("heures") : tr("minutes");
        if (col == etape) {
          ecran.fillRoundRect(cx - 70, 600, 140, 44, 12, GxEPD_BLACK);
          ecrireCentre(cx, 630, nom, POLICE_TITRE, GxEPD_WHITE);
        } else {
          ecrireCentre(cx, 630, nom, POLICE_TITRE);
        }
      }
      ecran.fillCircle(240, 350, 7, GxEPD_BLACK);
      ecran.fillCircle(240, 390, 7, GxEPD_BLACK);
      aideBas(etape == 0 ? tr("Molette : changer  -  Appui : passer aux minutes") : tr("Molette : changer  -  Appui : valider"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    int& v = etape == 0 ? h : m;
    int modulo = etape == 0 ? 24 : 60;
    if (t == T_HAUT) v = (v + modulo - 1) % modulo;
    else if (t == T_BAS) v = (v + 1) % modulo;
    else if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_OK) { if (etape == 0) { etape = 1; complet = true; } else return; }
    else if (t == T_RETOUR) { if (etape == 1) { etape = 0; complet = true; } else return; }
  }
}

static void reglerAlarme(int i) {
  int choix = 2;
  for (;;) {
    Alarme& a = alarmes[i];
    char heure[8];
    snprintf(heure, sizeof(heure), "%02d:%02d", a.h, a.m);
    std::vector<Entree> e = {{tr("Activée"), a.active ? tr("oui") : tr("non")}, {tr("Heure"), heure},
                             {tr("Répétition"), repetitionTexte(a.jours)}, {tr("Supprimer cette alarme"), ""}};
    std::string titre = std::string(tr("Alarme de ")) + heure;
    int c = choisir(titre.c_str(), e, choix);
    if (c < 0) return;
    if (c == 0) a.active = !a.active;
    else if (c == 1) { int h = a.h, m = a.m; choisirHeure(h, m); a.h = (uint8_t)h; a.m = (uint8_t)m; a.active = 1; }
    else if (c == 2) {
      int k = 0;
      while (k < 4 && REPETITIONS[k] != a.jours) k++;
      a.jours = REPETITIONS[(k + 1) % 4];
    } else {
      for (int k = i; k + 1 < NB_ALARMES; k++) alarmes[k] = alarmes[k + 1];
      memset(&alarmes[NB_ALARMES - 1], 0, sizeof(Alarme));
      alarmesEnregistrer();
      return;
    }
    alarmesEnregistrer();
  }
}

static void appAlarme() {
  int choix = 1;                  // 0 = retour, 1..n = alarmes, n+1 = ajouter
  bool complet = true;
  for (;;) {
    int n = 0;
    while (n < NB_ALARMES && alarmes[n].utilisee) n++;
    int total = n + 1 + (n < NB_ALARMES ? 1 : 0);
    if (choix >= total) choix = total - 1;
    afficher([&]() {
      enTete(tr("Alarmes"));
      auto ligneTexte = [&](int y, const char* texte, bool sel) {
        if (sel) ecran.fillRoundRect(MARGE_X - 10, y, ecran.width() - 2 * MARGE_X + 20, 46, 8, GxEPD_BLACK);
        ecrire(MARGE_X, y + 31, texte, POLICE_TITRE, sel ? GxEPD_WHITE : GxEPD_BLACK);
      };
      ligneTexte(92, tr("< Retour"), choix == 0);
      for (int i = 0; i < n; i++) {
        const Alarme& a = alarmes[i];
        int y = 150 + i * 132;
        int ep = (choix == i + 1) ? 6 : 2;
        for (int k = 0; k < ep; k++) ecran.drawRoundRect(12 + k, y + k, ecran.width() - 24 - 2 * k, 120 - 2 * k, 18 - k, GxEPD_BLACK);
        char b[8];
        snprintf(b, sizeof(b), "%02d:%02d", a.h, a.m);
        grosTexte(36, y + 20, b, 7);
        ecrire(38, y + 102, repetitionTexte(a.jours), POLICE_ICONE);
        dessinInterrupteur(ecran.width() - 112, y + 30, a.active);
        ecrireCentre(ecran.width() - 77, y + 92, a.active ? tr("activée") : tr("désactivée"), POLICE_PETITE);
      }
      if (n < NB_ALARMES) ligneTexte(150 + n * 132 + 4, tr("+ Ajouter une alarme"), choix == n + 1);
      struct tm t;
      aideBas(heureActuelle(t) ? tr("Molette : choisir  -  Appui : régler")
                               : tr("Heure inconnue : connecte le Wi-Fi, sinon les alarmes ne sonneront pas"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_HAUT) choix = (choix + total - 1) % total;
    else if (t == T_BAS) choix = (choix + 1) % total;
    else if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_RETOUR) return;
    else if (t == T_OK) {
      if (choix == 0) return;
      if (choix == n + 1) {                         // nouvelle alarme : on regle tout de suite l'heure
        int h = 7, m = 0;
        choisirHeure(h, m);
        alarmes[n] = {1, 1, (uint8_t)h, (uint8_t)m, 0x7F};
        alarmesEnregistrer();
      } else {
        reglerAlarme(choix - 1);
      }
      complet = true;
    }
  }
}

#include "jeux.h"

// ------------------------------------------------------------------ reglages et infos
static bool sonDemarrage = true;            // jouer le son a l'allumage
static int raccourciMaintien = 0;           // bouton BOOT maintenu : 0 = assistant IA, 1 = note dictee, 2 = dictaphone
static const char* const NOMS_RACCOURCIS[3] = {"Assistant IA", "Note dictée", "Dictaphone"};

static void chargerReglages() {
  langue = prefs.getInt("langue", LANGUE_FR) == LANGUE_EN ? LANGUE_EN : LANGUE_FR;
  sonDemarrage = prefs.getBool("son_dem", true);
  raccourciMaintien = constrain((int)prefs.getInt("raccourci", 0), 0, 2);
  statsCharger();
  resumeOuverture = prefs.getBool("resume", false);
  tailleTexte = constrain((int)prefs.getInt("taille", 1), 0, 3);
  veilleMin = (int)prefs.getInt("veille", 5);
  volumeActuel = constrain((int)prefs.getInt("volume", VOLUME), 0, 100);
  if (volumeActuel < 30) volumeActuel = 60;        // un volume presque nul rendait tout muet : on le remonte
  alarmesCharger();
}

static void voirInfos() {
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(tr("Infos système"));
      int y = 112;
      auto ligne = [&](const char* nom, const std::string& valeur) {
        ecrire(MARGE_X, y, nom, POLICE_PETITE);
        ecrire(MARGE_X, y + 27, tronquer(nettoyer(valeur), ecran.width() - 2 * MARGE_X, POLICE_TITRE).c_str(), POLICE_TITRE);
        y += 66;
      };
      bool w = WiFi.status() == WL_CONNECTED;
      char b[80];
      ligne("Wi-Fi", w ? wifiNom + "  (" + std::to_string((int)WiFi.RSSI()) + " dBm)" : tr("Non connecté à ") + wifiNom);
      ligne(tr("Adresse de la liseuse"), w ? std::string(WiFi.localIP().toString().c_str()) : std::string("-"));
      ligne(tr("Assistant IA"), MODE_IA == 1 ? std::string(tr("En ligne (Groq)")) : std::string(tr("Serveur maison : ")) + SERVEUR_IP);
      ligne(tr("Carte SD"), sdOk ? tr("Présente") : tr("Absente"));
      ligne(tr("Micro et haut-parleur"), std::string(tr(audioEtat)) + ", volume " + std::to_string(volumeActuel) + " %");
      if (psramFound()) snprintf(b, sizeof(b), tr("PSRAM %.1f Mo (libre %.1f Mo)"), ESP.getPsramSize() / 1048576.0, ESP.getFreePsram() / 1048576.0);
      else snprintf(b, sizeof(b), "%s", tr("PSRAM ABSENTE (Outils > PSRAM > OPI PSRAM)"));
      ligne(tr("Mémoire"), b);
      ligne(tr("Bouton du bas maintenu"), NOMS_RACCOURCIS[raccourciMaintien]);
      int bat = batteriePourcent();
      ligne(tr("Batterie"), bat >= 0 ? std::to_string(bat) + " %" + (surSecteur() ? tr("  (câble USB branché)") : "") : std::string(tr("Inconnue")));
      ligne(tr("Version du programme"), NOM_PRODUIT " " VERSION_LOGICIEL);
      ligne(tr("Créateur"), CREATEUR);
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_OK || t == T_RETOUR) return;
    if (t == T_RAFRAICHIR) complet = true;
  }
}

// Choix de la langue de l'interface. Ecran toujours bilingue, pour qu'on s'y retrouve quelle que soit la langue.
// premierAllumage = true : pas de retour possible, il faut choisir.
static void choisirLangue(bool premierAllumage = false) {
  int sel = langue;
  bool complet = true;
  for (;;) {
    afficher([&]() {
      ecrireBrut(MARGE_X, 70, "Langue  /  Language", POLICE_GRANDE);
      ecran.drawFastHLine(MARGE_X, 90, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
      static const char* const NOMS[2] = {"Français", "English"};
      for (int i = 0; i < 2; i++) {
        int y = 200 + i * 130;
        bool actif = (i == sel);
        if (actif) ecran.fillRoundRect(MARGE_X, y, ecran.width() - 2 * MARGE_X, 96, 16, GxEPD_BLACK);
        else for (int k = 0; k < 3; k++) ecran.drawRoundRect(MARGE_X + k, y + k, ecran.width() - 2 * MARGE_X - 2 * k, 96 - 2 * k, 16 - k, GxEPD_BLACK);
        int cx = ecran.width() / 2;
        ecrireBrut(cx - largeurTexte(NOMS[i], POLICE_GRANDE) / 2, y + 60, NOMS[i], POLICE_GRANDE, actif ? GxEPD_WHITE : GxEPD_BLACK);
      }
      ecrireBrut(MARGE_X, ecran.height() - 40, "Molette : choisir  -  Bouton du haut : valider", POLICE_PETITE);
      ecrireBrut(MARGE_X, ecran.height() - 14, "Wheel: choose  -  Top button: confirm", POLICE_PETITE);
    }, complet);
    complet = false;
    Touche t = attendreTouche(0, false);
    if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_HAUT || t == T_BAS) sel = 1 - sel;
    else if (t == T_RETOUR && !premierAllumage) return;
    else if (t == T_OK) {
      langue = sel;
      prefs.putInt("langue", langue);
      return;
    }
  }
}

static void tutoriel();

static void appReglages() {
  int choix = 1;
  static const int VEILLES[4] = {2, 5, 15, 0};
  for (;;) {
    char v[16], vol[16];
    if (veilleMin > 0) snprintf(v, sizeof(v), tr("%d min"), veilleMin); else snprintf(v, sizeof(v), "%s", tr("jamais"));
    snprintf(vol, sizeof(vol), "%d %%", volumeActuel);
    std::vector<Entree> e = {{tr("Langue"), langue == LANGUE_EN ? "English" : "Français"},
                             {tr("Taille du texte des livres"), NOMS_TAILLES[tailleTexte]},
                             {tr("Mise en veille automatique"), v},
                             {tr("Volume du haut-parleur"), vol},
                             {tr("Son de démarrage"), sonDemarrage ? tr("oui") : tr("non")},
                             {tr("Tester le haut-parleur"), ""},
                             {tr("Infos système"), ""},
                             {tr("Rotation automatique de l'écran"), rotationAuto ? tr("oui") : tr("non")},
                             {tr("Résumé à l'ouverture d'un livre"), resumeOuverture ? tr("oui") : tr("non")},
                             {tr("Bouton du bas maintenu"), NOMS_RACCOURCIS[raccourciMaintien]},
                             {tr("Revoir le tutoriel"), ""}};
    int c = choisir(tr("Réglages"), e, choix);
    if (c < 0) return;
    if (c == 0) {                                    // Langue / Language
      choisirLangue();
      continue;
    }
    c--;                                             // la suite garde la numerotation d'origine
    if (c == 0) {
      tailleTexte = (tailleTexte + 1) % 4;
      prefs.putInt("taille", tailleTexte);
      preparerPolices();
    } else if (c == 1) {
      int i = 0;
      while (i < 4 && VEILLES[i] != veilleMin) i++;
      veilleMin = VEILLES[(i + 1) % 4];
      prefs.putInt("veille", veilleMin);
    } else if (c == 2) {
      audioVolume(volumeActuel >= 100 ? 40 : volumeActuel + 20);
      prefs.putInt("volume", volumeActuel);
      audioBip(880, 120);
    } else if (c == 3) {
      sonDemarrage = !sonDemarrage;
      prefs.putBool("son_dem", sonDemarrage);
      if (sonDemarrage) audioSonDemarrage();        // pour l'entendre tout de suite
    } else if (c == 4) {
      if (!audioPret) {
        voirTexte(std::string(tr("Le son n'a pas démarré : ")) + tr(audioEtat) + tr(".\n\nÉteins puis rallume la liseuse. Si ça ne change rien, le brochage audio de config.h est à revoir."));
      } else {
        if (volumeActuel < 60) { audioVolume(80); prefs.putInt("volume", volumeActuel); }
        for (int i = 0; i < 3; i++) { audioBip(660 + i * 220, 180); delay(120); }
        voirTexte(tr("Trois bips viennent d'être joués, volume ") + std::to_string(volumeActuel) + tr(" %.\n\nSi tu n'as rien entendu : vérifie que le petit haut-parleur est bien branché sur la carte. S'il l'est, c'est la broche de l'ampli (AMPLI_PIN dans config.h) qui est à revoir."));
      }
    } else if (c == 5) {
      voirInfos();
    } else if (c == 6) {
      if (rotationAuto) {
        rotationAuto = false;
        prefs.putBool("rot_auto", false);
        if (ecranRetourne) { ecranRetourne = false; appliquerRotation(); }
      } else {
        voirTexte(tr("Rotation automatique\n\nTiens la liseuse bien droite devant toi, dans le sens où tu lis cet écran, puis appuie sur la molette.\n\nEnsuite, si tu la retournes tête en bas, l'écran se retournera tout seul (en deux secondes environ)."));
        if (imuCalibrer()) {
          rotationAuto = true;
          prefs.putBool("rot_auto", true);
        } else {
          voirTexte(imuAdresse ? tr("Je n'ai pas pu repérer le sens de la liseuse : tiens-la bien verticale (pas à plat) et réessaie.")
                               : tr("Le capteur de mouvement de la carte ne répond pas : la rotation automatique n'est pas disponible."));
        }
      }
    } else if (c == 7) {
      resumeOuverture = !resumeOuverture;
      prefs.putBool("resume", resumeOuverture);
    } else if (c == 8) {
      raccourciMaintien = (raccourciMaintien + 1) % 3;
      prefs.putInt("raccourci", raccourciMaintien);
    } else {
      tutoriel();
    }
  }
}

// ------------------------------------------------------------------ extinction
// Affiche le logo (il reste a l'ecran, l'encre electronique ne consomme rien) puis coupe l'alimentation.
static void eteindre() {
  attendreRelache();
  afficher([]() { dessinerLogo(); }, true);
  ecran.powerOff();
  delay(300);
  int v = i2cLire(ADR_PMIC, 0x10);
  if (v >= 0) i2cEcrire(ADR_PMIC, 0x10, (uint8_t)(v | 0x01));
  delay(2500);
  // Si on arrive ici, l'appareil est reste allume (cable USB branche, par exemple).
  voirTexte(tr("L'appareil n'a pas pu s'éteindre.\n\nDébranche le câble USB et réessaie, ou utilise Veille, qui consomme presque rien."));
}

#include "applis2.h"

// ------------------------------------------------------------------ commandes vocales
// L'IA recoit la liste de ce qu'elle peut faire. Quand la demande est une commande, elle repond
// par une ligne "ACTION: ..." que la liseuse execute au lieu de l'afficher.
static std::vector<std::string> iaLivres, iaMusiques;

static std::string consignesActions() {
  iaLivres.clear();
  iaMusiques.clear();
  std::vector<std::string> dossiers;
  std::vector<Fichier> fichiers;
  std::string listeLivres, listeMusiques;
  listerDossier("/livres", dossiers, fichiers);
  for (const auto& f : fichiers) {
    if (!finitPar(f.nom, ".txt") || iaLivres.size() >= 30) continue;
    iaLivres.push_back("/livres/" + f.nom);
    listeLivres += " " + std::to_string(iaLivres.size()) + ". " + titreDe(f.nom) + ";";
  }
  listerDossier("/musique", dossiers, fichiers);
  for (const auto& f : fichiers) {
    if (!estAudio(f.nom) || iaMusiques.size() >= 30) continue;
    iaMusiques.push_back("/musique/" + f.nom);
    listeMusiques += " " + std::to_string(iaMusiques.size()) + ". " + titreDe(f.nom) + ";";
  }
  std::string c =
    tr("Tu peux aussi piloter la liseuse. Si l'utilisateur demande une des actions ci-dessous, réponds UNIQUEMENT par la ligne de commande correspondante, sans aucun autre texte :\nACTION: ALARME HH:MM UNEFOIS   (régler un réveil ; remplace UNEFOIS par QUOTIDIEN, SEMAINE ou WEEKEND si c'est demandé)\nACTION: LIVRE n   (ouvrir le livre numéro n)\nACTION: MUSIQUE n   (jouer le morceau numéro n)\nACTION: APPLI nom   (ouvrir une application : livres, meteo, calendrier, audio, alarmes, fichiers, reseau, jeux, reglages, veille, dictaphone, notes, minuteur, statistiques, niveau)\nACTION: JEU nom   (lancer un jeu : morpion, puissance4, memory, pendu, pierre)\nACTION: VOLUME n   (régler le volume, n de 0 à 100)\nACTION: LIREVOIX   (lire à voix haute le livre ouvert, à partir de la page affichée)\nACTION: RESUME   (résumer ce que l'utilisateur a lu avant, quand il demande où il en était)\nACTION: MINUTEUR n   (lancer un minuteur de n minutes)\n");
  c += tr("Livres disponibles :") + (listeLivres.empty() ? std::string(tr(" aucun")) : listeLivres) + "\n";
  c += tr("Morceaux disponibles :") + (listeMusiques.empty() ? std::string(tr(" aucun")) : listeMusiques) + "\n";
  c += tr("Si la demande n'est pas une de ces actions, réponds normalement.");
  return c;
}

static bool executerAction(const std::string& reponse) {
  size_t p = reponse.find("ACTION:");
  if (p == std::string::npos) return false;
  std::string ligne = reponse.substr(p + 7);
  size_t fin = ligne.find('\n');
  if (fin != std::string::npos) ligne = ligne.substr(0, fin);
  ligne = enMinuscules(rogner(ligne));
  size_t esp = ligne.find(' ');
  std::string mot = ligne.substr(0, esp);
  std::string reste = esp == std::string::npos ? std::string("") : rogner(ligne.substr(esp + 1));
  auto contient = [&](const char* s) { return reste.find(s) != std::string::npos; };
  attendreRelache();

  if (mot == "alarme") {
    int h = -1, m = 0;
    if (sscanf(reste.c_str(), "%d : %d", &h, &m) != 2) {          // accepte aussi "7h30" et "7 h"
      m = 0;
      if (sscanf(reste.c_str(), "%d h %d", &h, &m) < 1) h = -1;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59) { voirTexte(tr("Je n'ai pas compris l'heure de l'alarme.")); return true; }
    uint8_t jours = contient("quotid") ? 0x7F : (contient("semaine") ? 0x1F : (contient("weekend") || contient("week-end") ? 0x60 : 0x00));
    int n = 0;
    while (n < NB_ALARMES - 1 && alarmes[n].utilisee) n++;       // premiere place libre, sinon la derniere
    alarmes[n] = {1, 1, (uint8_t)h, (uint8_t)m, jours};
    alarmesEnregistrer();
    char b[96];
    snprintf(b, sizeof(b), tr("Alarme réglée à %02d:%02d.\n\n%s."), h, m, repetitionTexte(jours));
    struct tm t;
    std::string msg = b;
    if (!heureActuelle(t)) msg += tr("\n\nAttention : la liseuse ne connaît pas encore l'heure (Wi-Fi nécessaire).");
    voirTexte(msg);
  } else if (mot == "livre") {
    int n = atoi(reste.c_str());
    if (n < 1 || n > (int)iaLivres.size()) voirTexte(tr("Je n'ai pas trouvé ce livre sur la carte SD."));
    else { std::string chemin = iaLivres[n - 1]; lire(chemin); }
  } else if (mot == "musique") {
    int n = atoi(reste.c_str());
    if (n < 1 || n > (int)iaMusiques.size()) voirTexte(tr("Je n'ai pas trouvé ce morceau sur la carte SD."));
    else { std::vector<std::string> liste = iaMusiques; ecranLecteur(liste, n - 1); }
  } else if (mot == "appli") {
    if (contient("livre")) appLivres();
    else if (contient("met")) appMeteo();
    else if (contient("calend") || contient("horloge")) appCalendrier();
    else if (contient("audio") || contient("musi")) appAudio();
    else if (contient("alarm") || contient("reveil")) appAlarme();
    else if (contient("fichier")) appFichiers();
    else if (contient("seau") || contient("wifi") || contient("wi-fi")) appReseau();
    else if (contient("jeu")) appJeux();
    else if (contient("glage")) appReglages();
    else if (contient("veille")) entrerEnVeille();
    else if (contient("dicta")) appDictaphone();
    else if (contient("note")) appNotes();
    else if (contient("minut") || contient("chrono")) appMinuteur();
    else if (contient("stat")) appStats();
    else if (contient("niveau") || contient("bulle")) appNiveau();
    else voirTexte(tr("Je ne connais pas cette application."));
  } else if (mot == "jeu") {
    if (contient("morpion")) jeuMorpion(false);
    else if (contient("puissance")) jeuPuissance4(false);
    else if (contient("memory") || contient("paire")) jeuMemory();
    else if (contient("pendu")) jeuPendu();
    else if (contient("pierre")) jeuPierreFeuilleCiseaux();
    else appJeux();
  } else if (mot == "lirevoix") {
    lireAVoixHaute();
  } else if (mot == "resume") {
    ouJenEtais();
  } else if (mot == "minuteur") {
    int n = atoi(reste.c_str());
    if (n < 1 || n > 600) voirTexte(tr("Je n'ai pas compris la durée du minuteur."));
    else lancerMinuteur(n);
  } else if (mot == "volume") {
    audioVolume(atoi(reste.c_str()));
    prefs.putInt("volume", volumeActuel);
    audioBip(880, 120);
    voirTexte(tr("Volume réglé à ") + std::to_string(volumeActuel) + " %.");
  } else {
    return false;                                   // commande inconnue : on affichera la reponse telle quelle
  }
  derniereActivite = millis();
  return true;
}

// ------------------------------------------------------------------ accueil
// Bouton BOOT : maintenu = raccourci choisi dans Reglages ; double clic = choix entre note dictee et dictaphone.
static void raccourciBoot(bool maintenu) {
  int action = raccourciMaintien;
  if (!maintenu) {
    attendreRelache();
    int choix = 1;
    std::vector<Entree> e = {{tr("Dicter une note"), tr("écrite par l'IA")}, {tr("Dictaphone"), tr("enregistrer ma voix")}};
    int c = choisir(tr("Raccourcis du bouton du bas"), e, choix);
    if (c < 0) return;
    action = c + 1;
  }
  if (action == 1) dicterNote();
  else if (action == 2) enregistrerNoteVocale();
  else poserQuestion();
}

#define NB_APPLIS 17
static const char* const NOMS_APPLIS[NB_APPLIS] = {"Livres", "Assistant IA", "Météo", "Calendrier", "Audio", "Alarme",
                                                   "Minuteur", "Dictaphone", "Notes", "Statistiques", "Jeux", "Fichiers",
                                                   "Niveau", "Réseau", "Réglages", "Veille", "Éteindre"};

static void dessinerIcone(int i, int cx, int cy) {
  switch (i) {
    case 0: dessinLivre(cx, cy); break;
    case 1: dessinBulle(cx, cy - 2); break;
    case 2: dessinSoleil(cx + 20, cy - 20, 18); dessinNuage(cx - 8, cy + 10, 42); break;
    case 3: dessinCalendrier(cx, cy); break;
    case 4: dessinNote(cx - 6, cy + 4); break;
    case 5: dessinReveil(cx, cy); break;
    case 6: dessinSablier(cx, cy); break;
    case 7: dessinMicro(cx, cy); break;
    case 8: dessinCarnet(cx, cy); break;
    case 9: dessinBarres(cx, cy); break;
    case 10: dessinDe(cx, cy); break;
    case 11: dessinDossier(cx, cy); break;
    case 12: dessinNiveau(cx, cy); break;
    case 13: dessinWifi(cx, cy + 36, 18); break;
    case 14: dessinRouage(cx, cy); break;
    case 15: dessinLune(cx, cy); break;
    default: dessinMarche(cx, cy + 3); break;
  }
}

static void accueil() {
  static int choix = 0;
  bool complet = true;
  for (;;) {
    afficher([&]() {
      barreEtat();
      struct tm t;
      char b[64] = "";                                // heure pas encore connue : rien (uniquement la date)
      if (heureActuelle(t)) {
        snprintf(b, sizeof(b), "%s %d %s", tr(NOMS_JOURS[(t.tm_wday + 6) % 7]), t.tm_mday, tr(NOMS_MOIS[t.tm_mon]));
        b[0] = (char)toupper((unsigned char)b[0]);
      }
      ecrireCentre(ecran.width() / 2, 100, b, POLICE_GRANDE);

      const int T = 136, ECART = 16, X0 = 20, Y0 = 160, PAS_Y = 250;
      int page = choix / 6;
      for (int k = 0; k < 6; k++) {
        int i = page * 6 + k;
        if (i >= NB_APPLIS) break;
        int x = X0 + (k % 3) * (T + ECART);
        int y = Y0 + (k / 3) * PAS_Y;
        int cx = x + T / 2, cy = y + T / 2;
        bool sel = (i == choix);
        int ep = sel ? 7 : 3;
        for (int e = 0; e < ep; e++) ecran.drawRoundRect(x + e, y + e, T - 2 * e, T - 2 * e, 26 - e, GxEPD_BLACK);
        dessinerIcone(i, cx, cy);
        if (sel) {
          ecran.fillRoundRect(x, y + T + 12, T, 40, 12, GxEPD_BLACK);
          ecrireCentre(cx, y + T + 39, NOMS_APPLIS[i], POLICE_ICONE, GxEPD_WHITE);
        } else {
          ecrireCentre(cx, y + T + 39, NOMS_APPLIS[i], POLICE_ICONE);
        }
      }
      const int nbPages = (NB_APPLIS + 5) / 6;
      for (int p = 0; p < nbPages; p++) {                   // points : une par page d'icones
        int px = ecran.width() / 2 - (nbPages - 1) * 14 + p * 28;
        ecran.fillCircle(px, 706, 8, GxEPD_BLACK);
        if (p != page) ecran.fillCircle(px, 706, 5, GxEPD_WHITE);
      }
      ecrireCentre(ecran.width() / 2, ecran.height() - 14, tr("Molette : choisir  -  Haut : ouvrir  -  Bas maintenu : parler"), POLICE_PETITE);
    }, complet);
    complet = false;
    Touche t = attendreTouche(60000);
    if (t == T_HAUT) choix = (choix + NB_APPLIS - 1) % NB_APPLIS;
    else if (t == T_BAS) choix = (choix + 1) % NB_APPLIS;
    else if (t == T_RETOUR) choix = 0;               // bouton du bas : retour a la premiere icone
    else if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_OK) {
      switch (choix) {
        case 0: appLivres(); break;
        case 1: appAssistant(); break;
        case 2: appMeteo(); break;
        case 3: appCalendrier(); break;
        case 4: appAudio(); break;
        case 5: appAlarme(); break;
        case 6: appMinuteur(); break;
        case 7: appDictaphone(); break;
        case 8: appNotes(); break;
        case 9: appStats(); break;
        case 10: appJeux(); break;
        case 11: appFichiers(); break;
        case 12: appNiveau(); break;
        case 13: appReseau(); break;
        case 14: appReglages(); break;
        case 15: entrerEnVeille(); break;
        default: eteindre(); break;
      }
      complet = true;
    }
    // T_RIEN (une minute sans appui) : on redessine pour mettre l'heure a jour
  }
}
