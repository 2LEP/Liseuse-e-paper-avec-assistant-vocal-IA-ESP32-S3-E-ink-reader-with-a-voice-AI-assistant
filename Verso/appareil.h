// Programme principal de la liseuse 2LEP : demarrage, puis accueil.
// Le code est range dans : ui.h (interface), reseau.h (Wi-Fi et IA), applis.h (applications).
#pragma once
#include "applis.h"

static bool sdDemarrer() {
  SD_MMC.setPins(SD_CLK, SD_CMD, SD_D0, SD_D1, SD_D2, SD_D3);
  sdUnBit = false;
  if (SD_MMC.begin("/sdcard", false)) return true;
  SD_MMC.end();                                   // 2e essai, en mode simple (1 fil de donnees)
  sdUnBit = true;
  if (SD_MMC.begin("/sdcard", true)) return true;
  SD_MMC.end();
  sdUnBit = false;
  return false;
}

static void demarrerAppareil() {
  Serial.begin(115200);
  // Vrai si l'appareil sort de veille (appui sur un bouton ou alarme), faux a l'allumage.
  bool reveil = esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED;

  // Rend les broches utilisees pendant la veille a leur role normal.
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)AMPLI_PIN);
  const int boutons[4] = {BTN_HAUT, BTN_BAS, BTN_APPUI, BTN_PARLER};
  for (int i = 0; i < 4; i++) {
    rtc_gpio_deinit((gpio_num_t)boutons[i]);
    pinMode(boutons[i], INPUT_PULLUP);
  }

  Wire.begin(I2C_SDA, I2C_SCL);
  alimActiver();
  pwrDemarrer();
  prefs.begin("enigma", false);      // nom interne garde tel quel : conserve les reglages des versions precedentes
  chargerReglages();

  wifiCharger();
  wifiDemarrer();
  configTzTime(FUSEAU_HORAIRE, "pool.ntp.org", "time.google.com");   // heure par Internet

  SPI.begin(EPD_SCLK, -1, EPD_MOSI, EPD_CS);
  ecran.init(0);
  ecran.setRotation(ROTATION_ECRAN);
  u8.begin(ecran);
  rotationAuDemarrage();                          // rotation automatique : ecran dans le bon sens des le depart
  if (!reveil) afficher([]() { dessinerLogo(); }, true);

  tampon = (uint8_t*)ps_malloc(CTX_MAX + AUDIO_MAX + 256);
  if (!tampon) Serial.println("[memoire] PSRAM absente : verifie Outils > PSRAM > OPI PSRAM");
  audioDemarrer();
  sdOk = sdDemarrer();
  Serial.println(sdOk ? "[sd] carte prete" : "[sd] pas de carte");

  if (!reveil && sonDemarrage) audioSonDemarrage();       // petit son d'allumage (reglable dans Reglages)
  if (!reveil) delay(400);

  // Surveille l'insertion d'une carte SD en arriere-plan.
  xTaskCreatePinnedToCore(tacheCarteSD, "carteSD", 6144, nullptr, 1, nullptr, 0);

  preparerPolices();
  derniereActivite = millis();
  attendreRelache();

  if (!psramFound()) {
    voirTexte(tr("Attention : la mémoire étendue (PSRAM) n'est pas activée.\n\nSans elle, les livres, le micro et la voix ne fonctionnent pas.\n\nDans Arduino IDE : Outils > PSRAM > OPI PSRAM, puis téléverse à nouveau."));
  }

  // A chaque allumage (pas au reveil de veille) : ecran de bienvenue 2LEP Verso apres le logo.
  // Il reste 4 secondes (6 au tout premier allumage) ; un appui le fait passer.
  if (!reveil) {
    afficherBienvenue();
    attendreTouche(prefs.isKey("langue") ? 4000 : 6000, false);
  }
  // Tout premier allumage : choix de la langue, puis petit guide (on peut le revoir dans Reglages).
  if (!prefs.isKey("langue")) choisirLangue(true);
  if (!prefs.getBool("tuto_vu", false)) tutoriel();

  // Si un livre etait ouvert (avant une veille, une extinction ou une panne de batterie),
  // on reprend directement la lecture a la bonne page.
  std::string reprise = prefs.getString("reprise", "").c_str();
  if (sdOk && !reprise.empty()) lire(reprise);
}

static void boucleAppareil() {
  accueil();
}
