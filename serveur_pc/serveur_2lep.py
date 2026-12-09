#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Serveur 2LEP - a lancer sur ton PC (meme Wi-Fi que la liseuse).

Ce qu'il fait a chaque question :
  1. recoit le son du micro de la liseuse + le passage du livre affiche
  2. transforme la voix en texte            (Whisper, sur ton PC, gratuit)
  3. demande la reponse a l'IA              (gratuite sur ton PC avec Ollama, ou Claude avec une cle API)
  4. renvoie le texte + la reponse parlee   (voix francaise)
"""
import asyncio
import json
import os
import platform
import re
import socket
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote
from urllib.request import Request, urlopen

# ----------------------------------------------------------------- reglages
PORT = 8000
MOTEUR_IA = "ollama"                 # "ollama" = IA gratuite qui tourne sur ton PC
                                     # "claude" = IA en ligne, payante, necessite cle_api.txt
MODELE_OLLAMA = "gemma3:4b"          # modele telecharge avec : ollama pull gemma3:4b
ADRESSE_OLLAMA = "http://127.0.0.1:11434"
MODELE_IA = "claude-haiku-5-5"       # utilise seulement si MOTEUR_IA = "claude"
MODELE_VOIX_TEXTE = "small"          # "base" = plus rapide, "medium" = plus precis (plus lent)
VOIX = "fr-FR-DeniseNeural"          # voix d'homme : "fr-FR-HenriNeural"
VOIX_EN = "en-US-AriaNeural"         # voix anglaise (liseuse reglee en English) ; homme : "en-US-GuyNeural"
REPONSE_PARLEE = True                # False = la reponse est seulement affichee
MOTS_MAX = 120                       # longueur visee des reponses

# Sur un Raspberry Pi (petite machine), on prend automatiquement des modeles plus legers.
RASPBERRY = sys.platform == "linux" and platform.machine() in ("aarch64", "armv7l", "armv8l")
if RASPBERRY:
    MODELE_OLLAMA = "gemma3:1b"
    MODELE_VOIX_TEXTE = "base"
    MOTS_MAX = 60

CONSIGNES = f"""Tu es l'assistant de lecture integre a une liseuse a encre electronique.
L'utilisateur lit un livre et te pose des questions a voix haute.
- Reponds en francais, en texte simple : pas de markdown, pas de listes, pas de titres, pas d'emojis.
- Sois clair et court : {MOTS_MAX} mots maximum, sauf si on te demande explicitement plus de details.
  Ta reponse est affichee sur un petit ecran et lue a voix haute.
- Le passage actuellement affiche t'est fourni : appuie-toi dessus (sens d'un mot ou d'une phrase,
  personnage, contexte historique, resume de ce qui vient d'etre lu...).
- Ne revele jamais la suite de l'histoire, sauf si l'utilisateur le demande clairement.
- La question vient d'une dictee vocale et peut contenir des erreurs : devine l'intention.
- Si la question n'a aucun rapport avec le livre, reponds-y quand meme normalement."""

CONSIGNES_EN = f"""You are the reading assistant built into an e-ink e-reader.
The user is reading a book and asks you questions out loud.
- Answer in English, in plain text: no markdown, no lists, no headings, no emojis.
- Be clear and short: {MOTS_MAX} words maximum, unless you are explicitly asked for more detail.
  Your answer is shown on a small screen and read aloud.
- The passage currently on screen is provided: rely on it (meaning of a word or sentence,
  character, historical context, summary of what was just read...).
- Never reveal what happens next in the story unless the user clearly asks.
- The question comes from voice dictation and may contain errors: guess the intent.
- If the question has nothing to do with the book, answer it normally anyway."""


def langue_de(entetes) -> str:
    """Langue choisie sur la liseuse (en-tete X-Langue), francais par defaut."""
    return "en" if entetes.get("X-Langue", "fr").strip().lower().startswith("en") else "fr"


def langue_du_texte(texte: str) -> str:
    """Devine si un passage de livre est en anglais ou en francais (pour choisir la voix de lecture)."""
    mots = re.findall(r"[a-zA-Z\u00C0-\u00FF']+", texte.lower())
    en = sum(m in ("the", "and", "of", "to", "is", "was", "he", "she", "it", "that", "with", "you") for m in mots)
    fr = sum(m in ("le", "la", "les", "et", "des", "du", "un", "une", "est", "que", "il", "elle", "dans") for m in mots)
    return "en" if en > fr else "fr"

DOSSIER = Path(__file__).resolve().parent
# Le modele de reconnaissance vocale (environ 500 Mo) est range a cote de ce script,
# dans le sous-dossier "modeles" : il suit donc le disque ou tu places le dossier du serveur.
os.environ.setdefault("HF_HOME", str(DOSSIER / "modeles"))
FREQ = 16000


def journal(*a):
    print(time.strftime("[%H:%M:%S]"), *a, flush=True)


# ----------------------------------------------------------------- cle API
def lire_cle():
    cle = os.environ.get("ANTHROPIC_API_KEY", "").strip()
    fichier = DOSSIER / "cle_api.txt"
    if not cle and fichier.exists():
        cle = fichier.read_text(encoding="utf-8", errors="ignore").strip()
    return cle


# ----------------------------------------------------------------- voix -> texte
_whisper = None
_verrou_whisper = threading.Lock()


def transcrire(pcm: bytes, langue: str = "fr") -> str:
    """pcm : son 16 kHz, mono, 16 bits."""
    global _whisper
    import numpy as np
    son = np.frombuffer(pcm[: len(pcm) & ~1], dtype="<i2").astype("float32") / 32768.0
    if son.size == 0:
        return ""
    son = son - float(son.mean())                    # enleve le decalage du micro
    pic = float(abs(son).max())
    if pic > 0.005:
        son = son * min(0.9 / pic, 30.0)             # remonte le volume si le micro est faible
    with _verrou_whisper:
        if _whisper is None:
            from faster_whisper import WhisperModel
            journal("Chargement du modele de reconnaissance vocale (plus long la 1re fois)...")
            _whisper = WhisperModel(MODELE_VOIX_TEXTE, device="cpu", compute_type="int8")
        segments, _ = _whisper.transcribe(son, language=langue, beam_size=5)
        return " ".join(s.text.strip() for s in segments).strip()


# ----------------------------------------------------------------- IA
_client = None
_historique = []          # [(question, reponse), ...] pour les questions de suite
_livre_historique = None
_dernier_echange = 0.0


def appeler_ollama(messages, consignes) -> str:
    corps = json.dumps({
        "model": MODELE_OLLAMA,
        "stream": False,
        "messages": [{"role": "system", "content": consignes}] + messages,
        "options": {"num_predict": 500},
    }).encode("utf-8")
    requete = Request(ADRESSE_OLLAMA + "/api/chat", data=corps, headers={"Content-Type": "application/json"})
    try:
        with urlopen(requete, timeout=120) as r:
            donnees = json.loads(r.read().decode("utf-8"))
    except Exception as e:
        raise RuntimeError(f"Ollama ne repond pas ({e}). Verifie qu'il est lance et que le modele "
                           f"{MODELE_OLLAMA} est telecharge (ollama pull {MODELE_OLLAMA}).")
    texte = donnees.get("message", {}).get("content", "")
    texte = re.sub(r"<think>.*?</think>", "", texte, flags=re.S)      # retire le raisonnement interne
    if "ACTION:" not in texte:
        texte = re.sub(r"[*_#`]+", "", texte)                         # retire la mise en forme markdown
    return texte.strip()


def appeler_claude(messages, consignes) -> str:
    global _client
    import anthropic
    if _client is None:
        _client = anthropic.Anthropic(api_key=lire_cle())
    rep = _client.messages.create(model=MODELE_IA, max_tokens=700, system=consignes, messages=messages)
    return "".join(b.text for b in rep.content if getattr(b, "type", "") == "text").strip()


def demander_ia(question: str, passage: str, livre: str, extra: str = "", langue: str = "fr") -> str:
    global _historique, _livre_historique, _dernier_echange
    if livre != _livre_historique or time.time() - _dernier_echange > 900:
        _historique = []
    _livre_historique = livre

    messages = []
    for q, r in _historique[-4:]:
        messages.append({"role": "user", "content": q})
        messages.append({"role": "assistant", "content": r})
    en = langue == "en"
    morceaux = []
    if livre:
        morceaux.append(("Current book: " if en else "Livre en cours : ") + livre)
    if passage.strip():
        morceaux.append(("Passage currently on screen:" if en else "Passage actuellement a l'ecran :") + "\n<<<\n" + passage.strip() + "\n>>>")
    morceaux.append(("Question (spoken, transcribed): " if en else "Question (dictee a la voix) : ") + question)
    messages.append({"role": "user", "content": "\n\n".join(morceaux)})

    consignes = (CONSIGNES_EN if en else CONSIGNES) + ("\n\n" + extra if extra else "")     # commandes vocales envoyees par la liseuse
    texte = appeler_claude(messages, consignes) if MOTEUR_IA == "claude" else appeler_ollama(messages, consignes)
    if not texte:
        texte = "I have no answer." if en else "Je n'ai pas de reponse."
    if "ACTION:" in texte:
        return texte                                              # une commande : pas d'historique
    _historique.append((question, texte))
    _dernier_echange = time.time()
    return texte


# ----------------------------------------------------------------- texte -> voix
def mp3_vers_pcm(chemin: str) -> bytes:
    """Decode un MP3 en son brut 16 kHz mono 16 bits (PyAV est installe avec faster-whisper)."""
    import av
    sortie = bytearray()
    with av.open(chemin) as conteneur:
        convertisseur = av.AudioResampler(format="s16", layout="mono", rate=FREQ)
        for trame in conteneur.decode(audio=0):
            for t in convertisseur.resample(trame):
                sortie += t.to_ndarray().tobytes()
        try:
            for t in convertisseur.resample(None):
                sortie += t.to_ndarray().tobytes()
        except Exception:
            pass
    return bytes(sortie[: len(sortie) & ~1])


def synthese(texte: str, langue: str = "fr") -> bytes:
    import edge_tts
    with tempfile.TemporaryDirectory() as d:
        mp3 = os.path.join(d, "voix.mp3")
        asyncio.run(edge_tts.Communicate(texte, VOIX_EN if langue == "en" else VOIX).save(mp3))
        return mp3_vers_pcm(mp3)


_audio_reponse = b""
_fil_audio = None


def preparer_audio(texte: str, langue: str = "fr"):
    """Fabrique la reponse parlee en arriere-plan pendant que la liseuse affiche le texte."""
    global _fil_audio, _audio_reponse
    _audio_reponse = b""
    if not REPONSE_PARLEE or not texte:
        _fil_audio = None
        return

    def travail():
        global _audio_reponse
        try:
            _audio_reponse = synthese(texte, langue)
        except Exception as e:
            journal("Voix indisponible :", e)

    _fil_audio = threading.Thread(target=travail, daemon=True)
    _fil_audio.start()


# ----------------------------------------------------------------- serveur web
class Requete(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def repondre(self, code, corps: bytes, type_="text/plain; charset=utf-8"):
        self.send_response(code)
        self.send_header("Content-Type", type_)
        self.send_header("Content-Length", str(len(corps)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(corps)
        self.close_connection = True

    def do_GET(self):
        if self.path == "/ping":
            self.repondre(200, b"ok")
        elif self.path == "/reponse":
            self.do_GET_reponse()
        elif self.path == "/audio":
            if _fil_audio is not None:
                _fil_audio.join(timeout=45)
            if _audio_reponse:
                self.repondre(200, _audio_reponse, "application/octet-stream")
            else:
                self.repondre(204, b"")
        else:
            self.repondre(404, b"inconnu")

    def do_GET_reponse(self):
        with _verrou_etat:
            statut, texte = _etat["statut"], _etat["texte"]
        if statut == "encours":
            self.repondre(202, b"en cours")
        elif statut == "pret":
            self.repondre(200, texte.encode("utf-8"))
        elif statut == "erreur":
            self.repondre(500, texte.encode("utf-8"))
        else:
            self.repondre(404, b"aucune question")

    def do_POST(self):
        if self.path == "/voix":                     # lecture a voix haute d'une page de livre
            try:
                taille = min(int(self.headers.get("Content-Length", "0")), 20000)
                texte = self.rfile.read(taille).decode("utf-8", errors="ignore")
                texte = re.sub(r"\s+", " ", texte).strip()
                if not texte:
                    self.repondre(204, b"")
                    return
                t0 = time.time()
                pcm = synthese(texte, langue_du_texte(texte))      # voix choisie selon la langue du livre
                journal(f"Lecture a voix haute : {len(texte)} caracteres, {len(pcm) / 2 / FREQ:.0f} s de son ({time.time() - t0:.1f} s)")
                self.repondre(200, pcm, "application/octet-stream")
            except Exception as e:
                journal("Voix indisponible :", repr(e))
                self.repondre(503, b"voix indisponible")
            return
        if self.path == "/transcrire":               # notes dictees : son -> texte
            try:
                pcm = self.rfile.read(int(self.headers.get("Content-Length", "0")))
                texte = transcrire(pcm, langue_de(self.headers))
                journal(f"Note dictee : {texte!r}")
                self.repondre(200, texte.encode("utf-8"))
            except Exception as e:
                journal("ERREUR :", repr(e))
                self.repondre(500, f"{type(e).__name__} : {e}".encode("utf-8"))
            return
        if self.path == "/demande":                  # demande ecrite a l'IA (resume "ou j'en etais")
            try:
                taille = min(int(self.headers.get("Content-Length", "0")), 60000)
                texte = self.rfile.read(taille).decode("utf-8", errors="ignore")
                consignes = unquote(self.headers.get("X-Consignes", "")) or (CONSIGNES_EN if langue_de(self.headers) == "en" else CONSIGNES)
            except Exception as e:
                self.repondre(400, f"{type(e).__name__} : {e}".encode("utf-8"))
                return
            with _verrou_etat:
                _etat["numero"] += 1
                numero = _etat["numero"]
                _etat["statut"], _etat["texte"] = "encours", ""
            threading.Thread(target=traiter_demande, args=(numero, consignes, texte, langue_de(self.headers)), daemon=True).start()
            self.repondre(202, b"bien recu")
            return
        if self.path != "/question":
            self.repondre(404, b"inconnu")
            return
        try:
            taille = int(self.headers.get("Content-Length", "0"))
            n_ctx = max(0, min(int(self.headers.get("X-Ctx-Len", "0")), taille))
            livre = unquote(self.headers.get("X-Livre", ""))
            extra = unquote(self.headers.get("X-Consignes", ""))
            corps = self.rfile.read(taille)
        except Exception as e:
            self.repondre(400, f"{type(e).__name__} : {e}".encode("utf-8"))
            return
        # La liseuse recoit tout de suite "bien recu", puis vient chercher la reponse sur /reponse.
        with _verrou_etat:
            _etat["numero"] += 1
            numero = _etat["numero"]
            _etat["statut"], _etat["texte"] = "encours", ""
        threading.Thread(target=traiter_question, args=(numero, corps, n_ctx, livre, extra, langue_de(self.headers)), daemon=True).start()
        self.repondre(202, b"bien recu")


_etat = {"numero": 0, "statut": "rien", "texte": ""}
_verrou_etat = threading.Lock()


def publier(numero, statut, texte):
    with _verrou_etat:
        if _etat["numero"] == numero:          # ignore les anciennes questions
            _etat["statut"], _etat["texte"] = statut, texte
            return True
    return False


def traiter_demande(numero, consignes, texte, langue="fr"):
    try:
        journal(f"Demande ecrite : {len(texte)} caracteres")
        t0 = time.time()
        messages = [{"role": "user", "content": texte}]
        reponse = appeler_claude(messages, consignes) if MOTEUR_IA == "claude" else appeler_ollama(messages, consignes)
        journal(f"  reponse ({time.time() - t0:.1f} s) : {reponse[:90]}...")
        preparer_audio("")
        publier(numero, "pret", reponse or ("I have no answer." if langue == "en" else "Je n'ai pas de reponse."))
    except Exception as e:
        journal("ERREUR :", repr(e))
        publier(numero, "erreur", f"{type(e).__name__} : {e}")


def traiter_question(numero, corps, n_ctx, livre, extra="", langue="fr"):
    try:
        passage = corps[:n_ctx].decode("utf-8", errors="replace")
        if passage.count("\ufffd") > 2:                 # vieux fichier texte non UTF-8
            passage = corps[:n_ctx].decode("cp1252", errors="replace")
        passage = passage.replace("\ufffd", "")
        pcm = corps[n_ctx:]
        journal(f"Question recue : {len(pcm) / 2 / FREQ:.1f} s de son, livre = {livre or '(aucun)'}")

        t0 = time.time()
        question = transcrire(pcm, langue)
        journal(f"  entendu ({time.time() - t0:.1f} s) : {question!r}")
        if len(question) < 2:
            preparer_audio("")
            if langue == "en":
                publier(numero, "pret", "I didn't hear anything.\n\nHold the bottom button, speak close to the microphone, then release.")
            else:
                publier(numero, "pret", "Je n'ai rien entendu.\n\nMaintiens le bouton du bas enfoncé, parle près du micro, puis relâche.")
            return

        t0 = time.time()
        reponse = demander_ia(question, passage, livre, extra, langue)
        journal(f"  reponse ({time.time() - t0:.1f} s) : {reponse[:90]}...")
        preparer_audio("" if "ACTION:" in reponse else reponse, langue)     # une commande n'est pas lue a voix haute
        publier(numero, "pret", f"{'Question:' if langue == 'en' else 'Question :'} {question}\n\n{reponse}")
    except Exception as e:
        journal("ERREUR :", repr(e))
        preparer_audio("")
        publier(numero, "erreur", f"{type(e).__name__} : {e}")


def adresse_locale():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("192.0.2.1", 80))      # aucun paquet n'est envoye : sert juste a trouver la bonne carte reseau
        return s.getsockname()[0]
    except OSError:
        return "127.0.0.1"
    finally:
        s.close()


def verifier_installation():
    manquants = []
    modules = [("numpy", "numpy"), ("faster_whisper", "faster-whisper"), ("edge_tts", "edge-tts"), ("av", "av")]
    if MOTEUR_IA == "claude":
        modules.append(("anthropic", "anthropic"))
    for module, paquet in modules:
        try:
            __import__(module)
        except ImportError:
            manquants.append(paquet)
    if manquants:
        print("Il manque des composants : " + ", ".join(manquants))
        print("Lance d'abord l'installation (voir le guide, etape 5).")
        sys.exit(1)
    if MOTEUR_IA == "claude":
        if not lire_cle():
            print("Cle API introuvable.")
            print("Cree un fichier cle_api.txt a cote de ce script et colle ta cle dedans (voir le guide).")
            sys.exit(1)
    else:
        try:
            with urlopen(ADRESSE_OLLAMA + "/api/tags", timeout=5) as r:
                noms = [m.get("name", "") for m in json.loads(r.read().decode("utf-8")).get("models", [])]
            if not any(n == MODELE_OLLAMA or n.split(":")[0] == MODELE_OLLAMA for n in noms):
                print(f"Attention : le modele {MODELE_OLLAMA} n'est pas telecharge. Lance :  ollama pull {MODELE_OLLAMA}")
        except Exception:
            print("Attention : Ollama ne repond pas. Lance-le avant de poser une question (voir le guide).")


if __name__ == "__main__":
    verifier_installation()
    ip = adresse_locale()
    print("=" * 62)
    print("  Serveur 2LEP demarre.  IA : " + (f"Claude ({MODELE_IA})" if MOTEUR_IA == "claude" else f"Ollama ({MODELE_OLLAMA}), gratuite, sur ce PC"))
    print(f"  Dans config.h, mets :   #define SERVEUR_IP    \"{ip}\"")
    print(f"                          #define SERVEUR_PORT  {PORT}")
    print("  Laisse cette fenetre ouverte pendant que tu utilises la liseuse.")
    print("=" * 62)
    try:
        synthese("Bonjour.")                           # verifie que la synthese vocale repond
        journal("Voix prete.")
    except Exception as e:
        journal("Attention, la voix ne fonctionne pas (reponses affichees seulement) :", e)
    try:
        ThreadingHTTPServer(("0.0.0.0", PORT), Requete).serve_forever()
    except KeyboardInterrupt:
        print("\nServeur arrete.")
