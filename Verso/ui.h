// Base de l'interface : ecran, boutons, barre d'etat, icones, listes, clavier, veille.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <FS.h>
#include <SD_MMC.h>
#include <Preferences.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <driver/gpio.h>
#include <string>
#include <vector>
#include <algorithm>
#if __has_include("config.h")
#include "config.h"
#else
#error "Fichier config.h absent : copie config.example.h, renomme la copie en config.h, puis remplis-la (Wi-Fi, IA, meteo)."
#endif
#include "langue.h"
#include "logo.h"
#include "bienvenue.h"
#include "audio.h"
#include "pagineur.h"
#include "enligne.h"

#ifndef BOARD_HAS_PSRAM
#error "Memoire PSRAM desactivee : dans Arduino IDE, menu Outils > PSRAM, choisis OPI PSRAM, puis televerse a nouveau."
#endif

#define NOM_PRODUIT "2LEP Verso"
#define VERSION_LOGICIEL "5.0"
#define CREATEUR "William Delépine"

// Transforme une valeur de config.h en texte (sert pour les coordonnees de la meteo).
#define CHAINE_(...) #__VA_ARGS__
#define CHAINE(...) CHAINE_(__VA_ARGS__)

// ------------------------------------------------------------------ valeurs par defaut (si absentes de config.h)
#ifndef MODE_IA
#define MODE_IA 2            // 1 = IA en ligne (Groq), 2 = serveur a la maison (PC ou Raspberry)
#endif
#ifndef GROQ_CLE
#define GROQ_CLE ""
#endif
#ifndef GROQ_MODELE_VOIX
#define GROQ_MODELE_VOIX "whisper-large-v3-turbo"
#endif
#ifndef GROQ_MODELE_IA
#define GROQ_MODELE_IA "openai/gpt-oss-120b"
#endif
#ifndef METEO_VILLE
#define METEO_VILLE "Paris"
#define METEO_LATITUDE 48.85
#define METEO_LONGITUDE 2.35
#endif
#ifndef FUSEAU_HORAIRE
#define FUSEAU_HORAIRE "CET-1CEST,M3.5.0,M10.5.0/3"     // heure de Paris, avec heure d'ete
#endif
#ifndef BOUTON_PWR_ACTIF
#define BOUTON_PWR_ACTIF 1   // 1 = le bouton d'alimentation sert aussi de bouton OK (1 clic) et veille (2 clics)
#endif
#ifndef POLICE_GRANDE
#define POLICE_GRANDE u8g2_font_helvB24_tf
#endif
#ifndef POLICE_BARRE
#define POLICE_BARRE u8g2_font_helvB12_tf
#endif
#ifndef POLICE_ICONE
#define POLICE_ICONE u8g2_font_helvB14_tf
#endif
// Les 4 tailles de texte du lecteur (Reglages > Taille du texte).
#ifndef POLICE_TEXTE_1
#define POLICE_TEXTE_1 u8g2_font_helvR18_tf
#endif
#ifndef POLICE_TEXTE_2
#define POLICE_TEXTE_2 u8g2_font_helvR24_tf
#endif
#ifndef POLICE_TEXTE_3
#define POLICE_TEXTE_3 u8g2_font_fur25_tf
#endif
#ifndef POLICE_TEXTE_4
#define POLICE_TEXTE_4 u8g2_font_fur30_tf
#endif

// ------------------------------------------------------------------ materiel et etat general
typedef GxEPD2_397_GDEM0397T81 PiloteEcran;
static GxEPD2_BW<PiloteEcran, PiloteEcran::HEIGHT> ecran(PiloteEcran(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));
static U8G2_FOR_ADAFRUIT_GFX u8;
static Preferences prefs;

#define MARGE_X     22
#define MARGE_HAUT  16
#define PIED        40          // hauteur reservee en bas des pages de texte
#define CTX_MAX     6000        // octets de texte du livre envoyes a l'IA avec la question
#define AUDIO_MAX   ((size_t)DUREE_MAX_QUESTION_S * FREQ_AUDIO * 2)
#define TAILLE_MAX_LIVRE (6u * 1024u * 1024u)

static const uint8_t* const POLICES_TEXTE[4] = {POLICE_TEXTE_1, POLICE_TEXTE_2, POLICE_TEXTE_3, POLICE_TEXTE_4};
static const char* const NOMS_TAILLES[4] = {"Petite", "Moyenne", "Grande", "Très grande"};
static const uint8_t* policeLivre = POLICE_TEXTE_2;
static uint16_t largeurs[256];
static int ascLivre = 24, hLigne = 36;

// Reglages (enregistres dans la memoire de la carte)
static int tailleTexte = 1;       // 0..3
static int veilleMin = 5;         // minutes sans appui avant la veille (0 = jamais)

static volatile bool sdOk = false;      // carte SD presente et lisible
static uint8_t* tampon = nullptr; // [contexte du livre][son du micro]
static int compteurPartiel = 0;
static uint32_t dernierDessin = 0, derniereActivite = 0;
static bool ecranAllume = false;

// Fonctions definies plus loin (reseau.h, applis.h)
static void poserQuestion();
static bool alarmeDue();
static void sonnerAlarme();
static long secondesAvantAlarme();
static bool carteSdChangee();
static bool rotationChangee();
static void raccourciBoot(bool maintenu);   // bouton BOOT : maintenu, ou double clic
static void avantVeille();
static bool ecranRetourne = false;      // rotation automatique : ecran tenu tete en bas

// ------------------------------------------------------------------ boutons
struct Bouton {
  uint8_t pin;
  bool bas;
  uint32_t depuis, dernier, relache;
};
static Bouton bHaut = {BTN_HAUT, false, 0, 0, 0};
static Bouton bBas  = {BTN_BAS, false, 0, 0, 0};
static Bouton bOk   = {BTN_APPUI, false, 0, 0, 0};

// Vrai au moment de l'appui. Si 'repeter', se repete tant que le bouton reste enfonce.
static bool boutonAppui(Bouton& b, bool repeter) {
  bool bas = digitalRead(b.pin) == LOW;
  uint32_t t = millis();
  if (!bas) {
    if (b.bas) b.relache = t;
    b.bas = false;
    return false;
  }
  if (!b.bas) {
    b.bas = true;
    if (t - b.relache < 40) return false;      // anti-rebond
    b.depuis = t;
    b.dernier = t;
    return true;
  }
  if (repeter && t - b.depuis > 700 && t - b.dernier > 200) {
    b.dernier = t;
    return true;
  }
  return false;
}

static bool parlerEnfonce() { return digitalRead(BTN_PARLER) == LOW; }

static bool unBoutonEnfonce() {
  return digitalRead(BTN_HAUT) == LOW || digitalRead(BTN_BAS) == LOW ||
         digitalRead(BTN_APPUI) == LOW || digitalRead(BTN_PARLER) == LOW;
}

static void attendreRelache() {
  uint32_t t = millis();
  while (unBoutonEnfonce() && millis() - t < 5000) delay(20);
  delay(60);
  bHaut.bas = bBas.bas = bOk.bas = false;
  bHaut.relache = bBas.relache = bOk.relache = millis();
}

// ------------------------------------------------------------------ affichage
template <typename F>
static void afficher(F dessin, bool complet = false) {
  if (!complet && ++compteurPartiel >= PAGES_AVANT_NETTOYAGE) complet = true;
  if (complet) {
    compteurPartiel = 0;
    ecran.setFullWindow();
  } else {
    ecran.setPartialWindow(0, 0, ecran.width(), ecran.height());
  }
  ecran.firstPage();
  do {
    ecran.fillScreen(GxEPD_WHITE);
    dessin();
  } while (ecran.nextPage());
  dernierDessin = millis();
  ecranAllume = true;
}

// Ecrit un texte tel quel (texte des livres : jamais traduit).
static void ecrireBrut(int x, int y, const char* s, const uint8_t* police, uint16_t couleur = GxEPD_BLACK) {
  u8.setFont(police);
  u8.setFontMode(1);
  u8.setForegroundColor(couleur);
  u8.setBackgroundColor(couleur == GxEPD_BLACK ? GxEPD_WHITE : GxEPD_BLACK);
  u8.setCursor(x, y);
  u8.print(s);
}

// Ecrit un texte de l'interface, traduit dans la langue choisie s'il est dans la table de langue.h.
static void ecrire(int x, int y, const char* s, const uint8_t* police, uint16_t couleur = GxEPD_BLACK) {
  ecrireBrut(x, y, tr(s), police, couleur);
}

static int largeurTexte(const char* s, const uint8_t* police) {
  u8.setFont(police);
  return u8.getUTF8Width(tr(s));
}

static void ecrireCentre(int cx, int y, const char* s, const uint8_t* police, uint16_t couleur = GxEPD_BLACK) {
  ecrire(cx - largeurTexte(s, police) / 2, y, s, police, couleur);
}

static void ecrireDroite(int xDroit, int y, const char* s, const uint8_t* police, uint16_t couleur = GxEPD_BLACK) {
  ecrire(xDroit - largeurTexte(s, police), y, s, police, couleur);
}

// Gros chiffres (police a gros pixels, agrandie).
static void grosTexte(int x, int y, const char* s, int taille) {
  ecran.setTextSize(taille);
  ecran.setTextColor(GxEPD_BLACK);
  ecran.setCursor(x, y);
  ecran.print(s);
  ecran.setTextSize(1);
}

// Remplace les caracteres que la police ne connait pas.
static std::string nettoyer(const std::string& s) {
  std::string out;
  size_t i = 0;
  while (i < s.size()) {
    uint8_t n;
    uint32_t cp = utf8Lire((const uint8_t*)s.data() + i, s.size() - i, n);
    i += n;
    const char* r = remplacement(cp);
    if (r) out += r; else utf8Ajouter(out, cp);
  }
  return out;
}

// Raccourcit un texte pour qu'il tienne dans 'maxPx' pixels.
static std::string tronquer(std::string s, int maxPx, const uint8_t* police) {
  s = tr(s.c_str());
  if (largeurTexte(s.c_str(), police) <= maxPx) return s;
  while (!s.empty()) {
    while (!s.empty()) {                       // retire un caractere entier (UTF-8)
      uint8_t c = (uint8_t)s.back();
      s.pop_back();
      if ((c & 0xC0) != 0x80) break;
    }
    std::string essai = s + "...";
    if (largeurTexte(essai.c_str(), police) <= maxPx) return essai;
  }
  return s;
}

// Bandeau noir en bas de l'ecran (rapide : seule cette zone est redessinee).
static void bandeau(const char* msg) {
  const int h = 64;
  const int y = ecran.height() - h;
  ecran.setPartialWindow(0, y, ecran.width(), h);
  ecran.firstPage();
  do {
    ecran.fillRect(0, y, ecran.width(), h, GxEPD_BLACK);
    ecrire(MARGE_X, y + 42, tronquer(msg, ecran.width() - 2 * MARGE_X, POLICE_TITRE).c_str(), POLICE_TITRE, GxEPD_WHITE);
  } while (ecran.nextPage());
  dernierDessin = millis();
  ecranAllume = true;
}

static Pagineur pageTexte;        // pour les textes affiches (reponses, messages)

// Calcule les largeurs des caracteres pour la taille de texte choisie.
static void preparerPolices() {
  policeLivre = POLICES_TEXTE[constrain(tailleTexte, 0, 3)];
  u8.setFont(policeLivre);
  for (int cp = 0; cp < 256; cp++) {
    if (cp < 32 || (cp >= 127 && cp < 161)) { largeurs[cp] = 0; continue; }
    // La place prise par un caractere dans une ligne (son "avance") est plus grande que son dessin :
    // on la mesure en comparant la largeur de deux caracteres a celle d'un seul.
    std::string c;
    utf8Ajouter(c, (uint32_t)cp);
    std::string deux = c + c;
    int w = u8.getUTF8Width(deux.c_str()) - u8.getUTF8Width(c.c_str());
    largeurs[cp] = (uint16_t)(w < 0 ? 0 : w);
  }
  if (largeurs[' '] == 0) largeurs[' '] = largeurs['n'] / 2;
  ascLivre = u8.getFontAscent();
  hLigne = (ascLivre - u8.getFontDescent()) + 8;
  pageTexte.larg = largeurs;
  pageTexte.largeurMax = ecran.width() - 2 * MARGE_X - 6;      // petite marge de securite a droite
  pageTexte.lignesParPage = (ecran.height() - MARGE_HAUT - PIED) / hLigne;
}

// Dessine une page de texte avec, en bas, un texte a gauche et un a droite.
static void dessinerPage(const Pagineur& p, int page, const std::string& piedGauche, const std::string& piedDroit) {
  p.parcourirPage(p.pages[page], [&](const Ligne& L, int n) {
    std::string s = p.texteLigne(L);
    if (!s.empty()) ecrireBrut(MARGE_X, MARGE_HAUT + ascLivre + n * hLigne, s.c_str(), policeLivre);
  });
  int yPied = ecran.height() - 12;
  ecran.drawFastHLine(MARGE_X, ecran.height() - PIED + 6, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
  int wd = largeurTexte(piedDroit.c_str(), POLICE_ICONE);
  ecrire(ecran.width() - MARGE_X - wd, yPied, piedDroit.c_str(), POLICE_ICONE);
  ecrire(MARGE_X, yPied, tronquer(piedGauche, ecran.width() - 2 * MARGE_X - wd - 20, POLICE_PETITE).c_str(), POLICE_PETITE);
}

// ------------------------------------------------------------------ heure
static bool heureActuelle(struct tm& t) {
  return getLocalTime(&t, 10);          // faux tant que l'heure n'a pas ete recue d'Internet
}

// ------------------------------------------------------------------ barre d'etat (heure, Wi-Fi, batterie)
static bool surSecteur() {              // cable USB branche ?
  int v = i2cLire(ADR_PMIC, 0x00);
  return v >= 0 && (v & 0x20);
}

// Icone Wi-Fi : (cx, cy) est le point du bas. Barree si le Wi-Fi n'est pas connecte.
static void dessinWifi(int cx, int cy, int pas = 6) {
  bool connecte = WiFi.status() == WL_CONNECTED;
  int niveau = 3;
  if (connecte) { int r = WiFi.RSSI(); niveau = r > -62 ? 3 : (r > -75 ? 2 : 1); }
  int ep = pas >= 12 ? 5 : 2;
  ecran.fillCircle(cx, cy, pas / 3, GxEPD_BLACK);
  for (int arc = 1; arc <= niveau; arc++) {
    int r = arc * pas;
    for (int a = -45; a <= 45; a += (pas >= 12 ? 2 : 5)) {
      float f = a * PI / 180.0f;
      ecran.fillRect(cx + (int)lroundf(r * sinf(f)) - ep / 2, cy - (int)lroundf(r * cosf(f)) - ep / 2, ep, ep, GxEPD_BLACK);
    }
  }
  if (!connecte) {
    for (int k = 0; k < ep + 1; k++) ecran.drawLine(cx - 2 * pas - 1 + k, cy - 3 * pas - 3, cx + 2 * pas - 1 + k, cy + 3, GxEPD_BLACK);
  }
}

// Icone batterie de 33 x 14 pixels, remplie selon le pourcentage.
static void dessinBatterie(int x, int y, int pourcent) {
  ecran.drawRect(x, y, 30, 14, GxEPD_BLACK);
  ecran.drawRect(x + 1, y + 1, 28, 12, GxEPD_BLACK);
  ecran.fillRect(x + 30, y + 4, 3, 6, GxEPD_BLACK);
  if (pourcent > 0) ecran.fillRect(x + 4, y + 4, max(2, 22 * min(pourcent, 100) / 100), 6, GxEPD_BLACK);
}

static void barreEtat() {
  char b[16];
  struct tm t;
  if (heureActuelle(t)) {
    snprintf(b, sizeof(b), "%02d:%02d", t.tm_hour, t.tm_min);
    ecrire(MARGE_X, 25, b, POLICE_BARRE);
  }
  int x = ecran.width() - MARGE_X;
  int bat = batteriePourcent();
  if (bat >= 0) {
    snprintf(b, sizeof(b), "%d%%", bat);
    x -= largeurTexte(b, POLICE_BARRE);
    ecrire(x, 25, b, POLICE_BARRE);
    x -= 8;
  }
  x -= 33;
  dessinBatterie(x, 11, bat);
  if (surSecteur()) {                   // petit eclair : sur USB
    x -= 16;
    ecran.fillTriangle(x + 8, 9, x + 1, 19, x + 7, 19, GxEPD_BLACK);
    ecran.fillTriangle(x + 4, 27, x + 11, 17, x + 5, 17, GxEPD_BLACK);
  }
  x -= 24;
  dessinWifi(x, 24);
}

// Barre d'etat + titre de l'ecran.
static void enTete(const char* titre) {
  barreEtat();
  ecrire(MARGE_X, 68, tronquer(titre, ecran.width() - 2 * MARGE_X, POLICE_TITRE).c_str(), POLICE_TITRE);
  ecran.drawFastHLine(MARGE_X, 80, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
}

// Ligne d'aide en bas de l'ecran, centree (les bords de l'ecran peuvent etre caches par le boitier).
static void aideBas(const char* texte) {
  ecrireCentre(ecran.width() / 2, ecran.height() - 12, texte, POLICE_PETITE);
}

// ------------------------------------------------------------------ dessins (icones)
static void traitEpais(int x0, int y0, int x1, int y1) {
  ecran.drawLine(x0, y0, x1, y1, GxEPD_BLACK);
  ecran.drawLine(x0 + 1, y0, x1 + 1, y1, GxEPD_BLACK);
  ecran.drawLine(x0, y0 + 1, x1, y1 + 1, GxEPD_BLACK);
}

static void dessinSoleil(int x, int y, int r) {
  ecran.fillCircle(x, y, r, GxEPD_BLACK);
  ecran.fillCircle(x, y, r - 4, GxEPD_WHITE);
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4.0f;
    traitEpais(x + (int)((r + 6) * cosf(a)), y + (int)((r + 6) * sinf(a)),
               x + (int)((r + 15) * cosf(a)), y + (int)((r + 15) * sinf(a)));
  }
}

// Nuage de demi-largeur s, centre en (x, y).
static void dessinNuage(int x, int y, int s) {
  int r1 = s * 45 / 100, r2 = s * 60 / 100, r3 = s * 40 / 100;
  int base = y + r1;
  for (int passe = 0; passe < 2; passe++) {
    uint16_t c = passe == 0 ? GxEPD_BLACK : GxEPD_WHITE;
    int e = passe == 0 ? 0 : 4;                       // 2e passe plus petite : il reste un contour
    ecran.fillCircle(x - s / 2, base - r1, r1 - e, c);
    ecran.fillCircle(x, base - r2 - s / 6, r2 - e, c);
    ecran.fillCircle(x + s / 2, base - r3, r3 - e, c);
    ecran.fillRect(x - s / 2, base - r1 + e, s, r1 - 2 * e, c);
  }
}

static void dessinMeteo(int x, int y, int s, int code) {
  int type = meteoIcone(code);
  if (type == 0) { dessinSoleil(x, y, s * 55 / 100); return; }
  if (type == 1) dessinSoleil(x + s / 2, y - s / 2, s * 35 / 100);
  dessinNuage(x, y, s);
  int bas = y + s * 45 / 100 + 10;
  if (type == 3) for (int i = 0; i < 3; i++) ecran.fillRect(x - s * 7 / 10, bas + i * 10, s * 14 / 10, 3, GxEPD_BLACK);
  if (type == 4) for (int i = -1; i <= 1; i++) traitEpais(x + i * s / 2 + 5, bas, x + i * s / 2 - 5, bas + s / 3);
  if (type == 5) for (int i = -1; i <= 1; i++) { ecran.fillCircle(x + i * s / 2, bas + 5, 4, GxEPD_BLACK); ecran.fillCircle(x + i * s / 2 + s / 4, bas + s / 3, 4, GxEPD_BLACK); }
  if (type == 6) { traitEpais(x + 6, bas - 4, x - 8, bas + s / 4); traitEpais(x - 8, bas + s / 4, x + 6, bas + s / 4); traitEpais(x + 6, bas + s / 4, x - 6, bas + s / 2 + 4); }
}

static void dessinLivre(int x, int y) {
  for (int cote = 0; cote < 2; cote++) {
    int x0 = cote == 0 ? x - 54 : x + 2;
    ecran.drawRect(x0, y - 38, 52, 76, GxEPD_BLACK);
    ecran.drawRect(x0 + 1, y - 37, 50, 74, GxEPD_BLACK);
    for (int i = 0; i < 5; i++) ecran.fillRect(x0 + 9, y - 24 + i * 12, 34, 2, GxEPD_BLACK);
  }
}

static void dessinBulle(int x, int y) {
  ecran.fillRoundRect(x - 58, y - 44, 116, 72, 14, GxEPD_BLACK);
  ecran.fillTriangle(x - 28, y + 26, x - 6, y + 26, x - 34, y + 50, GxEPD_BLACK);
  ecran.fillRoundRect(x - 54, y - 40, 108, 64, 11, GxEPD_WHITE);
  for (int i = -1; i <= 1; i++) ecran.fillCircle(x + i * 26, y - 8, 6, GxEPD_BLACK);
}

static void dessinPendule(int x, int y, int r = 46) {
  ecran.fillCircle(x, y, r, GxEPD_BLACK);
  ecran.fillCircle(x, y, r - 4, GxEPD_WHITE);
  traitEpais(x, y, x, y - r * 2 / 3);
  traitEpais(x, y, x + r * 4 / 10, y + r * 2 / 10);
  ecran.fillCircle(x, y, 4, GxEPD_BLACK);
}

static void dessinRouage(int x, int y) {
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4.0f;
    ecran.fillCircle(x + (int)lroundf(34 * cosf(a)), y + (int)lroundf(34 * sinf(a)), 9, GxEPD_BLACK);
  }
  ecran.fillCircle(x, y, 32, GxEPD_BLACK);
  ecran.fillCircle(x, y, 13, GxEPD_WHITE);
}

static void dessinMarche(int x, int y) {
  ecran.fillCircle(x, y, 38, GxEPD_BLACK);
  ecran.fillCircle(x, y, 30, GxEPD_WHITE);
  ecran.fillRect(x - 11, y - 42, 22, 26, GxEPD_WHITE);
  ecran.fillRect(x - 4, y - 44, 8, 40, GxEPD_BLACK);
}

static void dessinCalendrier(int x, int y) {
  ecran.fillRoundRect(x - 46, y - 42, 92, 88, 10, GxEPD_BLACK);
  ecran.fillRoundRect(x - 42, y - 18, 84, 60, 6, GxEPD_WHITE);
  ecran.fillRect(x - 28, y - 50, 8, 18, GxEPD_BLACK);
  ecran.fillRect(x + 20, y - 50, 8, 18, GxEPD_BLACK);
  for (int l = 0; l < 3; l++)
    for (int c = 0; c < 4; c++) ecran.fillRect(x - 34 + c * 19, y - 8 + l * 16, 11, 9, GxEPD_BLACK);
}

static void dessinNote(int x, int y) {
  ecran.fillCircle(x - 26, y + 30, 14, GxEPD_BLACK);
  ecran.fillCircle(x + 26, y + 20, 14, GxEPD_BLACK);
  ecran.fillRect(x - 17, y - 38, 6, 68, GxEPD_BLACK);
  ecran.fillRect(x + 35, y - 48, 6, 68, GxEPD_BLACK);
  for (int k = 0; k < 14; k++) ecran.drawLine(x - 17, y - 38 + k, x + 40, y - 48 + k, GxEPD_BLACK);
}

static void dessinReveil(int x, int y) {
  ecran.fillCircle(x - 34, y - 34, 14, GxEPD_BLACK);
  ecran.fillCircle(x + 34, y - 34, 14, GxEPD_BLACK);
  ecran.fillCircle(x, y + 2, 44, GxEPD_WHITE);
  dessinPendule(x, y + 2, 40);
  traitEpais(x - 26, y + 34, x - 36, y + 48);
  traitEpais(x + 26, y + 34, x + 36, y + 48);
}

static void dessinDossier(int x, int y) {
  ecran.fillRoundRect(x - 50, y - 38, 44, 20, 6, GxEPD_BLACK);
  ecran.fillRoundRect(x - 50, y - 26, 100, 68, 8, GxEPD_BLACK);
  ecran.fillRoundRect(x - 46, y - 14, 92, 52, 5, GxEPD_WHITE);
}

static void dessinDe(int x, int y) {
  ecran.fillRoundRect(x - 44, y - 44, 88, 88, 16, GxEPD_BLACK);
  ecran.fillRoundRect(x - 40, y - 40, 80, 80, 13, GxEPD_WHITE);
  const int d = 22;
  ecran.fillCircle(x, y, 7, GxEPD_BLACK);
  ecran.fillCircle(x - d, y - d, 7, GxEPD_BLACK);
  ecran.fillCircle(x + d, y - d, 7, GxEPD_BLACK);
  ecran.fillCircle(x - d, y + d, 7, GxEPD_BLACK);
  ecran.fillCircle(x + d, y + d, 7, GxEPD_BLACK);
}

static void dessinLune(int x, int y) {
  ecran.fillCircle(x - 4, y, 40, GxEPD_BLACK);
  ecran.fillCircle(x + 14, y - 12, 34, GxEPD_WHITE);
}

static void dessinSablier(int x, int y) {
  ecran.fillRect(x - 36, y - 46, 72, 8, GxEPD_BLACK);
  ecran.fillRect(x - 36, y + 38, 72, 8, GxEPD_BLACK);
  ecran.fillTriangle(x - 30, y - 38, x + 30, y - 38, x, y, GxEPD_BLACK);
  ecran.fillTriangle(x - 30, y + 38, x + 30, y + 38, x, y, GxEPD_BLACK);
  ecran.fillTriangle(x - 18, y - 32, x + 18, y - 32, x, y - 12, GxEPD_WHITE);      // haut a moitie vide
}

static void dessinMicro(int x, int y) {
  ecran.fillRoundRect(x - 17, y - 46, 34, 60, 17, GxEPD_BLACK);
  ecran.fillCircle(x, y, 32, GxEPD_BLACK);                 // etrier : anneau dont on ne garde que le bas
  ecran.fillCircle(x, y, 26, GxEPD_WHITE);
  ecran.fillRect(x - 34, y - 34, 68, 34, GxEPD_WHITE);
  ecran.fillRoundRect(x - 17, y - 46, 34, 60, 17, GxEPD_BLACK);
  ecran.fillRect(x - 3, y + 28, 6, 16, GxEPD_BLACK);
  ecran.fillRect(x - 20, y + 42, 40, 6, GxEPD_BLACK);
}

static void dessinCarnet(int x, int y) {
  for (int k = 0; k < 3; k++) ecran.drawRoundRect(x - 36 + k, y - 44 + k, 64 - 2 * k, 88 - 2 * k, 6, GxEPD_BLACK);
  for (int i = 0; i < 4; i++) ecran.fillRect(x - 24, y - 26 + i * 16, 40, 3, GxEPD_BLACK);
  for (int k = -4; k <= 4; k++) ecran.drawLine(x + 10 + k, y + 30, x + 42 + k, y - 20, GxEPD_BLACK);   // crayon
  ecran.fillTriangle(x + 4, y + 30, x + 16, y + 30, x + 6, y + 44, GxEPD_BLACK);
}

static void dessinBarres(int x, int y) {
  static const int H[4] = {28, 48, 38, 72};
  for (int i = 0; i < 4; i++) ecran.fillRect(x - 40 + i * 22, y + 36 - H[i], 15, H[i], GxEPD_BLACK);
  ecran.fillRect(x - 46, y + 38, 92, 5, GxEPD_BLACK);
}

static void dessinNiveau(int x, int y) {
  ecran.fillCircle(x, y, 46, GxEPD_BLACK);
  ecran.fillCircle(x, y, 41, GxEPD_WHITE);
  ecran.fillRect(x - 46, y - 1, 92, 3, GxEPD_BLACK);
  ecran.fillRect(x - 1, y - 46, 3, 92, GxEPD_BLACK);
  ecran.fillCircle(x, y, 22, GxEPD_WHITE);
  ecran.fillCircle(x + 6, y - 5, 15, GxEPD_BLACK);
}


static void dessinerLogo() {
  ecran.drawBitmap((ecran.width() - LOGO_L) / 2, (ecran.height() - LOGO_H) / 2,
                   logo_bits, LOGO_L, LOGO_H, GxEPD_BLACK);
}

// ------------------------------------------------------------------ mise en veille profonde
// L'ecran garde son image, tout le reste s'arrete. Un appui sur un bouton rallume l'appareil
// (il redemarre en 2 secondes environ et reprend la lecture en cours).
// Ecran de bienvenue "2LEP Verso", affiche a chaque allumage, juste apres le logo.
static void afficherBienvenue() {
  afficher([&]() {
    ecran.drawBitmap((ecran.width() - BIENVENUE_L) / 2, (ecran.height() - BIENVENUE_H) / 2,
                     bienvenue_bits, BIENVENUE_L, BIENVENUE_H, GxEPD_BLACK);
  }, true);
}

static void entrerEnVeille() {
  attendreRelache();
  avantVeille();                                  // enregistre ce qui doit l'etre
  afficher([]() {
    dessinerLogo();
    ecrireCentre(ecran.width() / 2, ecran.height() - 24, tr("En veille  -  appuie sur la molette ou sur le bouton du bas pour reprendre"), POLICE_PETITE);
    // (le bouton d'alimentation ne peut pas reveiller la liseuse : il n'est pas relie au processeur)
  }, true);
  ecran.hibernate();
  if (audioPret) audioVeille();
  ampli(false);
  gpio_hold_en((gpio_num_t)AMPLI_PIN);            // garde l'ampli eteint pendant la veille
  gpio_deep_sleep_hold_en();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  const int boutons[4] = {BTN_HAUT, BTN_BAS, BTN_APPUI, BTN_PARLER};
  uint64_t masque = 0;
  for (int i = 0; i < 4; i++) {
    masque |= 1ULL << boutons[i];
    rtc_gpio_pullup_en((gpio_num_t)boutons[i]);
    rtc_gpio_pulldown_dis((gpio_num_t)boutons[i]);
  }
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  esp_sleep_enable_ext1_wakeup(masque, ESP_EXT1_WAKEUP_ANY_LOW);
  long s = secondesAvantAlarme();                 // se reveille tout seul pour l'alarme
  if (s > 0) esp_sleep_enable_timer_wakeup((uint64_t)s * 1000000ULL);
  esp_deep_sleep_start();
}

// ------------------------------------------------------------------ lecture des touches
enum Touche { T_RIEN, T_HAUT, T_BAS, T_OK, T_PARLER, T_RAFRAICHIR, T_VEILLE, T_MENU, T_RETOUR };

// Bouton d'alimentation (PWR) : il n'est pas relie au processeur mais a la puce d'alimentation,
// qu'on interroge pour savoir s'il vient d'etre enfonce.
static bool pwrDisponible = false;

static void pwrDemarrer() {
  if (!BOUTON_PWR_ACTIF) return;
  int activation = i2cLire(ADR_PMIC, 0x41);
  if (activation < 0) return;
  i2cEcrire(ADR_PMIC, 0x41, (uint8_t)(activation | 0x02));     // signale les appuis
  i2cEcrire(ADR_PMIC, 0x49, 0xFF);                             // efface les anciens evenements
  delay(5);
  int v = i2cLire(ADR_PMIC, 0x49);
  pwrDisponible = v >= 0 && !(v & 0x02);                       // securite : ne s'active que si la puce reagit comme prevu
}

// Vrai une fois a chaque appui sur le bouton d'alimentation.
static bool pwrAppuye() {
  static uint32_t dernier = 0, debutSerie = 0;
  static int serie = 0;
  if (!pwrDisponible || millis() - dernier < 50) return false;
  dernier = millis();
  int v = i2cLire(ADR_PMIC, 0x49);
  if (v < 0 || !(v & 0x02)) return false;
  i2cEcrire(ADR_PMIC, 0x49, 0x0F);
  if (millis() - debutSerie > 3000) { debutSerie = millis(); serie = 0; }
  if (++serie > 12) pwrDisponible = false;                     // securite : appuis fantomes, on desactive
  return true;
}

#ifdef SIMULATEUR_ECRAN
extern std::vector<int> simTouches;       // simulation sur ordinateur uniquement
#endif

static Touche lireTouche() {
  bool h = boutonAppui(bHaut, true);
  bool b = boutonAppui(bBas, true);
  bool o = boutonAppui(bOk, false);
  if ((INVERSER_MOLETTE != 0) != ecranRetourne) std::swap(h, b);
  Touche t = o ? T_OK : (h ? T_HAUT : (b ? T_BAS : T_RIEN));
  // Bouton BOOT (celui du bas) : un clic = retour, maintenu = raccourci choisi dans les reglages
  // (l'IA par defaut), deux clics rapides = menu "note dictee ou dictaphone".
  if (t == T_RIEN && parlerEnfonce()) {
    uint32_t t0 = millis();
    while (parlerEnfonce() && millis() - t0 < 400) delay(5);
    if (parlerEnfonce()) t = T_PARLER;
    else if (millis() - t0 > 25) {
      t = T_RETOUR;
      uint32_t t1 = millis();
      while (millis() - t1 < 350) {
        if (parlerEnfonce()) { t = T_MENU; break; }
        delay(5);
      }
    }
  }
  // Bouton d'alimentation : un clic = valider, deux clics rapides = veille.
  if (t == T_RIEN && pwrAppuye()) {
    t = T_OK;
    uint32_t t1 = millis();
    while (millis() - t1 < 500) {
      delay(55);
      if (pwrAppuye()) { t = T_VEILLE; break; }
    }
  }
  if (t != T_RIEN) derniereActivite = millis();
  return t;
}

// Attend un appui. Gere au passage : la question a l'IA (bouton BOOT), l'alarme, l'extinction
// de l'ecran et la mise en veille. Renvoie T_RAFRAICHIR quand l'ecran doit etre redessine,
// et T_RIEN si 'maxMs' millisecondes passent sans appui (maxMs = 0 : attend sans limite).
static Touche attendreTouche(uint32_t maxMs = 0, bool gererParler = true) {
#ifdef SIMULATEUR_ECRAN
  if (simTouches.empty()) throw 0;
  Touche st = (Touche)simTouches.front();
  simTouches.erase(simTouches.begin());
  return st;
#endif
  uint32_t debut = millis();
  for (;;) {
    Touche t = lireTouche();
    if (t == T_VEILLE) entrerEnVeille();           // ne revient pas : l'appareil redemarre au reveil
    if ((t == T_PARLER || t == T_MENU) && gererParler) {
      raccourciBoot(t == T_PARLER);
      derniereActivite = millis();
      return T_RAFRAICHIR;
    }
    if (t == T_MENU) t = T_RIEN;                    // double clic ignore sur cet ecran
    if (t != T_RIEN) return t;
    if (alarmeDue()) {
      sonnerAlarme();
      derniereActivite = millis();
      return T_RAFRAICHIR;
    }
    if (carteSdChangee()) {                       // carte SD inseree ou retiree : un ecran l'a signale
      derniereActivite = millis();
      return T_RAFRAICHIR;
    }
    if (rotationChangee()) return T_RAFRAICHIR;   // la liseuse a ete retournee : on redessine dans le bon sens
    if (ecranAllume && millis() - dernierDessin > 20000) {     // coupe la haute tension de l'ecran
      ecran.powerOff();
      ecranAllume = false;
    }
    if (veilleMin > 0 && millis() - derniereActivite > (uint32_t)veilleMin * 60000UL) entrerEnVeille();
    if (maxMs && millis() - debut > maxMs) return T_RIEN;
    delay(15);
  }
}

// ------------------------------------------------------------------ liste a choix
struct Entree {
  std::string texte;      // a gauche
  std::string droite;     // a droite (valeur, taille...), facultatif
};

#define LISTE_Y0  98
#define LISTE_H   54

// Affiche une liste. La premiere ligne est toujours "Retour".
// Renvoie le numero de l'entree choisie (0, 1, 2...) ou -1 pour Retour.
// 'choix' retient la ligne selectionnee (0 = Retour, 1 = premiere entree...).
static int choisir(const char* titre, const std::vector<Entree>& entrees, int& choix, const char* vide = nullptr) {
  int total = (int)entrees.size() + 1;
  if (choix < 0 || choix >= total) choix = total > 1 ? 1 : 0;
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(titre);
      int visibles = (ecran.height() - LISTE_Y0 - PIED) / LISTE_H;
      int premier = choix >= visibles ? choix - visibles + 1 : 0;
      for (int i = 0; i < visibles && premier + i < total; i++) {
        int idx = premier + i;
        int y = LISTE_Y0 + i * LISTE_H;
        bool sel = (idx == choix);
        uint16_t c = sel ? GxEPD_WHITE : GxEPD_BLACK;
        if (sel) ecran.fillRoundRect(MARGE_X - 10, y, ecran.width() - 2 * MARGE_X + 20, LISTE_H - 6, 8, GxEPD_BLACK);
        int wd = 0;
        if (idx > 0 && !entrees[idx - 1].droite.empty()) {
          std::string d = nettoyer(entrees[idx - 1].droite);
          wd = largeurTexte(d.c_str(), POLICE_ICONE) + 14;
          ecrireDroite(ecran.width() - MARGE_X, y + 32, d.c_str(), POLICE_ICONE, c);
        }
        std::string g = idx == 0 ? std::string(tr("< Retour")) : nettoyer(entrees[idx - 1].texte);
        ecrire(MARGE_X, y + 33, tronquer(g, ecran.width() - 2 * MARGE_X - wd, POLICE_TITRE).c_str(), POLICE_TITRE, c);
      }
      if (entrees.empty() && vide) {
        std::string v = vide;         // petit texte d'explication sous "Retour"
        int y = LISTE_Y0 + LISTE_H + 50;
        size_t debut = 0;
        while (debut <= v.size()) {
          size_t fin = v.find('\n', debut);
          if (fin == std::string::npos) fin = v.size();
          ecrire(MARGE_X, y, v.substr(debut, fin - debut).c_str(), POLICE_ICONE);
          y += 30;
          debut = fin + 1;
        }
      }
      aideBas(tr("Molette : choisir  -  Bouton du haut : valider  -  Bouton du bas : retour"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_HAUT) choix = (choix + total - 1) % total;
    else if (t == T_BAS) choix = (choix + 1) % total;
    else if (t == T_OK) return choix - 1;
    else if (t == T_RETOUR) return -1;
    else if (t == T_RAFRAICHIR) complet = true;
  }
}

// ------------------------------------------------------------------ texte sur plusieurs pages
// Affiche un texte. Renvoie T_OK (appui sur la molette) ou T_PARLER (bouton BOOT).
// 'apres' est appelee une fois, juste apres le premier affichage (lecture a voix haute).
static std::string texteAffiche;
static Touche voirTexte(const std::string& texte, const char* pied = "Appui sur la molette : retour", void (*apres)() = nullptr) {
  texteAffiche = texte;
  pageTexte.txt = (const uint8_t*)texteAffiche.data();
  pageTexte.len = texteAffiche.size();
  pageTexte.paginer();
  int page = 0;
  bool complet = true;
  for (;;) {
    afficher([&]() {
      char d[24];
      snprintf(d, sizeof(d), "%d/%d", page + 1, pageTexte.nbPages());
      dessinerPage(pageTexte, page, pied, pageTexte.nbPages() > 1 ? d : "");
    }, complet);
    complet = false;
    if (apres) { apres(); apres = nullptr; }
    Touche t = attendreTouche(0, false);
    if (t == T_HAUT && page > 0) page--;
    else if (t == T_BAS && page + 1 < pageTexte.nbPages()) page++;
    else if (t == T_OK || t == T_PARLER) return t;
    else if (t == T_RETOUR) return T_OK;
    else if (t == T_RAFRAICHIR) complet = true;
  }
}

// ------------------------------------------------------------------ reglage d'un nombre
static int reglerNombre(const char* titre, int valeur, int mini, int maxi) {
  const int depart = valeur;              // rendu tel quel si on fait "retour"
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(titre);
      char b[12];
      snprintf(b, sizeof(b), "%02d", valeur);
      grosTexte((ecran.width() - (int)strlen(b) * 84 + 14) / 2, 280, b, 14);
      ecrireCentre(ecran.width() / 2, 500, tr("Tourne la molette pour changer"), POLICE_TITRE);
      ecrireCentre(ecran.width() / 2, 540, tr("Appuie pour valider"), POLICE_TITRE);
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_HAUT) valeur = valeur >= maxi ? mini : valeur + 1;
    else if (t == T_BAS) valeur = valeur <= mini ? maxi : valeur - 1;
    else if (t == T_OK) return valeur;
    else if (t == T_RETOUR) return depart;
    else if (t == T_RAFRAICHIR) complet = true;
  }
}

// ------------------------------------------------------------------ clavier (mot de passe Wi-Fi...)
// On choisit d'abord une ligne avec la molette (appui), puis un caractere dans la ligne (appui).
// Renvoie vrai si l'utilisateur a valide.
static bool saisirTexte(const char* titre, std::string& texte) {
  static const char* const LIGNES[8] = {"abcdefghij", "klmnopqrst", "uvwxyz0123", "456789.-_@",
                                        "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ!?#$", "%&*+=/:;,'"};
  static const char* const ACTIONS[4] = {"Effacer", "Espace", "Valider", "Annuler"};
  const int NB = 9;                 // 8 lignes de caracteres + 1 ligne d'actions
  int ligne = 0, col = -1;          // col = -1 : on choisit la ligne
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(titre);
      ecran.drawRoundRect(MARGE_X, 100, ecran.width() - 2 * MARGE_X, 56, 8, GxEPD_BLACK);
      std::string vu = texte + "_";
      while (largeurTexte(vu.c_str(), POLICE_GRANDE) > ecran.width() - 2 * MARGE_X - 24 && vu.size() > 1) vu.erase(0, 1);
      ecrire(MARGE_X + 12, 140, vu.c_str(), POLICE_GRANDE);
      for (int l = 0; l < NB; l++) {
        int y = 190 + l * 60;
        if (l == ligne && col < 0) {
          ecran.drawRoundRect(8, y - 4, ecran.width() - 16, 54, 8, GxEPD_BLACK);
          ecran.drawRoundRect(9, y - 3, ecran.width() - 18, 52, 7, GxEPD_BLACK);
          ecran.drawRoundRect(10, y - 2, ecran.width() - 20, 50, 6, GxEPD_BLACK);
        }
        int n = l < 8 ? 10 : 4;
        int pas = (ecran.width() - 40) / n;
        for (int c = 0; c < n; c++) {
          int cx = 20 + c * pas + pas / 2;
          bool sel = (l == ligne && c == col);
          if (sel) ecran.fillRoundRect(cx - pas / 2 + 3, y, pas - 6, 46, 6, GxEPD_BLACK);
          uint16_t coul = sel ? GxEPD_WHITE : GxEPD_BLACK;
          if (l < 8) {
            char s[2] = {LIGNES[l][c], 0};
            ecrireCentre(cx, y + 34, s, POLICE_GRANDE, coul);
          } else {
            ecrireCentre(cx, y + 30, ACTIONS[c], POLICE_ICONE, coul);
          }
        }
      }
      aideBas(col < 0 ? tr("Molette : choisir une ligne  -  Appui : entrer dans la ligne")
                      : tr("Molette : choisir  -  Appui : valider ce caractère"));
    }, complet);
    complet = false;
    Touche t = attendreTouche(0, false);
    int n = ligne < 8 ? 10 : 4;
    if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_RETOUR) { if (col >= 0) col = -1; else return false; }
    else if (col < 0) {
      if (t == T_HAUT) ligne = (ligne + NB - 1) % NB;
      else if (t == T_BAS) ligne = (ligne + 1) % NB;
      else if (t == T_OK) col = 0;
    } else {
      if (t == T_HAUT) col = (col + n - 1) % n;
      else if (t == T_BAS) col = (col + 1) % n;
      else if (t == T_OK) {
        if (ligne < 8) { if (texte.size() < 63) texte += LIGNES[ligne][col]; }
        else if (col == 0) { if (!texte.empty()) texte.pop_back(); }
        else if (col == 1) { if (texte.size() < 63) texte += ' '; }
        else if (col == 2) return true;
        else return false;
        col = -1;
      }
    }
  }
}
