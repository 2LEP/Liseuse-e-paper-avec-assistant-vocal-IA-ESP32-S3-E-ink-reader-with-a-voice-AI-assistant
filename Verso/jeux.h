// Les jeux : morpion, puissance 4, memory, pierre-feuille-ciseaux, pendu.
// Ce fichier est inclus par applis.h.
#pragma once

// Deux boutons en bas d'un jeu. sel : 0 = aucun, 1 = celui de gauche, 2 = celui de droite.
static void boutonsJeu(int y, const char* gauche, const char* droite, int sel) {
  for (int b = 0; b < 2; b++) {
    int x = b == 0 ? 45 : 255;
    const char* nom = b == 0 ? gauche : droite;
    if (sel == b + 1) {
      ecran.fillRoundRect(x, y, 180, 54, 12, GxEPD_BLACK);
      ecrireCentre(x + 90, y + 35, nom, POLICE_TITRE, GxEPD_WHITE);
    } else {
      for (int k = 0; k < 2; k++) ecran.drawRoundRect(x + k, y + k, 180 - 2 * k, 54 - 2 * k, 12, GxEPD_BLACK);
      ecrireCentre(x + 90, y + 35, nom, POLICE_TITRE);
    }
  }
}

static void croixEpaisse(int cx, int cy, int d, int ep) {
  for (int k = -ep; k <= ep; k++) {
    ecran.drawLine(cx - d + k, cy - d, cx + d + k, cy + d, GxEPD_BLACK);
    ecran.drawLine(cx + d + k, cy - d, cx - d + k, cy + d, GxEPD_BLACK);
  }
}

// ------------------------------------------------------------------ jeu : morpion
static int morpionGagnant(const int* g) {       // 1 = croix, 2 = ronds, 3 = match nul, 0 = en cours
  static const int L[8][3] = {{0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}};
  for (int i = 0; i < 8; i++)
    if (g[L[i][0]] && g[L[i][0]] == g[L[i][1]] && g[L[i][1]] == g[L[i][2]]) return g[L[i][0]];
  for (int i = 0; i < 9; i++) if (!g[i]) return 0;
  return 3;
}

static int morpionCoupLiseuse(int* g) {
  for (int qui = 2; qui >= 1; qui--) {          // gagner si possible, sinon bloquer
    for (int i = 0; i < 9; i++) {
      if (g[i]) continue;
      g[i] = qui;
      bool gagne = morpionGagnant(g) == qui;
      g[i] = 0;
      if (gagne) return i;
    }
  }
  if (!g[4] && random(4) != 0) return 4;
  int libres[9], n = 0;
  for (int i = 0; i < 9; i++) if (!g[i]) libres[n++] = i;
  return n ? libres[random(n)] : -1;
}

// deuxJoueurs : faux = contre la liseuse (tu as les croix), vrai = deux joueurs a tour de role.
static void jeuMorpion(bool deuxJoueurs) {
  int g[9] = {0};
  int curseur = 4;              // 0..8 = cases, 9 = Quitter, 10 = Rejouer
  int tour = 1, premier = 1;    // 1 = croix, 2 = ronds
  int score1 = 0, score2 = 0;
  bool complet = true;
  for (;;) {
    int etat = morpionGagnant(g);
    if (etat && curseur < 9) curseur = 10;
    afficher([&]() {
      enTete(deuxJoueurs ? tr("Morpion à deux") : tr("Morpion"));
      const int X0 = 45, Y0 = 110, C = 130;
      for (int i = 1; i < 3; i++) {
        ecran.fillRect(X0 + i * C - 2, Y0, 4, 3 * C, GxEPD_BLACK);
        ecran.fillRect(X0, Y0 + i * C - 2, 3 * C, 4, GxEPD_BLACK);
      }
      for (int i = 0; i < 9; i++) {
        int cx = X0 + (i % 3) * C + C / 2, cy = Y0 + (i / 3) * C + C / 2;
        if (g[i] == 1) croixEpaisse(cx, cy, 38, 3);
        else if (g[i] == 2) { ecran.fillCircle(cx, cy, 42, GxEPD_BLACK); ecran.fillCircle(cx, cy, 35, GxEPD_WHITE); }
        if (i == curseur) for (int k = 0; k < 4; k++) ecran.drawRoundRect(cx - 56 + k, cy - 56 + k, 112 - 2 * k, 112 - 2 * k, 12, GxEPD_BLACK);
      }
      const char* message;
      if (etat == 3) message = tr("Match nul");
      else if (deuxJoueurs) message = etat == 1 ? tr("Les croix gagnent !") : (etat == 2 ? tr("Les ronds gagnent !") : (tour == 1 ? tr("Au tour des croix") : tr("Au tour des ronds")));
      else message = etat == 1 ? tr("Gagné !") : (etat == 2 ? tr("Perdu...") : tr("À toi de jouer (tu as les croix)"));
      ecrireCentre(ecran.width() / 2, 550, message, POLICE_GRANDE);
      char s[48];
      snprintf(s, sizeof(s), deuxJoueurs ? tr("Croix %d  -  Ronds %d") : tr("Toi %d  -  Liseuse %d"), score1, score2);
      ecrireCentre(ecran.width() / 2, 595, s, POLICE_TITRE);
      boutonsJeu(640, tr("Rejouer"), tr("Quitter"), curseur == 10 ? 1 : (curseur == 9 ? 2 : 0));
      aideBas(tr("Molette : déplacer  -  Appui : jouer"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_RAFRAICHIR) { complet = true; continue; }
    if (t == T_RETOUR) return;
    if (t == T_HAUT || t == T_BAS) {
      int sens = t == T_BAS ? 1 : 10;                      // +1 ou -1 modulo 11
      for (int k = 0; k < 11; k++) {
        curseur = (curseur + sens) % 11;
        if (curseur >= 9 || (!etat && !g[curseur])) break;
      }
    } else if (t == T_OK) {
      if (curseur == 9) return;
      if (curseur == 10) {                                 // nouvelle partie : l'autre commence
        for (int i = 0; i < 9; i++) g[i] = 0;
        premier = deuxJoueurs ? 3 - premier : 1;
        tour = premier;
        curseur = 4;
        complet = true;
        continue;
      }
      if (etat || g[curseur]) continue;
      g[curseur] = tour;
      if (deuxJoueurs) tour = 3 - tour;
      else if (morpionGagnant(g) == 0) {
        int c = morpionCoupLiseuse(g);
        if (c >= 0) g[c] = 2;
      }
      int fin = morpionGagnant(g);
      if (fin == 1) score1++;
      if (fin == 2) score2++;
      if (!fin) for (int k = 0; k < 9 && g[curseur]; k++) curseur = (curseur + 1) % 9;
    }
  }
}

// ------------------------------------------------------------------ jeu : puissance 4
#define P4_COL 7
#define P4_LIG 6

static int p4Gagnant(uint8_t g[P4_LIG][P4_COL]) {     // 1 ou 2 = gagnant, 3 = grille pleine, 0 = en cours
  static const int DX[4] = {1, 0, 1, 1}, DY[4] = {0, 1, 1, -1};
  for (int l = 0; l < P4_LIG; l++)
    for (int c = 0; c < P4_COL; c++) {
      int v = g[l][c];
      if (!v) continue;
      for (int d = 0; d < 4; d++) {
        int k = 1;
        while (k < 4) {
          int l2 = l + DY[d] * k, c2 = c + DX[d] * k;
          if (l2 < 0 || l2 >= P4_LIG || c2 < 0 || c2 >= P4_COL || g[l2][c2] != v) break;
          k++;
        }
        if (k == 4) return v;
      }
    }
  for (int c = 0; c < P4_COL; c++) if (!g[0][c]) return 0;
  return 3;
}

// Fait tomber un pion dans la colonne. Renvoie la ligne atteinte, ou -1 si la colonne est pleine.
static int p4Poser(uint8_t g[P4_LIG][P4_COL], int col, int qui) {
  for (int l = P4_LIG - 1; l >= 0; l--)
    if (!g[l][col]) { g[l][col] = (uint8_t)qui; return l; }
  return -1;
}

static int p4CoupLiseuse(uint8_t g[P4_LIG][P4_COL]) {
  for (int qui = 2; qui >= 1; qui--) {                 // gagner, sinon empecher l'autre de gagner
    for (int c = 0; c < P4_COL; c++) {
      int l = p4Poser(g, c, qui);
      if (l < 0) continue;
      bool gagne = p4Gagnant(g) == qui;
      g[l][c] = 0;
      if (gagne) return c;
    }
  }
  static const int ORDRE[P4_COL] = {3, 2, 4, 1, 5, 0, 6};   // prefere le centre
  int surs[P4_COL], n = 0, jouables[P4_COL], m = 0;
  for (int i = 0; i < P4_COL; i++) {
    int c = ORDRE[i];
    int l = p4Poser(g, c, 2);
    if (l < 0) continue;
    jouables[m++] = c;
    bool danger = false;                                // ce coup offre-t-il la victoire a l'adversaire ?
    for (int c2 = 0; c2 < P4_COL && !danger; c2++) {
      int l2 = p4Poser(g, c2, 1);
      if (l2 < 0) continue;
      danger = p4Gagnant(g) == 1;
      g[l2][c2] = 0;
    }
    g[l][c] = 0;
    if (!danger) surs[n++] = c;
  }
  if (n > 0) return surs[random(min(n, 3))];            // un des meilleurs coups surs, avec un peu de hasard
  return m > 0 ? jouables[0] : -1;
}

static void jeuPuissance4(bool deuxJoueurs) {
  uint8_t g[P4_LIG][P4_COL];
  memset(g, 0, sizeof(g));
  int curseur = 3;              // 0..6 = colonnes, 7 = Quitter, 8 = Rejouer
  int tour = 1, premier = 1;    // 1 = pions noirs, 2 = pions blancs
  int score1 = 0, score2 = 0;
  bool complet = true;
  for (;;) {
    int etat = p4Gagnant(g);
    if (etat && curseur < 7) curseur = 8;
    afficher([&]() {
      enTete(deuxJoueurs ? tr("Puissance 4 à deux") : tr("Puissance 4"));
      const int C = 62, X0 = (ecran.width() - P4_COL * C) / 2, Y0 = 150;
      if (curseur < 7) {                                // fleche au-dessus de la colonne choisie
        int cx = X0 + curseur * C + C / 2;
        ecran.fillTriangle(cx - 18, Y0 - 44, cx + 18, Y0 - 44, cx, Y0 - 14, GxEPD_BLACK);
      }
      for (int k = 0; k < 3; k++) ecran.drawRoundRect(X0 - 6 + k, Y0 - 6 + k, P4_COL * C + 12 - 2 * k, P4_LIG * C + 12 - 2 * k, 14, GxEPD_BLACK);
      for (int l = 0; l < P4_LIG; l++)
        for (int c = 0; c < P4_COL; c++) {
          int cx = X0 + c * C + C / 2, cy = Y0 + l * C + C / 2;
          if (g[l][c] == 1) ecran.fillCircle(cx, cy, 25, GxEPD_BLACK);
          else if (g[l][c] == 2) { ecran.fillCircle(cx, cy, 25, GxEPD_BLACK); ecran.fillCircle(cx, cy, 19, GxEPD_WHITE); ecran.fillCircle(cx, cy, 6, GxEPD_BLACK); }
          else ecran.fillCircle(cx, cy, 4, GxEPD_BLACK);
        }
      const char* message;
      if (etat == 3) message = tr("Match nul");
      else if (deuxJoueurs) message = etat == 1 ? tr("Les noirs gagnent !") : (etat == 2 ? tr("Les blancs gagnent !") : (tour == 1 ? tr("Au tour des noirs") : tr("Au tour des blancs")));
      else message = etat == 1 ? tr("Gagné !") : (etat == 2 ? tr("Perdu...") : tr("À toi (pions noirs)"));
      ecrireCentre(ecran.width() / 2, 580, message, POLICE_GRANDE);
      char s[48];
      snprintf(s, sizeof(s), deuxJoueurs ? tr("Noirs %d  -  Blancs %d") : tr("Toi %d  -  Liseuse %d"), score1, score2);
      ecrireCentre(ecran.width() / 2, 620, s, POLICE_TITRE);
      boutonsJeu(660, tr("Rejouer"), tr("Quitter"), curseur == 8 ? 1 : (curseur == 7 ? 2 : 0));
      aideBas(tr("Molette : choisir la colonne  -  Appui : lâcher le pion"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_RAFRAICHIR) { complet = true; continue; }
    if (t == T_RETOUR) return;
    if (t == T_HAUT || t == T_BAS) {
      int sens = t == T_BAS ? 1 : 8;                       // +1 ou -1 modulo 9
      for (int k = 0; k < 9; k++) {
        curseur = (curseur + sens) % 9;
        if (curseur >= 7 || (!etat && !g[0][curseur])) break;
      }
    } else if (t == T_OK) {
      if (curseur == 7) return;
      if (curseur == 8) {
        memset(g, 0, sizeof(g));
        premier = deuxJoueurs ? 3 - premier : 1;
        tour = premier;
        curseur = 3;
        complet = true;
        continue;
      }
      if (etat || p4Poser(g, curseur, tour) < 0) continue;
      if (deuxJoueurs) tour = 3 - tour;
      else if (p4Gagnant(g) == 0) {
        int c = p4CoupLiseuse(g);
        if (c >= 0) p4Poser(g, c, 2);
      }
      int fin = p4Gagnant(g);
      if (fin == 1) score1++;
      if (fin == 2) score2++;
      if (!fin) for (int k = 0; k < P4_COL && g[0][curseur]; k++) curseur = (curseur + 1) % P4_COL;
    }
  }
}

// ------------------------------------------------------------------ jeu : memory (paires)
static void dessinSymbole(int id, int cx, int cy) {
  switch (id) {
    case 0: ecran.fillCircle(cx, cy, 28, GxEPD_BLACK); break;
    case 1: ecran.fillCircle(cx, cy, 28, GxEPD_BLACK); ecran.fillCircle(cx, cy, 18, GxEPD_WHITE); break;
    case 2: ecran.fillRect(cx - 25, cy - 25, 50, 50, GxEPD_BLACK); break;
    case 3: ecran.fillTriangle(cx, cy - 30, cx - 30, cy + 24, cx + 30, cy + 24, GxEPD_BLACK); break;
    case 4: croixEpaisse(cx, cy, 26, 4); break;
    case 5: ecran.fillTriangle(cx, cy - 32, cx - 24, cy, cx + 24, cy, GxEPD_BLACK); ecran.fillTriangle(cx, cy + 32, cx - 24, cy, cx + 24, cy, GxEPD_BLACK); break;
    case 6: for (int k = -1; k <= 1; k++) ecran.fillRect(cx - 28, cy + k * 20 - 5, 56, 10, GxEPD_BLACK); break;
    default: for (int k = 0; k < 4; k++) ecran.fillCircle(cx + (k % 2 ? 16 : -16), cy + (k / 2 ? 16 : -16), 11, GxEPD_BLACK); break;
  }
}

static void jeuMemory() {
  uint8_t cartes[16], vue[16];        // vue : 0 = cachee, 1 = retournee, 2 = paire trouvee
  int premiere = -1, seconde = -1, coups = 0;
  int curseur = 0;                    // 0..15 = cartes, 16 = Quitter, 17 = Rejouer
  auto melanger = [&]() {
    for (int i = 0; i < 16; i++) { cartes[i] = (uint8_t)(i / 2); vue[i] = 0; }
    for (int i = 15; i > 0; i--) { int j = (int)random(i + 1); std::swap(cartes[i], cartes[j]); }
    premiere = seconde = -1;
    coups = 0;
    curseur = 0;
  };
  melanger();
  bool complet = true;
  for (;;) {
    bool fini = true;
    for (int i = 0; i < 16; i++) if (vue[i] != 2) fini = false;
    if (fini && curseur < 16) curseur = 17;
    afficher([&]() {
      enTete(tr("Memory"));
      const int C = 108, X0 = (ecran.width() - 4 * C) / 2, Y0 = 100;
      for (int i = 0; i < 16; i++) {
        int x = X0 + (i % 4) * C + 6, y = Y0 + (i / 4) * C + 6, L = C - 12;
        int cx = x + L / 2, cy = y + L / 2;
        if (vue[i] == 0) {
          ecran.fillRoundRect(x, y, L, L, 14, GxEPD_BLACK);
          ecrireCentre(cx, cy + 12, "?", POLICE_GRANDE, GxEPD_WHITE);
        } else {
          for (int k = 0; k < 2; k++) ecran.drawRoundRect(x + k, y + k, L - 2 * k, L - 2 * k, 14, GxEPD_BLACK);
          dessinSymbole(cartes[i], cx, cy);
        }
        if (i == curseur) {                             // cadre epais autour de la carte choisie
          for (int k = 1; k <= 5; k++) ecran.drawRoundRect(x - k, y - k, L + 2 * k, L + 2 * k, 14 + k, GxEPD_BLACK);
          if (vue[i] == 0) for (int k = 4; k < 8; k++) ecran.drawRoundRect(x + k, y + k, L - 2 * k, L - 2 * k, 10, GxEPD_WHITE);
        }
      }
      char s[48];
      if (fini) snprintf(s, sizeof(s), tr("Bravo ! Fini en %d coups"), coups);
      else snprintf(s, sizeof(s), tr("Coups : %d"), coups);
      ecrireCentre(ecran.width() / 2, 580, s, POLICE_GRANDE);
      boutonsJeu(630, tr("Rejouer"), tr("Quitter"), curseur == 17 ? 1 : (curseur == 16 ? 2 : 0));
      aideBas(tr("Molette : déplacer  -  Appui : retourner une carte"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_RAFRAICHIR) { complet = true; continue; }
    if (t == T_RETOUR) return;
    if (seconde >= 0) {                                 // deux cartes differentes etaient montrees : on les cache
      vue[premiere] = vue[seconde] = 0;
      premiere = seconde = -1;
    }
    if (t == T_HAUT || t == T_BAS) {
      int sens = t == T_BAS ? 1 : 17;                      // +1 ou -1 modulo 18
      for (int k = 0; k < 18; k++) {
        curseur = (curseur + sens) % 18;
        if (curseur >= 16 || vue[curseur] != 2) break;
      }
    } else if (t == T_OK) {
      if (curseur == 16) return;
      if (curseur == 17) { melanger(); complet = true; continue; }
      if (vue[curseur] != 0) continue;
      vue[curseur] = 1;
      if (premiere < 0) premiere = curseur;
      else {
        coups++;
        if (cartes[premiere] == cartes[curseur]) { vue[premiere] = vue[curseur] = 2; premiere = -1; }
        else seconde = curseur;                         // restent visibles jusqu'au prochain appui
      }
    }
  }
}

// ------------------------------------------------------------------ jeu : pierre, feuille, ciseaux
static void dessinMain(int id, int cx, int cy) {        // 0 = pierre, 1 = feuille, 2 = ciseaux
  if (id == 0) {
    ecran.fillRoundRect(cx - 40, cy - 30, 80, 62, 28, GxEPD_BLACK);
  } else if (id == 1) {
    for (int k = 0; k < 3; k++) ecran.drawRect(cx - 30 + k, cy - 40 + k, 60 - 2 * k, 80 - 2 * k, GxEPD_BLACK);
    for (int k = 0; k < 4; k++) ecran.fillRect(cx - 18, cy - 22 + k * 15, 36, 3, GxEPD_BLACK);
  } else {
    for (int s = -1; s <= 1; s += 2) {
      ecran.fillCircle(cx + s * 20, cy + 28, 15, GxEPD_BLACK);
      ecran.fillCircle(cx + s * 20, cy + 28, 9, GxEPD_WHITE);
      for (int k = -2; k <= 2; k++) ecran.drawLine(cx + s * 12 + k, cy + 16, cx - s * 16 + k, cy - 40, GxEPD_BLACK);
    }
  }
}

static void jeuPierreFeuilleCiseaux() {
  static const char* const NOMS[3] = {"Pierre", "Feuille", "Ciseaux"};
  int curseur = 0;                    // 0..2 = choix, 3 = Quitter
  int moi = -1, elle = -1, score1 = 0, score2 = 0;
  bool complet = true;
  for (;;) {
    afficher([&]() {
      enTete(tr("Pierre, feuille, ciseaux"));
      ecrireCentre(ecran.width() / 2, 122, tr("Choisis :"), POLICE_TITRE);
      for (int i = 0; i < 3; i++) {
        int x = 22 + i * 148, y = 145;
        int ep = (i == curseur) ? 7 : 2;
        for (int k = 0; k < ep; k++) ecran.drawRoundRect(x + k, y + k, 140 - 2 * k, 170 - 2 * k, 20 - k, GxEPD_BLACK);
        dessinMain(i, x + 70, y + 70);
        ecrireCentre(x + 70, y + 150, NOMS[i], POLICE_ICONE);
      }
      if (moi >= 0) {
        ecran.drawFastHLine(MARGE_X, 345, ecran.width() - 2 * MARGE_X, GxEPD_BLACK);
        ecrireCentre(130, 385, tr("Toi"), POLICE_TITRE);
        ecrireCentre(350, 385, tr("La liseuse"), POLICE_TITRE);
        dessinMain(moi, 130, 455);
        dessinMain(elle, 350, 455);
        ecrireCentre(240, 465, tr("contre"), POLICE_ICONE);
        int r = (moi - elle + 3) % 3;                   // 0 = egalite, 1 = gagne, 2 = perdu
        ecrireCentre(ecran.width() / 2, 570, r == 0 ? tr("Égalité") : (r == 1 ? tr("Gagné !") : tr("Perdu...")), POLICE_GRANDE);
      }
      char s[48];
      snprintf(s, sizeof(s), tr("Toi %d  -  Liseuse %d"), score1, score2);
      ecrireCentre(ecran.width() / 2, 620, s, POLICE_TITRE);
      int x = 150;
      if (curseur == 3) { ecran.fillRoundRect(x, 660, 180, 54, 12, GxEPD_BLACK); ecrireCentre(x + 90, 695, tr("Quitter"), POLICE_TITRE, GxEPD_WHITE); }
      else { for (int k = 0; k < 2; k++) ecran.drawRoundRect(x + k, 660 + k, 180 - 2 * k, 54 - 2 * k, 12, GxEPD_BLACK); ecrireCentre(x + 90, 695, tr("Quitter"), POLICE_TITRE); }
      aideBas(tr("Molette : choisir  -  Appui : jouer"));
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_RAFRAICHIR) complet = true;
    else if (t == T_RETOUR) return;
    else if (t == T_HAUT) curseur = (curseur + 3) % 4;
    else if (t == T_BAS) curseur = (curseur + 1) % 4;
    else if (t == T_OK) {
      if (curseur == 3) return;
      moi = curseur;
      elle = (int)random(3);
      int r = (moi - elle + 3) % 3;
      if (r == 1) score1++;
      if (r == 2) score2++;
    }
  }
}

// ------------------------------------------------------------------ jeu : pendu
static void jeuPendu() {
  static const char* const MOTS[] = {
    "LISEUSE", "BIBLIOTHEQUE", "CHAPITRE", "ROMAN", "PERSONNAGE", "AVENTURE", "MYSTERE", "ENIGME", "VOYAGE",
    "MONTAGNE", "OCEAN", "TEMPETE", "ORDINATEUR", "CLAVIER", "MUSIQUE", "GUITARE", "PLANETE", "GALAXIE",
    "FUSEE", "ROBOT", "CHOCOLAT", "FROMAGE", "BAGUETTE", "PAPILLON", "ELEPHANT", "CROCODILE", "GIRAFE",
    "HORLOGE", "LUMIERE", "FENETRE", "JARDIN", "FORET", "RIVIERE", "CHATEAU", "DRAGON", "PIRATE", "TRESOR",
    "MAGICIEN", "SCIENCE", "HISTOIRE", "ECRIVAIN", "POEME", "THEATRE", "PEINTURE", "VACANCES", "SOLEIL",
    "NUAGE", "ORAGE", "HIVER", "PRINTEMPS", "EVOLUTION", "NATURE", "ESPECE", "SAVANT", "LABYRINTHE"};
  static const char* const MOTS_EN[] = {
    "READER", "LIBRARY", "CHAPTER", "NOVEL", "CHARACTER", "ADVENTURE", "MYSTERY", "PUZZLE", "JOURNEY",
    "MOUNTAIN", "OCEAN", "STORM", "COMPUTER", "KEYBOARD", "MUSIC", "GUITAR", "PLANET", "GALAXY",
    "ROCKET", "ROBOT", "CHOCOLATE", "CHEESE", "BREAD", "BUTTERFLY", "ELEPHANT", "CROCODILE", "GIRAFFE",
    "CLOCK", "LIGHT", "WINDOW", "GARDEN", "FOREST", "RIVER", "CASTLE", "DRAGON", "PIRATE", "TREASURE",
    "WIZARD", "SCIENCE", "HISTORY", "WRITER", "POEM", "THEATER", "PAINTING", "HOLIDAY", "SUNSHINE",
    "CLOUD", "THUNDER", "WINTER", "SPRING", "EVOLUTION", "NATURE", "SPECIES", "SCIENTIST", "LABYRINTH"};
  const char* const* liste = SELON_LANGUE(MOTS, MOTS_EN);
  const int NB_MOTS = langue == LANGUE_EN ? (int)(sizeof(MOTS_EN) / sizeof(MOTS_EN[0])) : (int)(sizeof(MOTS) / sizeof(MOTS[0]));
  std::string mot = liste[random(NB_MOTS)];
  uint32_t essais = 0;          // un bit par lettre deja proposee
  int erreurs = 0;
  int curseur = 0;              // 0..25 = lettres, 26 = Quitter, 27 = Rejouer
  bool complet = true;
  for (;;) {
    bool trouve = true;
    for (char c : mot) if (!(essais & (1u << (c - 'A')))) trouve = false;
    bool perdu = erreurs >= 7;
    bool fini = trouve || perdu;
    if (fini && curseur < 26) curseur = 27;
    afficher([&]() {
      enTete(tr("Pendu"));
      // potence
      ecran.fillRect(40, 320, 150, 6, GxEPD_BLACK);
      ecran.fillRect(70, 110, 6, 210, GxEPD_BLACK);
      ecran.fillRect(70, 110, 100, 6, GxEPD_BLACK);
      ecran.fillRect(164, 110, 4, 30, GxEPD_BLACK);
      const int px = 166;
      if (erreurs >= 1) { ecran.fillCircle(px, 160, 22, GxEPD_BLACK); ecran.fillCircle(px, 160, 18, GxEPD_WHITE); }
      if (erreurs >= 2) ecran.fillRect(px - 2, 182, 5, 70, GxEPD_BLACK);
      if (erreurs >= 3) traitEpais(px, 195, px - 32, 228);
      if (erreurs >= 4) traitEpais(px, 195, px + 32, 228);
      if (erreurs >= 5) traitEpais(px, 250, px - 28, 296);
      if (erreurs >= 6) traitEpais(px, 250, px + 28, 296);
      if (erreurs >= 7) { traitEpais(px - 10, 154, px - 4, 160); traitEpais(px - 4, 154, px - 10, 160); traitEpais(px + 4, 154, px + 10, 160); traitEpais(px + 10, 154, px + 4, 160); }
      char b[48];
      snprintf(b, sizeof(b), tr("Erreurs : %d / 7"), erreurs);
      ecrire(250, 170, b, POLICE_TITRE);
      if (trouve) ecrire(250, 230, tr("Gagné !"), POLICE_GRANDE);
      if (perdu) ecrire(250, 230, tr("Perdu..."), POLICE_GRANDE);
      // le mot
      int pas = min(40, (ecran.width() - 2 * MARGE_X) / (int)mot.size());
      int x0 = (ecran.width() - pas * (int)mot.size()) / 2;
      for (int i = 0; i < (int)mot.size(); i++) {
        int cx = x0 + i * pas + pas / 2;
        bool vue = (essais & (1u << (mot[i] - 'A'))) || perdu;
        if (vue) { char s[2] = {mot[i], 0}; ecrireCentre(cx, 400, s, POLICE_GRANDE); }
        ecran.fillRect(cx - pas / 2 + 4, 410, pas - 8, 3, GxEPD_BLACK);
      }
      // l'alphabet
      for (int i = 0; i < 26; i++) {
        int cx = 40 + (i % 7) * 66 + 2, cy = 480 + (i / 7) * 56;
        bool essayee = essais & (1u << i);
        char s[2] = {(char)('A' + i), 0};
        if (i == curseur) {
          ecran.fillRoundRect(cx - 26, cy - 34, 52, 46, 8, GxEPD_BLACK);
          ecrireCentre(cx, cy, s, POLICE_GRANDE, GxEPD_WHITE);
        } else if (!essayee) {
          ecrireCentre(cx, cy, s, POLICE_GRANDE);
        } else {
          ecran.fillRect(cx - 8, cy - 12, 16, 3, GxEPD_BLACK);       // lettre deja jouee
        }
      }
      for (int bt = 0; bt < 2; bt++) {
        int id = bt == 0 ? 27 : 26;
        int x = bt == 0 ? 45 : 255;
        if (curseur == id) {
          ecran.fillRoundRect(x, 700, 180, 54, 12, GxEPD_BLACK);
          ecrireCentre(x + 90, 735, bt == 0 ? tr("Nouveau mot") : tr("Quitter"), POLICE_TITRE, GxEPD_WHITE);
        } else {
          for (int k = 0; k < 2; k++) ecran.drawRoundRect(x + k, 700 + k, 180 - 2 * k, 54 - 2 * k, 12, GxEPD_BLACK);
          ecrireCentre(x + 90, 735, bt == 0 ? tr("Nouveau mot") : tr("Quitter"), POLICE_TITRE);
        }
      }
    }, complet);
    complet = false;
    Touche t = attendreTouche();
    if (t == T_RAFRAICHIR) { complet = true; continue; }
    if (t == T_RETOUR) return;
    if (t == T_HAUT || t == T_BAS) {
      int sens = t == T_BAS ? 1 : 27;                      // +1 ou -1 modulo 28
      for (int k = 0; k < 28; k++) {
        curseur = (curseur + sens) % 28;
        if (curseur >= 26 || (!fini && !(essais & (1u << curseur)))) break;
      }
    } else if (t == T_OK) {
      if (curseur == 26) return;
      if (curseur == 27) { mot = liste[random(NB_MOTS)]; essais = 0; erreurs = 0; curseur = 0; complet = true; continue; }
      if (fini || (essais & (1u << curseur))) continue;
      essais |= 1u << curseur;
      if (mot.find((char)('A' + curseur)) == std::string::npos) erreurs++;
      for (int k = 0; k < 26 && (essais & (1u << curseur)); k++) curseur = (curseur + 1) % 26;
    }
  }
}

static void appJeux() {
  int choix = 1;
  for (;;) {
    std::vector<Entree> e = {{tr("Morpion"), tr("contre la liseuse")}, {tr("Morpion"), tr("à deux")},
                             {tr("Puissance 4"), tr("contre la liseuse")}, {tr("Puissance 4"), tr("à deux")},
                             {tr("Memory"), tr("retrouve les paires")}, {tr("Pierre, feuille, ciseaux"), ""},
                             {tr("Pendu"), tr("devine le mot")}};
    int c = choisir(tr("Jeux"), e, choix);
    if (c < 0) return;
    switch (c) {
      case 0: jeuMorpion(false); break;
      case 1: jeuMorpion(true); break;
      case 2: jeuPuissance4(false); break;
      case 3: jeuPuissance4(true); break;
      case 4: jeuMemory(); break;
      case 5: jeuPierreFeuilleCiseaux(); break;
      default: jeuPendu(); break;
    }
  }
}
