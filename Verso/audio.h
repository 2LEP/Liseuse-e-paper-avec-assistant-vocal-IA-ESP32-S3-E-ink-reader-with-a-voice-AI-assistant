// Audio : codec ES8311 (micro + haut-parleur), I2S, amplificateur, alimentation.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>
#if __has_include("config.h")
#include "config.h"
#endif

#define FREQ_AUDIO 16000   // 16 kHz, mono, 16 bits : suffisant pour la voix

static I2SClass i2s;
static bool audioPret = false;
static const char* audioEtat = "non démarré";
static int volumeActuel = VOLUME;      // 0 a 100, modifiable dans Reglages

// ---------- petites fonctions I2C ----------
static bool i2cEcrire(uint8_t adr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(adr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static int i2cLire(uint8_t adr, uint8_t reg) {
  Wire.beginTransmission(adr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom((int)adr, 1) != 1) return -1;
  return Wire.read();
}

// ---------- alimentation (puce TG28, compatible AXP2101) ----------
// On s'assure seulement que les sorties ALDO1/2 (audio) et ALDO3 (ecran) sont
// allumees. On ne touche PAS aux tensions reglees en usine.
static void alimActiver() {
  int v = i2cLire(ADR_PMIC, 0x90);
  if (v < 0) { Serial.println("[alim] puce d'alimentation non trouvee (on continue)"); return; }
  if ((v & 0x07) != 0x07) {
    i2cEcrire(ADR_PMIC, 0x90, (uint8_t)(v | 0x07));
    delay(30);
  }
}

// Pourcentage de batterie, ou -1 si inconnu.
static int batteriePourcent() {
  int v = i2cLire(ADR_PMIC, 0xA4);
  if (v < 0 || v > 100) return -1;
  return v;
}

// ---------- codec ES8311 ----------
static bool es8311Demarrer() {
  const uint8_t a = ADR_ES8311;
  if (!i2cEcrire(a, 0x00, 0x1F)) return false;   // remise a zero
  delay(20);
  i2cEcrire(a, 0x00, 0x00);
  i2cEcrire(a, 0x00, 0x80);                      // mise en route, mode esclave
  i2cEcrire(a, 0x01, 0x3F);                      // horloges actives, MCLK sur la broche
  // diviseurs pour MCLK = 256 x frequence d'echantillonnage
  i2cEcrire(a, 0x02, 0x00);
  i2cEcrire(a, 0x03, 0x10);
  i2cEcrire(a, 0x04, 0x10);
  i2cEcrire(a, 0x05, 0x00);
  i2cEcrire(a, 0x06, 0x03);
  i2cEcrire(a, 0x07, 0x00);
  i2cEcrire(a, 0x08, 0xFF);
  i2cEcrire(a, 0x09, 0x0C);                      // entree  I2S 16 bits
  i2cEcrire(a, 0x0A, 0x0C);                      // sortie  I2S 16 bits
  i2cEcrire(a, 0x0D, 0x01);                      // analogique allume
  i2cEcrire(a, 0x0E, 0x02);                      // preampli micro + convertisseur
  i2cEcrire(a, 0x12, 0x00);                      // DAC allume
  i2cEcrire(a, 0x13, 0x10);                      // sortie active
  i2cEcrire(a, 0x1C, 0x6A);                      // micro : pas d'egaliseur, coupe le continu
  i2cEcrire(a, 0x37, 0x08);                      // DAC : pas d'egaliseur
  // volume haut-parleur
  int vol = constrain(volumeActuel, 0, 100);
  i2cEcrire(a, 0x32, vol == 0 ? 0 : (uint8_t)(vol * 256 / 100 - 1));
  // micro
  i2cEcrire(a, 0x17, 0xC8);
  i2cEcrire(a, 0x14, (uint8_t)(0x1A | (MICRO_NUMERIQUE ? 0x40 : 0x00)));
  i2cEcrire(a, 0x16, (uint8_t)constrain(GAIN_MICRO, 0, 7));
  return true;
}

// Change le volume du haut-parleur (0 a 100).
static void audioVolume(int v) {
  volumeActuel = constrain(v, 0, 100);
  if (audioPret) i2cEcrire(ADR_ES8311, 0x32, volumeActuel == 0 ? 0 : (uint8_t)(volumeActuel * 256 / 100 - 1));
}

// Endort le codec avant la mise en veille de l'appareil (il est reinitialise au reveil).
static void audioVeille() {
  const uint8_t a = ADR_ES8311;
  i2cEcrire(a, 0x32, 0x00);
  i2cEcrire(a, 0x17, 0x00);
  i2cEcrire(a, 0x0E, 0xFF);
  i2cEcrire(a, 0x12, 0x02);
  i2cEcrire(a, 0x14, 0x00);
  i2cEcrire(a, 0x0D, 0xFA);
  i2cEcrire(a, 0x00, 0x1F);
  i2cEcrire(a, 0x01, 0x00);
  i2cEcrire(a, 0x0D, 0xFC);
}

static void ampli(bool actif) {
  digitalWrite(AMPLI_PIN, actif ? HIGH : LOW);
  if (actif) delay(60);          // l'ampli met un peu de temps a demarrer : sinon le debut des sons courts est perdu
}

static bool audioDemarrer() {
  pinMode(AMPLI_PIN, OUTPUT);
  ampli(false);
  i2s.setPins(I2S_BCLK, I2S_LRCK, I2S_SORTIE, I2S_ENTREE, I2S_MCLK);
  if (!i2s.begin(I2S_MODE_STD, FREQ_AUDIO, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    Serial.println("[audio] echec I2S");
    audioEtat = "échec du démarrage I2S";
    return false;
  }
  delay(20);
  if (!es8311Demarrer()) {
    Serial.println("[audio] codec ES8311 non trouve");
    audioEtat = "puce audio ES8311 non trouvée";
    return false;
  }
  audioPret = true;
  audioEtat = "prêt";
  Serial.println("[audio] pret");
  return true;
}

static void audioSilence(int ms) {
  static int16_t zero[160];   // initialise a 0
  for (int i = 0; i < ms / 10; i++) i2s.write((const uint8_t*)zero, sizeof(zero));
}

// Joue des echantillons 16 bits mono deja en memoire.
static void audioJouer(const uint8_t* pcm, size_t octets) {
  if (!audioPret || octets < 2) return;
  ampli(true);
  audioSilence(60);
  size_t pos = 0;
  while (pos < octets) {
    size_t n = min((size_t)2048, octets - pos) & ~(size_t)1;
    if (n == 0) break;
    i2s.write(pcm + pos, n);
    pos += n;
  }
  audioSilence(120);
  ampli(false);
}

static void audioBip(int frequence, int ms) {
  if (!audioPret) return;
  static int16_t buf[FREQ_AUDIO / 5];   // 200 ms maximum
  int n = min((int)(FREQ_AUDIO * ms / 1000), (int)(sizeof(buf) / 2));
  for (int i = 0; i < n; i++) {
    float env = min(1.0f, min(i, n - 1 - i) / 80.0f);   // debut et fin en douceur
    buf[i] = (int16_t)(12000.0f * env * sinf(2.0f * PI * frequence * i / FREQ_AUDIO));
  }
  audioJouer((const uint8_t*)buf, (size_t)n * 2);
}

// Sonnerie d'alarme : bips aigus en continu, ampli allume pendant toute la sonnerie
// (comme pour la musique, qui elle s'entend bien). S'arrete quand arreter() renvoie vrai, ou apres dureeMax ms.
static void audioSonnerie(bool (*arreter)(), uint32_t dureeMax) {
  if (!audioPret) return;
  static int16_t bloc[FREQ_AUDIO / 100];                 // 10 ms de son
  const int N = FREQ_AUDIO / 100;
  // motif de 1,2 s : quatre bips (1100 / 1500 Hz) de 120 ms separes de 60 ms, puis un silence
  static const int16_t MOTIF[][2] = {{1100, 12}, {0, 6}, {1500, 12}, {0, 6}, {1100, 12}, {0, 6}, {1500, 12}, {0, 54}};
  ampli(true);
  audioSilence(80);
  uint32_t debut = millis();
  float phase = 0;
  while (millis() - debut < dureeMax) {
    for (const auto& m : MOTIF) {
      for (int b = 0; b < m[1]; b++) {
        if (arreter()) { audioSilence(60); ampli(false); return; }
        for (int i = 0; i < N; i++) {
          if (m[0] == 0) { bloc[i] = 0; continue; }
          phase += 2.0f * PI * m[0] / FREQ_AUDIO;
          if (phase > 2.0f * PI) phase -= 2.0f * PI;
          float s = sinf(phase) + 0.30f * sinf(3.0f * phase);  // un peu de « grain » : s'entend mieux qu'un son pur
          bloc[i] = (int16_t)(16000.0f * s / 1.3f);
        }
        i2s.write((const uint8_t*)bloc, sizeof(bloc));
      }
    }
  }
  audioSilence(60);
  ampli(false);
}

// Son synthetise : la frequence glisse de f0 a f1 (en Hz) pendant 'ms' millisecondes.
// 'decroissant' : le son s'eteint progressivement, comme une note qui resonne.
static void audioTon(float f0, float f1, int ms, float force, bool decroissant) {
  static int16_t bloc[256];
  const int total = FREQ_AUDIO * ms / 1000;
  float phase = 0;
  for (int i = 0; i < total;) {
    int n = min(256, total - i);
    for (int k = 0; k < n; k++) {
      float p = (float)(i + k) / (float)total;
      phase += 2.0f * PI * (f0 + (f1 - f0) * p) / FREQ_AUDIO;
      if (phase > 2.0f * PI) phase -= 2.0f * PI;
      float s = (sinf(phase) + 0.35f * sinf(3.0f * phase)) / 1.35f;      // timbre un peu "vieux terminal"
      float bord = min(1.0f, min(i + k, total - 1 - (i + k)) / 60.0f);   // debut et fin en douceur
      float enveloppe = decroissant ? expf(-4.0f * p) : 1.0f;
      bloc[k] = (int16_t)(9000.0f * force * enveloppe * bord * s);
    }
    i2s.write((const uint8_t*)bloc, (size_t)n * 2);
    i += n;
  }
}

// Petit "clic" de relais (bruit tres court).
static void audioClic() {
  static int16_t bloc[200];
  for (int k = 0; k < 200; k++) bloc[k] = (int16_t)((float)random(-7000, 7000) * (1.0f - k / 200.0f));
  i2s.write((const uint8_t*)bloc, sizeof(bloc));
}

// Son de demarrage, fabrique par la liseuse elle-meme (ni serveur ni carte SD) :
// trois clics, une montee, puis trois notes dont la derniere resonne.
static void audioSonDemarrage() {
  if (!audioPret) return;
  audioSilence(30);
  ampli(true);
  for (int i = 0; i < 3; i++) { audioClic(); audioSilence(60); }
  audioTon(160, 720, 420, 0.8f, false);
  audioSilence(50);
  audioTon(660, 660, 90, 1.0f, false);
  audioSilence(40);
  audioTon(880, 880, 90, 1.0f, false);
  audioSilence(40);
  audioTon(1320, 1320, 450, 1.0f, true);
  audioSilence(120);
  ampli(false);
}

// Enregistre le micro tant que continuer() renvoie vrai. Renvoie le nombre d'octets.
static size_t audioEnregistrer(uint8_t* dst, size_t maxOctets, bool (*continuer)()) {
  if (!audioPret) return 0;
  static char poubelle[512];
  uint32_t t = millis();
  while (millis() - t < 120) i2s.readBytes(poubelle, sizeof(poubelle));   // vide l'ancien son
  size_t n = 0;
  while (n + 1024 <= maxOctets && continuer()) {
    n += i2s.readBytes((char*)dst + n, 1024);
  }
  return n & ~(size_t)1;
}
