#!/usr/bin/env python3
"""Bruitages « After Hours » (WAV 16 bits mono 44100 Hz) dans assets/audio/sfx/ : timbres de nuit (carillons de verre,
notes pincées douces, nappes filtrées) à la place des bips carrés d'arcade de tools/gen_sfx.py.

Synthèse pure Python (aucune dépendance). Mêmes noms de fichiers que gen_sfx.py : le jeu les charge sans changement.
Gamme : la mineur pentatonique (+ neuvième), pour que tous les sons s'accordent avec le thème (tools/gen_theme_ah.py).
Usage : python3 tools/gen_sfx_ah.py [dossier de sortie]
"""
import math
import os
import random
import struct
import sys
import wave

RATE = 44100
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "assets", "audio", "sfx")


def hz(semi_from_a4):
    return 440.0 * 2 ** (semi_from_a4 / 12)


def mix(*tracks):
    n = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(n)]


def silence(ms):
    return [0.0] * int(RATE * ms / 1000)


def seq(*parts):
    out = []
    for p in parts:
        out += p
    return out


def at(ms, track):
    """Décale une piste de ms."""
    return silence(ms) + track


def glass(freq, ms, vol=0.4, decay=4.5, attack_ms=2.0):
    """Carillon de verre : partiels inharmoniques à décroissances différentes, un peu de brillance à l'attaque."""
    n = int(RATE * ms / 1000)
    partials = ((1.0, 1.0, 1.0), (2.76, 0.42, 1.8), (5.4, 0.2, 2.8), (8.9, 0.08, 4.0))   # rapport, amplitude, vitesse de décroissance
    out = []
    for i in range(n):
        t = i / RATE
        a = min(1.0, t / (attack_ms / 1000))
        s = 0.0
        for ratio, amp, dec in partials:
            s += amp * math.sin(2 * math.pi * freq * ratio * t) * math.exp(-decay * dec * t * 1.2)
        out.append(s * a * vol)
    return out


def pluck(freq, ms, vol=0.4, decay=7.0):
    """Note pincée douce : sinus + harmoniques qui s'éteignent plus vite."""
    n = int(RATE * ms / 1000)
    out = []
    for i in range(n):
        t = i / RATE
        s = (math.sin(2 * math.pi * freq * t) * math.exp(-decay * t)
             + 0.35 * math.sin(2 * math.pi * freq * 2 * t) * math.exp(-decay * 1.8 * t)
             + 0.12 * math.sin(2 * math.pi * freq * 3 * t) * math.exp(-decay * 2.6 * t))
        out.append(s * min(1.0, i / 90.0) * vol)
    return out


def pad(freq, ms, vol=0.3, attack_ms=60, release_ms=220):
    """Nappe : deux sinus légèrement désaccordés, attaque et relâchement doux."""
    n = int(RATE * ms / 1000)
    a, r = RATE * attack_ms / 1000, RATE * release_ms / 1000
    out = []
    for i in range(n):
        t = i / RATE
        env = min(1.0, i / a) * min(1.0, (n - i) / r)
        s = math.sin(2 * math.pi * freq * t) + 0.8 * math.sin(2 * math.pi * freq * 1.004 * t + 1.1) + 0.25 * math.sin(2 * math.pi * freq * 2.0 * t)
        out.append(s * env * vol * 0.5)
    return out


def sweep(f0, f1, ms, vol=0.3, attack_ms=8, decay=3.0):
    """Glissando de sinus (f0 -> f1), enveloppe douce."""
    n = int(RATE * ms / 1000)
    out, phase = [], 0.0
    for i in range(n):
        t = i / n
        phase += (f0 + (f1 - f0) * t) / RATE
        env = min(1.0, i / (RATE * attack_ms / 1000)) * math.exp(-decay * t)
        out.append(math.sin(2 * math.pi * phase) * env * vol)
    return out


def air(ms, f0, f1, vol=0.25, q=1.0, seed=5, swell=False):
    """Souffle filtré (bruit passe-bande dont la fréquence glisse de f0 à f1) : souffle de pause, brillance de frappe."""
    rnd = random.Random(seed)
    n = int(RATE * ms / 1000)
    low = band = 0.0
    out = []
    for i in range(n):
        t = i / n
        f = 2 * math.sin(math.pi * (f0 + (f1 - f0) * t) / RATE)
        x = rnd.uniform(-1, 1)
        low += f * band
        high = x - low - band / q
        band += f * high
        env = (math.sin(math.pi * t) ** 2) if swell else math.exp(-6 * t)
        out.append(band * env * vol)
    return out


def noise_hit(ms, f, q, vol, seed, decay=7.0):
    """Percussion de bruit : bruit passe-bande à décroissance rapide, sans hauteur perceptible."""
    rnd = random.Random(seed)
    n = int(RATE * ms / 1000)
    ff = 2 * math.sin(math.pi * f / RATE)
    low = band = 0.0
    out = []
    for i in range(n):
        x = rnd.uniform(-1, 1)
        low += ff * band
        high = x - low - band / q
        band += ff * high
        out.append(band * math.exp(-decay * i / n) * vol * min(1.0, i / 20.0))
    return out


def thud(ms, vol, f0=150, f1=70):
    """Corps grave très bref (la peau de la caisse), trop court pour porter une note."""
    return sweep(f0, f1, ms, vol, 1, 12.0)


def chord(semis, ms, vol=0.3, decay=2.6):
    return mix(*[glass(hz(s), ms, vol / math.sqrt(len(semis)) * 1.2, decay) for s in semis])


def arp(semis, step_ms, vol=0.36, decay=4.2, last_ms=0):
    tracks = []
    for k, s in enumerate(semis):
        tracks.append(at(k * step_ms, glass(hz(s), step_ms * 3 + last_ms * (k == len(semis) - 1), vol, decay)))
    return mix(*tracks)


# Gain final par son (0..1 du plein volume) : les sons de frappe restent discrets sous la chanson
GAINS = {"perfect": 0.36, "good": 0.28, "miss": 0.2, "scratch": 0.36}

SOUNDS = {
    # --- navigation
    "cursor":      glass(hz(12), 70, 0.34, 6.0),
    "confirm":     mix(glass(hz(7), 140, 0.36, 4.5), at(55, glass(hz(15), 330, 0.4, 3.6))),
    "cancel":      mix(glass(hz(10), 140, 0.34, 4.5), at(55, glass(hz(3), 300, 0.36, 3.8))),
    "tab":         mix(sweep(hz(5), hz(12), 150, 0.28), at(20, glass(hz(17), 190, 0.28, 5.0))),
    "difficulty":  mix(glass(hz(5), 110, 0.3, 5.5), at(45, glass(hz(12), 220, 0.34, 4.5))),
    # --- départ / pause
    "start":       mix(arp([0, 3, 7, 10, 15], 75, 0.34, 3.6), at(380, chord([7, 12, 19], 900, 0.34, 2.0))),
    "pause_open":  mix(sweep(hz(12), hz(0), 240, 0.26, decay=2.0), air(260, 3600, 700, 0.18, 0.8, 7)),
    "pause_close": mix(sweep(hz(0), hz(12), 240, 0.26, decay=1.2), air(260, 700, 3600, 0.18, 0.8, 9, swell=True)),
    "tick":        glass(hz(7), 130, 0.36, 5.0),
    "tick_go":     chord([7, 12, 19], 520, 0.4, 2.6),
    # --- résultats
    "score_tick":  glass(hz(24), 40, 0.18, 9.0),
    "rank_s":      mix(arp([0, 7, 12, 15, 19, 24, 27], 90, 0.34, 3.4), at(560, chord([19, 24, 31], 1100, 0.42, 1.8)), at(560, pad(hz(12), 1000, 0.18))),
    "rank_a":      mix(arp([0, 7, 12, 15, 19], 100, 0.34, 3.6), at(430, chord([12, 19, 24], 800, 0.4, 2.0))),
    "rank_b":      mix(arp([0, 7, 12, 15], 110, 0.32, 4.0), at(340, chord([7, 12, 15], 640, 0.36, 2.4))),
    "rank_c":      mix(arp([0, 3, 7], 120, 0.3, 4.4), at(280, chord([3, 7, 12], 560, 0.32, 2.8))),
    "rank_d":      mix(arp([7, 3, 0, -5], 140, 0.3, 4.0), at(480, pad(hz(-12), 800, 0.3, 80, 360)), at(480, chord([-12, -5], 800, 0.2, 2.4))),
    "new_record":  mix(arp([12, 15, 19, 24], 65, 0.34, 4.0), at(300, arp([15, 19, 24, 27, 31], 65, 0.34, 3.4, 300))),
    "full_combo":  mix(arp([7, 12, 15, 19], 75, 0.34, 3.6), at(320, chord([19, 24, 27], 760, 0.38, 2.0))),
    "all_perfect": mix(arp([0, 7, 12, 15, 19, 24, 27, 31], 62, 0.3, 3.4), at(520, chord([24, 31, 36], 1200, 0.42, 1.6)), at(520, pad(hz(12), 1100, 0.16))),
    # --- divers
    "quit":        mix(sweep(hz(12), hz(-12), 420, 0.26, decay=2.0), at(40, glass(hz(0), 380, 0.3, 4.0))),
    # --- gameplay : percussions de bruit feutrées (jouées à chaque note), sobres sous la chanson ; GAINS règle le niveau
    "perfect":     mix(noise_hit(110, 1700, 0.6, 1.0, 3, 7.0), noise_hit(40, 6000, 1.2, 0.35, 9, 12.0), thud(60, 0.55, 190, 95)),
    "good":        mix(noise_hit(90, 1300, 0.6, 0.8, 4, 8.0), thud(50, 0.4, 170, 85)),
    "miss":        mix(noise_hit(130, 300, 0.6, 1.0, 5, 5.0), thud(100, 0.8, 80, 40)),
    "scratch":     mix(noise_hit(170, 1800, 0.7, 0.9, 31, 3.5), noise_hit(50, 5500, 1.2, 0.3, 9, 10.0)),
}


def write(name, samples):
    peak = max(1e-9, max(abs(s) for s in samples))
    scale = (0.9 / peak if name in GAINS else min(1.0, 0.9 / peak)) * GAINS.get(name, 1.0)   # normalisé, puis gain par son
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s * scale)) * 32767)) for s in samples))
    return path


if __name__ == "__main__":
    total = 0
    for name, data in SOUNDS.items():
        p = write(name, data)
        total += os.path.getsize(p)
        print(f"{name:12s} {len(data) * 1000 // RATE:5d} ms")
    print(f"{len(SOUNDS)} fichiers, {total // 1024} Ko")
