#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Transforme un livre .epub (sans DRM) ou .txt en fichier .txt propre pour la liseuse 2LEP.

Utilisation :   python convertir_livre.py "Mon livre.epub"
Resultat    :   "Mon_livre.txt" dans le meme dossier, a copier dans le dossier "livres" de la carte SD.
"""
import html
import posixpath
import re
import sys
import unicodedata
import zipfile
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote
from xml.etree import ElementTree as ET

BLOCS = {"p", "div", "h1", "h2", "h3", "h4", "h5", "h6", "li", "tr", "blockquote", "section", "article", "title"}
IGNORES = {"script", "style", "head"}


class ExtraireTexte(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.morceaux = []
        self.ignore = 0

    def handle_starttag(self, tag, attrs):
        if tag in IGNORES:
            self.ignore += 1
        elif tag == "br":
            self.morceaux.append("\n")
        elif tag in BLOCS:
            self.morceaux.append("\n\n")

    def handle_endtag(self, tag):
        if tag in IGNORES:
            self.ignore = max(0, self.ignore - 1)
        elif tag in BLOCS:
            self.morceaux.append("\n\n")

    def handle_data(self, data):
        if not self.ignore:
            self.morceaux.append(re.sub(r"\s+", " ", data))


def sans_espace_de_noms(tag):
    return tag.rsplit("}", 1)[-1]


def lire_epub(chemin: Path) -> str:
    with zipfile.ZipFile(chemin) as z:
        noms = set(z.namelist())
        if "META-INF/encryption.xml" in noms and "META-INF/rights.xml" in noms:
            raise SystemExit("Ce livre est protege (DRM) : il ne peut pas etre converti.")
        conteneur = ET.fromstring(z.read("META-INF/container.xml"))
        opf = next(e.get("full-path") for e in conteneur.iter() if sans_espace_de_noms(e.tag) == "rootfile")
        racine = ET.fromstring(z.read(opf))
        base = posixpath.dirname(opf)
        fichiers = {}
        ordre = []
        for e in racine.iter():
            nom = sans_espace_de_noms(e.tag)
            if nom == "item":
                fichiers[e.get("id")] = e.get("href")
            elif nom == "itemref":
                ordre.append(e.get("idref"))
        textes = []
        for ident in ordre:
            href = fichiers.get(ident)
            if not href:
                continue
            nom = posixpath.normpath(posixpath.join(base, unquote(href.split("#")[0])))
            if nom not in noms:
                continue
            analyseur = ExtraireTexte()
            analyseur.feed(z.read(nom).decode("utf-8", errors="ignore"))
            textes.append("".join(analyseur.morceaux))
        return "\n\n".join(textes)


def lire_txt(chemin: Path) -> str:
    brut = chemin.read_bytes()
    for encodage in ("utf-8-sig", "cp1252"):
        try:
            return brut.decode(encodage)
        except UnicodeDecodeError:
            pass
    return brut.decode("latin-1")


REMPLACEMENTS = {   # code Unicode -> equivalent simple
    0x2019: "'", 0x2018: "'", 0x201C: '"', 0x201D: '"', 0x201E: '"',
    0x2013: "-", 0x2014: "-", 0x2015: "-", 0x2212: "-", 0x2026: "...",
    0x0153: "oe", 0x0152: "OE", 0x00A0: " ", 0x202F: " ", 0x2009: " ",
    0x200B: "", 0xFEFF: "", 0x00AD: "", 0x20AC: "EUR", 0x2022: chr(0xB7),
}


def nettoyer(texte: str) -> str:
    texte = html.unescape(texte)
    texte = unicodedata.normalize("NFC", texte)
    for code, simple in REMPLACEMENTS.items():
        texte = texte.replace(chr(code), simple)
    # la liseuse n'affiche que les caracteres latins (accents francais compris)
    texte = "".join(c if (ord(c) < 256 or c == "\n") else "?" for c in texte)
    texte = texte.replace("\r\n", "\n").replace("\r", "\n")
    lignes = [re.sub(r"[ \t]+", " ", l).strip() for l in texte.split("\n")]
    texte = "\n".join(lignes)
    texte = re.sub(r"\n{3,}", "\n\n", texte)
    return texte.strip() + "\n"


def nom_simple(nom: str) -> str:
    nom = unicodedata.normalize("NFD", nom)
    nom = "".join(c for c in nom if not unicodedata.combining(c))
    nom = re.sub(r"[^A-Za-z0-9 _-]", "", nom).strip()
    return re.sub(r"\s+", "_", nom)[:60] or "livre"


def convertir(source: Path) -> Path:
    if source.suffix.lower() == ".epub":
        texte = lire_epub(source)
    elif source.suffix.lower() == ".txt":
        texte = lire_txt(source)
    else:
        raise SystemExit("Format non pris en charge : utilise un fichier .epub ou .txt")
    texte = nettoyer(texte)
    sortie = source.with_name(nom_simple(source.stem) + ".txt")
    if sortie.resolve() == source.resolve():
        sortie = source.with_name(nom_simple(source.stem) + "_2lep.txt")
    sortie.write_text(texte, encoding="utf-8", newline="\n")
    return sortie


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        input("Appuie sur Entree pour fermer.")
        sys.exit(1)
    for arg in sys.argv[1:]:
        s = Path(arg)
        if not s.exists():
            print("Fichier introuvable :", s)
            continue
        r = convertir(s)
        print(f"OK : {r}  ({r.stat().st_size // 1024} Ko)")
        print("Copie ce fichier dans le dossier \"livres\" de la carte SD.")
    if sys.platform == "win32":
        input("Appuie sur Entree pour fermer.")
