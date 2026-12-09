// Petits outils pour parler a une IA en ligne : JSON minimal et en-tete WAV. C++ pur.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <string>

// Prepare un texte pour le mettre entre guillemets dans du JSON.
static inline std::string jsonEchapper(const std::string& s) {
  std::string o;
  o.reserve(s.size() + 16);
  for (unsigned char c : s) {
    if (c == '"') o += "\\\"";
    else if (c == '\\') o += "\\\\";
    else if (c == '\n') o += "\\n";
    else if (c == '\t') o += " ";
    else if (c < 0x20) continue;
    else o += (char)c;
  }
  return o;
}

static inline void utf8AjouterLarge(std::string& out, uint32_t cp) {
  if (cp < 0x80) out += (char)cp;
  else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
  else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
}

static inline bool jsonHex4(const std::string& s, size_t i, uint32_t& v) {
  if (i + 4 > s.size()) return false;
  v = 0;
  for (int k = 0; k < 4; k++) {
    char c = s[i + k];
    v <<= 4;
    if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
    else if (c >= 'a' && c <= 'f') v |= (uint32_t)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') v |= (uint32_t)(c - 'A' + 10);
    else return false;
  }
  return true;
}

// Lit une chaine JSON qui commence au guillemet s[i]. Avance i apres le guillemet de fin.
static inline bool jsonLireChaine(const std::string& s, size_t& i, std::string& out) {
  out.clear();
  if (i >= s.size() || s[i] != '"') return false;
  i++;
  while (i < s.size()) {
    char c = s[i++];
    if (c == '"') return true;
    if (c != '\\') { out += c; continue; }
    if (i >= s.size()) return false;
    char e = s[i++];
    switch (e) {
      case 'n': out += '\n'; break;
      case 't': out += ' '; break;
      case 'r': case 'b': case 'f': break;
      case 'u': {
        uint32_t cp, bas;
        if (!jsonHex4(s, i, cp)) return false;
        i += 4;
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u' &&
            jsonHex4(s, i + 2, bas) && bas >= 0xDC00 && bas <= 0xDFFF) {
          cp = 0x10000 + ((cp - 0xD800) << 10) + (bas - 0xDC00);
          i += 6;
        }
        utf8AjouterLarge(out, cp);
        break;
      }
      default: out += e;
    }
  }
  return false;
}

// Cherche la premiere cle "cle" dont la valeur est un texte, et renvoie ce texte.
static inline bool jsonExtraire(const std::string& s, const char* cle, std::string& valeur) {
  size_t i = 0;
  std::string t;
  while (i < s.size()) {
    if (s[i] != '"') { i++; continue; }
    if (!jsonLireChaine(s, i, t)) return false;
    size_t j = i;
    while (j < s.size() && isspace((unsigned char)s[j])) j++;
    if (j < s.size() && s[j] == ':') {
      j++;
      while (j < s.size() && isspace((unsigned char)s[j])) j++;
      if (t == cle && j < s.size() && s[j] == '"') {
        i = j;
        return jsonLireChaine(s, i, valeur);
      }
    }
  }
  return false;
}

// En-tete d'un fichier WAV (44 octets) : mono, 16 bits.
static inline void wavEnTete(uint8_t* h, uint32_t octetsAudio, uint32_t frequence) {
  auto u32 = [&](int pos, uint32_t v) { h[pos] = v & 0xFF; h[pos + 1] = (v >> 8) & 0xFF; h[pos + 2] = (v >> 16) & 0xFF; h[pos + 3] = (v >> 24) & 0xFF; };
  auto u16 = [&](int pos, uint16_t v) { h[pos] = v & 0xFF; h[pos + 1] = (v >> 8) & 0xFF; };
  memcpy(h, "RIFF", 4); u32(4, 36 + octetsAudio); memcpy(h + 8, "WAVEfmt ", 8);
  u32(16, 16); u16(20, 1); u16(22, 1); u32(24, frequence); u32(28, frequence * 2); u16(32, 2); u16(34, 16);
  memcpy(h + 36, "data", 4); u32(40, octetsAudio);
}

static inline std::string rogner(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && isspace((unsigned char)s[a])) a++;
  while (b > a && isspace((unsigned char)s[b - 1])) b--;
  return s.substr(a, b - a);
}

// ---------------------------------------------------------------- JSON : nombres et tableaux (meteo)
// Position juste apres l'accolade ouvrante de l'objet "cle", ou std::string::npos.
static inline size_t jsonObjet(const std::string& s, const char* cle, size_t depuis = 0) {
  size_t i = depuis;
  std::string t;
  while (i < s.size()) {
    if (s[i] != '"') { i++; continue; }
    if (!jsonLireChaine(s, i, t)) return std::string::npos;
    size_t j = i;
    while (j < s.size() && isspace((unsigned char)s[j])) j++;
    if (j < s.size() && s[j] == ':') {
      j++;
      while (j < s.size() && isspace((unsigned char)s[j])) j++;
      if (t == cle && j < s.size() && s[j] == '{') return j + 1;
    }
  }
  return std::string::npos;
}

// Position de la valeur de la cle "cle" (apres les deux-points), ou npos.
static inline size_t jsonValeur(const std::string& s, const char* cle, size_t depuis) {
  size_t i = depuis;
  std::string t;
  while (i < s.size()) {
    if (s[i] != '"') { i++; continue; }
    if (!jsonLireChaine(s, i, t)) return std::string::npos;
    size_t j = i;
    while (j < s.size() && isspace((unsigned char)s[j])) j++;
    if (j < s.size() && s[j] == ':') {
      j++;
      while (j < s.size() && isspace((unsigned char)s[j])) j++;
      if (t == cle) return j;
    }
  }
  return std::string::npos;
}

static inline bool jsonNombre(const std::string& s, const char* cle, size_t depuis, double& v) {
  size_t p = jsonValeur(s, cle, depuis);
  if (p == std::string::npos || p >= s.size()) return false;
  char c = s[p];
  if (!(c == '-' || (c >= '0' && c <= '9'))) return false;
  v = strtod(s.c_str() + p, nullptr);
  return true;
}

// Lit un tableau de nombres : "cle":[1,2.5,null,...]. Les "null" deviennent 0.
static inline int jsonTableau(const std::string& s, const char* cle, size_t depuis, double* out, int maxi) {
  size_t p = jsonValeur(s, cle, depuis);
  if (p == std::string::npos || p >= s.size() || s[p] != '[') return 0;
  p++;
  int n = 0;
  while (p < s.size() && s[p] != ']' && n < maxi) {
    while (p < s.size() && (isspace((unsigned char)s[p]) || s[p] == ',')) p++;
    if (p >= s.size() || s[p] == ']') break;
    char* fin = nullptr;
    double v = strtod(s.c_str() + p, &fin);
    size_t q = (size_t)(fin - s.c_str());
    if (q == p) { v = 0; while (q < s.size() && s[q] != ',' && s[q] != ']') q++; }   // null
    out[n++] = v;
    p = q;
  }
  return n;
}

// Lit un tableau de textes : "cle":["a","b",...].
static inline int jsonTableauTextes(const std::string& s, const char* cle, size_t depuis, std::string* out, int maxi) {
  size_t p = jsonValeur(s, cle, depuis);
  if (p == std::string::npos || p >= s.size() || s[p] != '[') return 0;
  p++;
  int n = 0;
  while (p < s.size() && s[p] != ']' && n < maxi) {
    if (s[p] != '"') { p++; continue; }
    if (!jsonLireChaine(s, p, out[n])) break;
    n++;
  }
  return n;
}

// ---------------------------------------------------------------- meteo et dates
// Code meteo international (WMO) -> description en francais.
static inline const char* meteoTexte(int code) {
  if (code == 0) return "Ciel dégagé";
  if (code == 1) return "Peu nuageux";
  if (code == 2) return "Éclaircies";
  if (code == 3) return "Couvert";
  if (code == 45 || code == 48) return "Brouillard";
  if (code >= 51 && code <= 57) return "Bruine";
  if (code >= 61 && code <= 65) return "Pluie";
  if (code == 66 || code == 67) return "Pluie verglaçante";
  if (code >= 71 && code <= 77) return "Neige";
  if (code >= 80 && code <= 82) return "Averses";
  if (code == 85 || code == 86) return "Averses de neige";
  if (code >= 95) return "Orage";
  return "Temps variable";
}

// 0 = soleil, 1 = soleil + nuage, 2 = nuage, 3 = brouillard, 4 = pluie, 5 = neige, 6 = orage
static inline int meteoIcone(int code) {
  if (code <= 1) return 0;
  if (code == 2) return 1;
  if (code == 3) return 2;
  if (code == 45 || code == 48) return 3;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return 5;
  if (code >= 95) return 6;
  if (code >= 51) return 4;
  return 2;
}

// Jour de la semaine d'une date : 0 = lundi ... 6 = dimanche.
static inline int jourSemaine(int annee, int mois, int jour) {
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (mois < 3) annee -= 1;
  int d = (annee + annee / 4 - annee / 100 + annee / 400 + t[mois - 1] + jour) % 7;   // 0 = dimanche
  return (d + 6) % 7;
}

static inline int joursDansMois(int annee, int mois) {
  static const int n[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (mois == 2 && ((annee % 4 == 0 && annee % 100 != 0) || annee % 400 == 0)) return 29;
  return n[mois - 1];
}

static const char* const NOMS_JOURS[7] = {"lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi", "dimanche"};
static const char* const NOMS_MOIS[12] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août",
                                          "septembre", "octobre", "novembre", "décembre"};
