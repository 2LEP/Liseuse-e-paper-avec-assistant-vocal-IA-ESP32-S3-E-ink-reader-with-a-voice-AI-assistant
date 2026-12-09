// Wi-Fi, questions a l'IA (en ligne ou serveur maison), application Reseau.
#pragma once
#include "ui.h"

// Le livre en cours (defini ici car l'IA recoit la page affichee).
static Pagineur livre;
static uint8_t* texteLivre = nullptr;
static std::string titreLivre, cheminLivre;
static int pageLivre = 0;

// ------------------------------------------------------------------ Wi-Fi
static std::string wifiNom, wifiMdp;      // reseau utilise
#define NB_RESEAUX_CONNUS 4

static void wifiCharger() {
  wifiNom = prefs.getString("wifi_s", WIFI_NOM).c_str();
  wifiMdp = prefs.getString("wifi_p", WIFI_MDP).c_str();
}

static void wifiDemarrer() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiNom.c_str(), wifiMdp.c_str());     // se connecte en arriere-plan
}

static bool wifiPret(uint32_t attenteMs) {
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - t > attenteMs) { WiFi.reconnect(); return false; }
    delay(100);
  }
  return true;
}

// Mot de passe deja enregistre pour ce reseau ? (vrai + mot de passe si oui)
static bool wifiConnu(const std::string& nom, std::string& mdp) {
  if (nom == WIFI_NOM) { mdp = WIFI_MDP; return true; }
  for (int i = 0; i < NB_RESEAUX_CONNUS; i++) {
    char ks[8], kp[8];
    snprintf(ks, sizeof(ks), "ks%d", i);
    snprintf(kp, sizeof(kp), "kp%d", i);
    if (nom == prefs.getString(ks, "").c_str()) { mdp = prefs.getString(kp, "").c_str(); return true; }
  }
  return false;
}

static void wifiRetenir(const std::string& nom, const std::string& mdp) {
  prefs.putString("wifi_s", nom.c_str());
  prefs.putString("wifi_p", mdp.c_str());
  if (nom == WIFI_NOM) return;                                    // deja dans config.h
  char ks[8], kp[8];
  for (int i = 0; i < NB_RESEAUX_CONNUS; i++) {                    // deja connu : met a jour le mot de passe
    snprintf(ks, sizeof(ks), "ks%d", i);
    snprintf(kp, sizeof(kp), "kp%d", i);
    if (nom == prefs.getString(ks, "").c_str()) { prefs.putString(kp, mdp.c_str()); return; }
  }
  int place = (int)prefs.getInt("kn", 0) % NB_RESEAUX_CONNUS;     // sinon remplace le plus ancien
  snprintf(ks, sizeof(ks), "ks%d", place);
  snprintf(kp, sizeof(kp), "kp%d", place);
  prefs.putString(ks, nom.c_str());
  prefs.putString(kp, mdp.c_str());
  prefs.putInt("kn", place + 1);
}

// Application Reseau : liste des Wi-Fi visibles, connexion a un autre reseau.
static void appReseau() {
  int choix = 1;
  for (;;) {
    bandeau(tr("Recherche des réseaux Wi-Fi..."));
    int n = WiFi.scanNetworks();
    std::vector<Entree> e;
    std::vector<std::string> noms;
    std::vector<bool> ouverts;
    e.push_back({tr("Actualiser la liste"), ""});
    bool connecte = WiFi.status() == WL_CONNECTED;
    for (int i = 0; i < n && noms.size() < 12; i++) {
      std::string nom = WiFi.SSID(i).c_str();
      if (nom.empty() || std::find(noms.begin(), noms.end(), nom) != noms.end()) continue;
      bool ouvert = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
      int qualite = constrain(2 * ((int)WiFi.RSSI(i) + 100), 0, 100);
      std::string droite = std::to_string(qualite) + " %";
      if (connecte && nom == wifiNom) droite = tr("connecté  ") + droite;
      else if (ouvert) droite = tr("ouvert  ") + droite;
      noms.push_back(nom);
      ouverts.push_back(ouvert);
      e.push_back({nom, droite});
    }
    WiFi.scanDelete();
    int c = choisir(noms.empty() ? tr("Réseau : aucun Wi-Fi trouvé") : tr("Réseau Wi-Fi"), e, choix);
    if (c < 0) return;
    if (c == 0) continue;

    std::string nom = noms[c - 1], mdp;
    if (!ouverts[c - 1] && !wifiConnu(nom, mdp)) {
      if (!saisirTexte((tr("Mot de passe : ") + nom).c_str(), mdp)) continue;
    }
    bandeau((tr("Connexion à ") + nom + "...").c_str());
    WiFi.disconnect();
    delay(200);
    WiFi.begin(nom.c_str(), mdp.c_str());
    uint32_t t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) delay(200);
    if (WiFi.status() == WL_CONNECTED) {
      wifiNom = nom;
      wifiMdp = mdp;
      wifiRetenir(nom, mdp);
      voirTexte(tr("Connecté à ") + nom + tr(".\n\nCe réseau sera utilisé aux prochains démarrages."));
    } else {
      voirTexte(tr("Connexion impossible à ") + nom + tr(".\n\nLe mot de passe est peut-être incorrect, ou le réseau est en 5 GHz (la liseuse ne voit que le 2,4 GHz)."));
      WiFi.disconnect();
      WiFi.begin(wifiNom.c_str(), wifiMdp.c_str());      // revient au reseau precedent
    }
  }
}

// ------------------------------------------------------------------ serveur maison
static String adresse(const char* chemin) {
  return String("http://") + SERVEUR_IP + ":" + String(SERVEUR_PORT) + chemin;
}

static String encoderUrl(const std::string& s) {
  String out;
  char h[4];
  for (unsigned char c : s) {
    if (isalnum(c)) out += (char)c;
    else { snprintf(h, sizeof(h), "%%%02X", c); out += h; }
  }
  return out;
}

// Telecharge un son complet dans 'tampon'. Renvoie sa taille en octets (0 si echec).
static size_t telechargerSon(const char* chemin) {
  HTTPClient http;
  http.begin(adresse(chemin));
  http.setConnectTimeout(4000);
  http.setTimeout(30000);
  size_t recu = 0;
  if (http.GET() == 200) {
    int taille = http.getSize();
    Stream* flux = http.getStreamPtr();
    if (taille > 0 && (size_t)taille <= CTX_MAX + AUDIO_MAX && flux) {
      while (recu < (size_t)taille) {
        size_t n = flux->readBytes((char*)tampon + recu, (size_t)taille - recu);
        if (n == 0) break;
        recu += n;
      }
      if (recu != (size_t)taille) recu = 0;
    }
  }
  http.end();
  return recu;
}

static const char* const SERVEUR_ANCIEN =
  "Le serveur du PC est une ancienne version, qui ne connaît pas cette fonction (erreur 404).\n\n"
  "Remplace le fichier serveur_2lep.py de ton dossier serveur_pc par celui du dernier zip, puis relance le serveur.";

// Joue le son envoye par le serveur au fur et a mesure qu'il arrive.
// Un appui sur un bouton l'interrompt. Renvoie vrai si le son a ete joue jusqu'au bout.
static bool jouerFlux(HTTPClient& http) {
  int reste = http.getSize();
  Stream* flux = http.getStreamPtr();
  static uint8_t buf[2048];
  if (!flux || reste <= 1) return true;
  bool complet = true;
  audioSilence(30);
  ampli(true);
  while (reste > 1) {
    if (unBoutonEnfonce()) { complet = false; break; }
    size_t veut = (size_t)min(reste, (int)sizeof(buf)) & ~(size_t)1;
    size_t n = flux->readBytes((char*)buf, veut);
    if (n >= 2) i2s.write(buf, n & ~(size_t)1);
    if (n < veut) break;
    reste -= (int)n;
  }
  audioSilence(120);
  ampli(false);
  return complet;
}

// Joue la reponse parlee du serveur maison.
static void jouerReponseAudio() {
  if (!audioPret) return;
  HTTPClient http;
  http.begin(adresse("/audio"));
  http.setConnectTimeout(4000);
  http.setTimeout(60000);
  if (http.GET() == 200) jouerFlux(http);
  http.end();
}

// Fait lire un texte a voix haute par le serveur maison.
// Renvoie 1 = lu en entier, 0 = interrompu par un appui, -1 = impossible ('erreur' dit pourquoi).
static int direTexte(const std::string& texte, std::string& erreur) {
  if (!audioPret) { erreur = std::string(tr("Le son n'est pas disponible : ")) + tr(audioEtat) + "."; return -1; }
  if (!wifiPret(8000)) { erreur = tr("Pas de Wi-Fi."); return -1; }
  HTTPClient http;
  http.begin(adresse("/voix"));
  http.addHeader("X-Langue", langue == LANGUE_EN ? "en" : "fr");
  http.setConnectTimeout(5000);
  http.setTimeout(60000);
  http.addHeader("Content-Type", "text/plain; charset=utf-8");
  int code = http.POST((uint8_t*)texte.data(), texte.size());
  int resultat = -1;
  if (code == 200) resultat = jouerFlux(http) ? 1 : 0;
  else if (code == 404) erreur = tr(SERVEUR_ANCIEN);
  else if (code > 0) erreur = tr("Le serveur n'a pas pu fabriquer la voix (erreur ") + std::to_string(code) + ").";
  else erreur = std::string(tr("Serveur injoignable à l'adresse ")) + SERVEUR_IP + ".";
  http.end();
  return resultat;
}

// ------------------------------------------------------------------ IA en ligne (Groq)
static const char* CONSIGNES_IA =
  "Tu es l'assistant de lecture intégré à une liseuse à encre électronique. "
  "L'utilisateur lit un livre et te pose des questions à voix haute. "
  "Réponds en français, en texte simple : pas de markdown, pas de listes, pas de titres, pas d'emojis. "
  "Sois clair et court : 120 mots maximum, sauf si on te demande explicitement plus de détails. "
  "Le passage actuellement affiché t'est fourni : appuie-toi dessus (sens d'un mot ou d'une phrase, "
  "personnage, contexte historique, résumé de ce qui vient d'être lu). "
  "Ne révèle jamais la suite de l'histoire, sauf si l'utilisateur le demande clairement. "
  "La question vient d'une dictée vocale et peut contenir des erreurs : devine l'intention. "
  "Si la question n'a aucun rapport avec le livre, réponds-y quand même normalement.";

static std::vector<std::pair<std::string, std::string>> historiqueIA;   // (question, reponse)

// Commandes vocales (definies dans applis.h) : l'IA peut regler une alarme, ouvrir un livre, etc.
static std::string consignesActions();
static bool executerAction(const std::string& reponse);
static std::string livreHistorique;

static std::string erreurGroq(int code, const String& corps) {
  if (code <= 0) return tr("Impossible de joindre le service d'IA en ligne.\n\nVérifie la connexion Internet du Wi-Fi.");
  if (code == 401) return tr("La clé Groq est refusée.\n\nVérifie GROQ_CLE dans config.h.");
  if (code == 429) return tr("Limite gratuite atteinte pour le moment.\n\nRéessaie dans une minute.");
  std::string detail = corps.c_str();
  if (detail.size() > 300) detail.resize(300);
  return std::string(tr("Le service d'IA a répondu une erreur (")) + std::to_string(code) + ").\n\n" + detail;
}

// Envoie le son (deja dans tampon + CTX_MAX) et recupere le texte entendu.
static bool groqTranscrire(size_t nAudio, std::string& texte, std::string& erreur) {
  const std::string limite = "----Limite2LEP7d3f9a51";
  std::string avant;
  auto champ = [&](const char* nom, const char* valeur) {
    avant += "--" + limite + "\r\nContent-Disposition: form-data; name=\"" + nom + "\"\r\n\r\n" + valeur + "\r\n";
  };
  champ("model", GROQ_MODELE_VOIX);
  champ("language", langue == LANGUE_EN ? "en" : "fr");
  champ("response_format", "text");
  avant += "--" + limite + "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"question.wav\"\r\n"
           "Content-Type: audio/wav\r\n\r\n";
  const std::string apres = "\r\n--" + limite + "--\r\n";

  // On ecrit l'en-tete juste avant le son et la fin juste apres : un seul bloc a envoyer.
  size_t nAvant = avant.size() + 44;
  uint8_t* debut = tampon + CTX_MAX - nAvant;
  memcpy(debut, avant.data(), avant.size());
  wavEnTete(debut + avant.size(), (uint32_t)nAudio, FREQ_AUDIO);
  memcpy(tampon + CTX_MAX + nAudio, apres.data(), apres.size());

  WiFiClientSecure client;
  client.setInsecure();                      // pas de verification du certificat (suffisant ici)
  HTTPClient http;
  http.begin(client, "https://api.groq.com/openai/v1/audio/transcriptions");
  http.setConnectTimeout(8000);
  http.setTimeout(60000);
  http.addHeader("Authorization", String("Bearer ") + GROQ_CLE);
  http.addHeader("Content-Type", String("multipart/form-data; boundary=") + limite.c_str());
  int code = http.POST(debut, nAvant + nAudio + apres.size());
  String corps = (code > 0) ? http.getString() : String();
  http.end();
  if (code != 200) { erreur = erreurGroq(code, corps); return false; }
  texte = rogner(std::string(corps.c_str()));
  return true;
}

// Texte de la page affichee et de la precedente (vide si aucun livre n'est ouvert).
static std::string passageAffiche() {
  if (!texteLivre || livre.nbPages() == 0) return "";
  size_t debut = livre.pages[pageLivre > 0 ? pageLivre - 1 : 0];
  size_t fin = livre.finDePage(pageLivre);
  if (fin - debut > CTX_MAX) debut = fin - CTX_MAX;
  return std::string((const char*)texteLivre + debut, fin - debut);
}

// Envoie une conversation a l'IA en ligne et recupere sa reponse.
static bool groqChat(const std::string& consignes, const std::vector<std::pair<std::string, std::string>>& avant,
                     const std::string& demande, std::string& reponse, std::string& erreur) {
  std::string j = std::string("{\"model\":\"") + GROQ_MODELE_IA + "\",\"max_completion_tokens\":2000,\"messages\":[";
  j += "{\"role\":\"system\",\"content\":\"" + jsonEchapper(consignes) + "\"}";
  for (const auto& e : avant) {
    j += ",{\"role\":\"user\",\"content\":\"" + jsonEchapper(e.first) + "\"}";
    j += ",{\"role\":\"assistant\",\"content\":\"" + jsonEchapper(e.second) + "\"}";
  }
  j += ",{\"role\":\"user\",\"content\":\"" + jsonEchapper(demande) + "\"}]}";

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.begin(client, "https://api.groq.com/openai/v1/chat/completions");
  http.setConnectTimeout(8000);
  http.setTimeout(60000);
  http.addHeader("Authorization", String("Bearer ") + GROQ_CLE);
  http.addHeader("Content-Type", "application/json");
  int code = http.POST((uint8_t*)j.data(), j.size());
  String corps = (code > 0) ? http.getString() : String();
  http.end();
  if (code != 200) { erreur = erreurGroq(code, corps); return false; }
  if (!jsonExtraire(std::string(corps.c_str()), "content", reponse) || rogner(reponse).empty()) {
    erreur = tr("L'IA n'a pas renvoyé de réponse lisible. Réessaie.");
    return false;
  }
  reponse = rogner(reponse);
  return true;
}

static bool groqDemander(const std::string& question, std::string& reponse, std::string& erreur) {
  if (livreHistorique != cheminLivre) { historiqueIA.clear(); livreHistorique = cheminLivre; }
  std::string demande;
  std::string passage = passageAffiche();
  if (!passage.empty()) {
    demande += tr("Livre en cours : ") + titreLivre + "\n\n";
    demande += tr("Passage actuellement à l'écran :\n<<<\n") + nettoyer(passage) + "\n>>>\n\n";
  }
  demande += tr("Question (dictée à la voix) : ") + question;
  if (!groqChat(std::string(tr(CONSIGNES_IA)) + "\n\n" + consignesActions(), historiqueIA, demande, reponse, erreur)) return false;
  if (reponse.find("ACTION:") == std::string::npos) {           // les commandes ne sont pas gardees en memoire
    historiqueIA.push_back(std::make_pair(question, reponse));
    if (historiqueIA.size() > 2) historiqueIA.erase(historiqueIA.begin());
  }
  return true;
}

static std::string questionEnLigne(size_t nAudio) {
  if (strlen(GROQ_CLE) < 10) {
    return tr("Clé Groq manquante.\n\nCrée une clé sur console.groq.com puis colle-la dans config.h, à la ligne GROQ_CLE.");
  }
  std::string question, reponse, erreur;
  if (!groqTranscrire(nAudio, question, erreur)) return erreur;
  if (question.size() < 2) return tr("Je n'ai rien entendu.\n\nMaintiens le bouton du bas enfoncé, parle près du micro, puis relâche.");
  if (!groqDemander(question, reponse, erreur)) return tr("Question : ") + question + "\n\n" + erreur;
  return tr("Question : ") + question + "\n\n" + reponse;
}

// Le serveur maison repond "bien recu" (202) puis travaille. On revient voir toutes les 2 secondes
// si la reponse est prete (10 minutes maximum). Un appui sur la molette annule (renvoie faux).
static bool attendreServeur(int& code, String& corps) {
  if (code != 202) return true;
  uint32_t debut = millis();
  while (code == 202) {
    for (int i = 0; i < 20; i++) {
      delay(100);
      if (digitalRead(BTN_APPUI) == LOW) { attendreRelache(); return false; }
    }
    if (millis() - debut > 600000UL) { code = -1; break; }
    HTTPClient suivi;
    suivi.begin(adresse("/reponse"));
    suivi.setConnectTimeout(4000);
    suivi.setTimeout(15000);
    int c = suivi.GET();
    if (c > 0) { code = c; corps = suivi.getString(); }
    suivi.end();
  }
  return true;
}

static std::string erreurServeur(int code, const String& corps) {
  if (code == 404) return tr(SERVEUR_ANCIEN);
  if (code > 0) return std::string(tr("Le serveur a répondu une erreur (")) + std::to_string(code) + ").\n\n" + corps.c_str();
  return std::string(tr("Serveur injoignable.\n\nVérifie que le serveur tourne sur ton PC et que SERVEUR_IP dans config.h vaut bien l'adresse qu'il affiche.\n\nAdresse actuelle : ")) + SERVEUR_IP;
}

// Demande un texte a l'IA (en ligne ou serveur maison, selon MODE_IA). Faux si echec ou annulation.
static bool demanderTexteIA(const std::string& consignes, const std::string& demande, std::string& reponse, std::string& erreur) {
  if (!wifiPret(8000)) { erreur = tr("Pas de Wi-Fi.\n\nChoisis un réseau dans l'application Réseau."); return false; }
  if (MODE_IA == 1) {
    if (strlen(GROQ_CLE) < 10) { erreur = tr("Clé Groq manquante dans config.h (ligne GROQ_CLE)."); return false; }
    return groqChat(consignes, {}, demande, reponse, erreur);
  }
  HTTPClient http;
  http.begin(adresse("/demande"));
  http.addHeader("X-Langue", langue == LANGUE_EN ? "en" : "fr");
  http.setConnectTimeout(5000);
  http.setTimeout(60000);
  http.addHeader("Content-Type", "text/plain; charset=utf-8");
  http.addHeader("X-Consignes", encoderUrl(consignes));
  int code = http.POST((uint8_t*)demande.data(), demande.size());
  String corps = (code > 0) ? http.getString() : String();
  http.end();
  if (!attendreServeur(code, corps)) { erreur = ""; return false; }
  if (code != 200) { erreur = erreurServeur(code, corps); return false; }
  reponse = rogner(std::string(corps.c_str()));
  return true;
}

// Transforme en texte le son enregistre dans tampon + CTX_MAX (nAudio octets).
static bool transcrireAudio(size_t nAudio, std::string& texte, std::string& erreur) {
  if (!wifiPret(8000)) { erreur = tr("Pas de Wi-Fi.\n\nChoisis un réseau dans l'application Réseau."); return false; }
  if (MODE_IA == 1) {
    if (strlen(GROQ_CLE) < 10) { erreur = tr("Clé Groq manquante dans config.h (ligne GROQ_CLE)."); return false; }
    return groqTranscrire(nAudio, texte, erreur);
  }
  HTTPClient http;
  http.begin(adresse("/transcrire"));
  http.addHeader("X-Langue", langue == LANGUE_EN ? "en" : "fr");
  http.setConnectTimeout(5000);
  http.setTimeout(60000);
  http.addHeader("Content-Type", "application/octet-stream");
  int code = http.POST(tampon + CTX_MAX, nAudio);
  String corps = (code > 0) ? http.getString() : String();
  http.end();
  if (code != 200) { erreur = erreurServeur(code, corps); return false; }
  texte = rogner(std::string(corps.c_str()));
  return true;
}

// Question envoyee au serveur maison. 'audio' devient vrai si une reponse parlee est disponible.
static std::string questionServeur(size_t nAudio, bool& audio) {
  std::string passage = passageAffiche();
  size_t nCtx = passage.size();
  memcpy(tampon + CTX_MAX - nCtx, passage.data(), nCtx);

  HTTPClient http;
  http.begin(adresse("/question"));
  http.addHeader("X-Langue", langue == LANGUE_EN ? "en" : "fr");
  http.setConnectTimeout(5000);
  http.setTimeout(60000);
  http.addHeader("Content-Type", "application/octet-stream");
  http.addHeader("X-Ctx-Len", String((unsigned)nCtx));
  http.addHeader("X-Livre", encoderUrl(titreLivre));
  http.addHeader("X-Consignes", encoderUrl(consignesActions()));
  int code = http.POST(tampon + CTX_MAX - nCtx, nCtx + nAudio);
  String corps = (code > 0) ? http.getString() : String();
  http.end();

  if (!attendreServeur(code, corps)) return "";               // annule par un appui
  if (code == 200) { audio = true; return std::string(corps.c_str()); }
  return erreurServeur(code, corps);
}

// Appelee quand le bouton BOOT est maintenu : enregistre, interroge l'IA, affiche la reponse.
static void poserQuestion() {
  for (;;) {
    if (!tampon) { attendreRelache(); voirTexte(tr("Mémoire insuffisante pour le micro.\n\nDans Arduino IDE : Outils > PSRAM > OPI PSRAM, puis téléverse.")); return; }
    if (!audioPret) { attendreRelache(); voirTexte(tr("Le micro n'a pas démarré (puce audio non trouvée).\n\nLe détail est dans Réglages > Infos système.")); return; }
    audioBip(880, 90);                                        // "je t'ecoute"
    size_t nAudio = audioEnregistrer(tampon + CTX_MAX, AUDIO_MAX, parlerEnfonce);
    if (nAudio < (size_t)FREQ_AUDIO) {                        // moins d'une demi-seconde : on ignore
      audioBip(330, 120);
      return;
    }
    audioBip(660, 70);
    bandeau(tr("Je réfléchis..."));

    std::string texte;
    bool audio = false;
    if (!wifiPret(8000)) texte = tr("Pas de Wi-Fi.\n\nChoisis un réseau dans l'application Réseau (2,4 GHz uniquement).");
    else if (MODE_IA == 1) texte = questionEnLigne(nAudio);
    else texte = questionServeur(nAudio, audio);
    if (texte.empty()) return;                                // annule
    if (executerAction(texte)) return;                        // c'etait une commande : elle est faite

    Touche t = voirTexte(texte, tr("Bouton du bas : retour  -  maintenu : autre question"), audio ? jouerReponseAudio : nullptr);
    if (t != T_PARLER) return;                                // sinon : nouvelle question
  }
}
