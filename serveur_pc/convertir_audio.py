#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Transforme un fichier audio (mp3, m4a, ogg, flac, wav...) en WAV lisible par la liseuse 2LEP
(16 kHz, mono, 16 bits : leger et adapte au petit haut-parleur).

Utilisation :   venv/bin/python convertir_audio.py "Mon morceau.mp3"
Resultat    :   "Mon_morceau.wav" dans le meme dossier, a copier dans le dossier "musique" de la carte SD.
"""
import re
import sys
import unicodedata
import wave
from pathlib import Path

FREQ = 16000


def nom_simple(nom: str) -> str:
    nom = unicodedata.normalize("NFD", nom)
    nom = "".join(c for c in nom if not unicodedata.combining(c))
    nom = re.sub(r"[^A-Za-z0-9 _-]", "", nom).strip()
    return re.sub(r"\s+", "_", nom)[:60] or "audio"


def convertir(source: Path) -> Path:
    import av
    sortie = source.with_name(nom_simple(source.stem) + ".wav")
    if sortie.resolve() == source.resolve():
        sortie = source.with_name(nom_simple(source.stem) + "_2lep.wav")
    pcm = bytearray()
    with av.open(str(source)) as conteneur:
        convertisseur = av.AudioResampler(format="s16", layout="mono", rate=FREQ)
        for trame in conteneur.decode(audio=0):
            for t in convertisseur.resample(trame):
                pcm += t.to_ndarray().tobytes()
        try:
            for t in convertisseur.resample(None):
                pcm += t.to_ndarray().tobytes()
        except Exception:
            pass
    with wave.open(str(sortie), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(FREQ)
        w.writeframes(bytes(pcm[: len(pcm) & ~1]))
    return sortie


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    for arg in sys.argv[1:]:
        s = Path(arg)
        if not s.exists():
            print("Fichier introuvable :", s)
            continue
        try:
            r = convertir(s)
        except ImportError:
            print("Le composant 'av' manque : lance ce script avec le Python du dossier venv (voir le guide).")
            sys.exit(1)
        duree = r.stat().st_size / 2 / FREQ
        print(f"OK : {r}  ({duree / 60:.1f} min, {r.stat().st_size / 1048576:.1f} Mo)")
        print("Copie ce fichier dans le dossier \"musique\" de la carte SD.")
