// Decoupe un texte (UTF-8) en lignes et en pages. C++ pur, sans dependance materielle.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include <algorithm>
#include <ctype.h>

// Lit un caractere UTF-8. Si les octets ne sont pas de l'UTF-8 valide, l'octet est
// pris tel quel (Latin-1), ce qui rend lisibles les vieux fichiers "ANSI".
static inline uint32_t utf8Lire(const uint8_t* s, size_t reste, uint8_t& n) {
  uint8_t c = s[0];
  n = 1;
  if (c < 0x80) return c;
  int suite = (c >= 0xF0 && c < 0xF8) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC2 && c < 0xE0) ? 1 : 0;
  if (c >= 0xF8) suite = 0;
  if (suite == 0 || (size_t)suite >= reste) return c;
  uint32_t cp = (suite == 1) ? (c & 0x1F) : (suite == 2) ? (c & 0x0F) : (c & 0x07);
  for (int i = 1; i <= suite; i++) {
    if ((s[i] & 0xC0) != 0x80) return c;
    cp = (cp << 6) | (s[i] & 0x3F);
  }
  n = (uint8_t)(suite + 1);
  return cp;
}

static inline void utf8Ajouter(std::string& out, uint32_t cp) {
  if (cp < 0x80) out += (char)cp;
  else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
  else { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
}

// La police ne contient que les caracteres 32 a 255. Tout le reste est remplace
// par un equivalent simple. Renvoie nullptr si le caractere est affichable tel quel.
static inline const char* remplacement(uint32_t cp) {
  if (cp == '\t') return " ";
  if (cp < 32 || cp == 0x7F) return "";
  if (cp == 0xA0) return " ";
  if (cp == 0xAD) return "";
  if (cp >= 0x80 && cp <= 0x9F) {          // fichiers Windows "ANSI" (CP1252)
    switch (cp) {
      case 0x91: case 0x92: return "'";
      case 0x93: case 0x94: return "\"";
      case 0x96: case 0x97: return "-";
      case 0x85: return "...";
      case 0x8C: return "OE";
      case 0x9C: return "oe";
      case 0x80: return "EUR";
    }
    return "";
  }
  if (cp < 256) return nullptr;
  switch (cp) {
    case 0x0152: return "OE";
    case 0x0153: return "oe";
    case 0x0178: return "Y";
    case 0x2018: case 0x2019: case 0x201A: case 0x02BC: case 0x2032: return "'";
    case 0x201C: case 0x201D: case 0x201E: case 0x2033: return "\"";
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return "-";
    case 0x2026: return "...";
    case 0x2022: return "\xC2\xB7";   // puce -> point median
    case 0x20AC: return "EUR";
    case 0x2039: return "<";
    case 0x203A: return ">";
    case 0xFEFF: case 0x200B: case 0x200C: case 0x200D: case 0x2060: return "";
  }
  if (cp >= 0x2000 && cp <= 0x200A) return " ";
  if (cp == 0x202F || cp == 0x205F || cp == 0x3000) return " ";
  return "?";
}

struct Ligne {
  size_t debut = 0;   // premier octet de la ligne
  size_t fin = 0;     // octet qui suit le dernier caractere affiche
  size_t suite = 0;   // ou commence la ligne suivante
};

class Pagineur {
 public:
  const uint8_t* txt = nullptr;
  size_t len = 0;
  const uint16_t* larg = nullptr;     // largeur en pixels des caracteres 0..255
  int largeurMax = 400;               // largeur utile d'une ligne, en pixels
  int lignesParPage = 20;
  std::vector<uint32_t> pages;        // position du debut de chaque page

  int largeurCp(uint32_t cp) const {
    const char* r = remplacement(cp);
    if (!r) return larg[cp];
    int w = 0;
    const uint8_t* p = (const uint8_t*)r;
    while (*p) {
      uint8_t n;
      uint32_t c = utf8Lire(p, 4, n);
      w += larg[c < 256 ? c : '?'];
      p += n;
    }
    return w;
  }

  static bool estEspace(uint32_t cp) {
    return cp == ' ' || cp == '\t' || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x3000;
  }

  Ligne ligneSuivante(size_t pos) const {
    Ligne L;
    L.debut = pos;
    int w = 0;
    size_t i = pos;
    bool aCoupure = false;
    size_t coupFin = 0, coupSuite = 0;
    while (i < len) {
      uint8_t n;
      uint32_t cp = utf8Lire(txt + i, len - i, n);
      if (cp == '\n') { L.fin = i; L.suite = i + n; return L; }
      if (cp == '\r') { i += n; continue; }
      int cw = largeurCp(cp);
      if (w + cw > largeurMax && i > pos) {
        if (estEspace(cp)) { L.fin = i; L.suite = i + n; }
        else if (aCoupure) { L.fin = coupFin; L.suite = coupSuite; }
        else { L.fin = i; L.suite = i; }          // mot plus long que la ligne
        return L;
      }
      if (estEspace(cp)) { aCoupure = true; coupFin = i; coupSuite = i + n; }
      w += cw;
      i += n;
    }
    L.fin = len;
    L.suite = len;
    return L;
  }

  bool ligneVide(const Ligne& L) const {
    for (size_t i = L.debut; i < L.fin; i++) {
      uint8_t c = txt[i];
      if (c != ' ' && c != '\r' && c != '\t') return false;
    }
    return true;
  }

  // Texte d'une ligne pret a etre affiche (uniquement des caracteres 32..255).
  std::string texteLigne(const Ligne& L) const {
    std::string out;
    size_t i = L.debut;
    while (i < L.fin) {
      uint8_t n;
      uint32_t cp = utf8Lire(txt + i, L.fin - i, n);
      i += n;
      const char* r = remplacement(cp);
      if (r) out += r; else utf8Ajouter(out, cp);
    }
    return out;
  }

  size_t sauterLignesVides(size_t pos) const {
    while (pos < len) {
      Ligne L = ligneSuivante(pos);
      if (!ligneVide(L) || L.suite <= pos) break;
      pos = L.suite;
    }
    return pos;
  }

  // Parcourt une page a partir de 'pos' et appelle surLigne(ligne, numero) pour chaque
  // ligne. Renvoie la position du debut de la page suivante.
  template <typename F>
  size_t parcourirPage(size_t pos, F surLigne) const {
    int n = 0;
    int vides = 0;
    while (n < lignesParPage && pos < len) {
      Ligne L = ligneSuivante(pos);
      size_t suivant = (L.suite > pos) ? L.suite : pos + 1;
      if (ligneVide(L)) {
        vides++;
        if (vides > 1 || n == 0) { pos = suivant; continue; }   // pas de vides en trop
      } else {
        vides = 0;
      }
      surLigne(L, n);
      n++;
      pos = suivant;
    }
    return pos;
  }

  void paginer() {
    pages.clear();
    size_t pos = 0;
    while (pos < len) {
      pos = sauterLignesVides(pos);
      if (pos >= len) break;
      pages.push_back((uint32_t)pos);
      pos = parcourirPage(pos, [](const Ligne&, int) {});
    }
    if (pages.empty()) pages.push_back(0);
  }

  int nbPages() const { return (int)pages.size(); }

  // Numero de la page qui contient la position 'offset'.
  int pageDe(size_t offset) const {
    auto it = std::upper_bound(pages.begin(), pages.end(), (uint32_t)offset);
    int p = (int)(it - pages.begin()) - 1;
    return p < 0 ? 0 : p;
  }

  size_t finDePage(int p) const {
    return (p + 1 < nbPages()) ? pages[p + 1] : len;
  }
};

// ---------------------------------------------------------------- recherche sans accents ni majuscules
// Transforme un caractere en 0 a 3 lettres minuscules sans accent ("É" -> "e", "œ" -> "oe").
static inline int plierCp(uint32_t cp, char out[4]) {
  if (cp == '\n' || cp == '\t') { out[0] = ' '; return 1; }
  const char* r = remplacement(cp);
  if (r) {
    int n = 0;
    for (const char* p = r; *p && n < 3; p++) {
      unsigned char c = (unsigned char)*p;
      if (c < 128) out[n++] = (char)tolower(c);
    }
    return n;
  }
  if (cp < 128) { out[0] = (char)tolower((int)cp); return 1; }
  static const char* T = "aaaaaaaceeeeiiiidnoooooxouuuuyts" "aaaaaaaceeeeiiiidnooooo/ouuuuyty";   // 0xC0 a 0xFF
  if (cp >= 0xC0 && cp <= 0xFF) { out[0] = T[cp - 0xC0]; return 1; }
  out[0] = '?';
  return 1;
}

static inline std::string plierTexte(const std::string& s) {
  std::string out;
  size_t i = 0;
  char b[4];
  while (i < s.size()) {
    uint8_t n;
    uint32_t cp = utf8Lire((const uint8_t*)s.data() + i, s.size() - i, n);
    i += n;
    int k = plierCp(cp, b);
    out.append(b, (size_t)k);
  }
  return out;
}

// Cherche 'motPlie' (deja passe par plierTexte) dans le texte a partir de 'depuis'.
// Renvoie la position trouvee, ou (size_t)-1.
static inline size_t chercherPlie(const uint8_t* txt, size_t len, size_t depuis, const std::string& motPlie) {
  if (motPlie.empty()) return (size_t)-1;
  char b[4];
  size_t i = depuis;
  while (i < len) {
    uint8_t n0;
    utf8Lire(txt + i, len - i, n0);
    size_t j = i, k = 0;
    bool ok = true;
    while (ok && k < motPlie.size()) {
      if (j >= len) { ok = false; break; }
      uint8_t n;
      uint32_t cp = utf8Lire(txt + j, len - j, n);
      j += n;
      int m = plierCp(cp, b);
      for (int q = 0; q < m; q++) {
        if (k < motPlie.size() && b[q] == motPlie[k]) k++;
        else if (k < motPlie.size()) { ok = false; break; }
      }
    }
    if (ok && k == motPlie.size()) return i;
    i += n0;
  }
  return (size_t)-1;
}

// Nombre de jours ecoules depuis le 1er janvier 2000 (sert a compter les jours de lecture).
static inline int joursDepuis2000(int annee, int jourDeLAnnee) {
  int a = annee - 2000;
  if (a < 0) return 0;
  return a * 365 + (a + 3) / 4 - (a + 99) / 100 + (a + 399) / 400 + jourDeLAnnee;
}
