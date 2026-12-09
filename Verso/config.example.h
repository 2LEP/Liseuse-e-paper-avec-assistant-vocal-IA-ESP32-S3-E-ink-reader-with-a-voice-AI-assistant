// =====================================================================
//  2LEP Verso - reglages.  C'est le SEUL fichier que tu as besoin de modifier.
//
//  1. Copie ce fichier et renomme la copie en  config.h  (dans le meme dossier).
//  2. Remplis config.h. Il n'est jamais envoye sur GitHub (voir .gitignore) :
//     ton mot de passe Wi-Fi et ta cle Groq restent chez toi.
// =====================================================================
#pragma once

// ---------- 1. A REMPLIR (garde bien les guillemets) ------------------
#define WIFI_NOM      "NOM_DE_TON_WIFI"       // Wi-Fi 2,4 GHz uniquement (pas de 5 GHz)
#define WIFI_MDP      "MOT_DE_PASSE_DU_WIFI"

// Ou tourne l'IA ?
//   1 = en ligne (Groq, gratuit) : pas besoin de PC, il faut juste la cle ci-dessous
//   2 = serveur a la maison (PC ou Raspberry) : il faut SERVEUR_IP ci-dessous
#define MODE_IA       1
#define GROQ_CLE      "COLLE_TA_CLE_GROQ_ICI"  // creee sur console.groq.com, commence par gsk_

#define SERVEUR_IP    "192.168.1.XX"          // adresse affichee par le serveur (mode 2 et lecture a voix haute)
#define SERVEUR_PORT  8000

// Meteo : ta ville et ses coordonnees (cherche "latitude longitude <ta ville>" sur Internet)
#define METEO_VILLE      "Paris"
#define METEO_LATITUDE   48.85
#define METEO_LONGITUDE  2.35

// ---------- 2. Confort (tu peux laisser tel quel) ----------------------
#define ROTATION_ECRAN         3    // mets 1 si l'image est a l'envers
#define INVERSER_MOLETTE       0    // mets 1 si "page suivante" et "page precedente" sont inverses
#define VOLUME                 80   // haut-parleur, de 0 a 100
#define GAIN_MICRO             4    // micro, de 0 (faible) a 7 (fort)
#define DUREE_MAX_QUESTION_S   20   // duree maximale d'une question, en secondes
#define PAGES_AVANT_NETTOYAGE  12   // un rafraichissement complet (flash) toutes les N pages

// Police du texte. Autres tailles possibles : u8g2_font_helvR18_tf (plus petit),
// u8g2_font_ncenR24_tf (avec empattements, style "livre").
#define POLICE_LIVRE  u8g2_font_helvR24_tf
#define POLICE_TITRE  u8g2_font_helvB18_tf
#define POLICE_PETITE u8g2_font_helvR12_tf

// ---------- 3. Brochage de la carte Waveshare ESP32-S3-ePaper-3.97 -----
// (ne change rien ici sauf si le guide te le demande dans "Depannage")
#define EPD_BUSY   3
#define EPD_DC     9
#define EPD_CS     10
#define EPD_SCLK   11
#define EPD_MOSI   12
#define EPD_RST    46

#define I2C_SDA    41
#define I2C_SCL    42

#define I2S_MCLK   13
#define I2S_BCLK   14
#define I2S_LRCK   47
#define I2S_SORTIE 48   // ESP32 -> codec (haut-parleur)
#define I2S_ENTREE 21   // codec -> ESP32 (micro)
#define AMPLI_PIN  39   // active l'amplificateur du haut-parleur
#define MICRO_NUMERIQUE 0

#define SD_CLK     16
#define SD_CMD     17
#define SD_D0      15
#define SD_D1      7
#define SD_D2      8
#define SD_D3      18

#define BTN_HAUT    4   // molette vers le haut
#define BTN_APPUI   5   // appui sur la molette
#define BTN_BAS     6   // molette vers le bas
#define BTN_PARLER  0   // bouton BOOT : maintenir pour parler a l'IA

#define ADR_ES8311 0x18
#define ADR_PMIC   0x34
