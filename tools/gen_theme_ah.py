#!/usr/bin/env python3
"""Thème principal « After Hours » : une nuit douce à 90 BPM, boucle de 16 mesures (~43 s), stéréo 44,1 kHz.

    python3 tools/gen_theme_ah.py sortie.wav     (puis : ffmpeg -i sortie.wav -c:a vorbis -strict -2 -q:a 5 assets/audio/bgm/menu.ogg)

Composition originale (aucune dépendance, synthèse pure Python) : nappes et basse sur la mineur
(Am9 - Fmaj7 - Cmaj7 - G6/9, deux mesures chacun), arpège pincé en croches, puis, au second passage, une mélodie de
carillons, une grosse caisse et des claps feutrés. Les échos bouclent sur le début : la boucle est sans coupure.
"""
import math
import random
import struct
import sys
import wave

RATE = 44100
BPM = 90.0
BEAT = RATE * 60.0 / BPM
BARS = 16
N = int(BEAT * 4 * BARS)
TAIL = int(RATE * 2.5)
OUT = sys.argv[1] if len(sys.argv) > 1 else "theme.wav"


def mhz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def new():
    return [0.0] * (N + TAIL)


def add(buf, start, samples, gain=1.0):
    s = int(start)
    for i, v in enumerate(samples):
        j = s + i
        if j >= N + TAIL:
            break
        buf[j] += v * gain


def pad_note(freq, n, vol, attack, release):
    out = []
    for i in range(n):
        t = i / RATE
        env = min(1.0, i / attack) * min(1.0, (n - i) / release)
        s = (math.sin(6.2831853 * freq * t) + 0.8 * math.sin(6.2831853 * freq * 1.003 * t + 1.1)
             + 0.3 * math.sin(6.2831853 * freq * 2.0 * t + 0.4))
        out.append(s * env * vol)
    return out


def pluck(freq, n, vol, decay):
    out = []
    for i in range(n):
        t = i / RATE
        s = (math.sin(6.2831853 * freq * t) * math.exp(-decay * t)
             + 0.35 * math.sin(6.2831853 * freq * 2 * t) * math.exp(-decay * 1.8 * t)
             + 0.12 * math.sin(6.2831853 * freq * 3 * t) * math.exp(-decay * 2.6 * t))
        out.append(s * min(1.0, i / 80.0) * vol)
    return out


def glass(freq, n, vol, decay):
    parts = ((1.0, 1.0, 1.0), (2.76, 0.4, 1.8), (5.4, 0.18, 2.8))
    out = []
    for i in range(n):
        t = i / RATE
        s = sum(a * math.sin(6.2831853 * freq * r * t) * math.exp(-decay * d * t) for r, a, d in parts)
        out.append(s * min(1.0, i / 90.0) * vol)
    return out


def kick(vol):
    n = int(RATE * 0.22)
    out, phase = [], 0.0
    for i in range(n):
        t = i / n
        phase += (46 + 90 * math.exp(-9 * t)) / RATE
        out.append(math.sin(6.2831853 * phase) * math.exp(-5.5 * t) * vol)
    return out


def noise_band(n, f0, q, decay, vol, seed):
    rnd = random.Random(seed)
    f = 2 * math.sin(math.pi * f0 / RATE)
    low = band = 0.0
    out = []
    for i in range(n):
        x = rnd.uniform(-1, 1)
        low += f * band
        high = x - low - band / q
        band += f * high
        out.append(band * math.exp(-decay * i / n) * vol)
    return out


def echo(buf, delay, feedback):
    for i in range(delay, len(buf)):
        buf[i] += buf[i - delay] * feedback
    return buf


def fold(buf):
    """Replie la queue (échos, relâchements) sur le début : la boucle ne coupe rien."""
    out = buf[:N]
    for i in range(N, len(buf)):
        out[i - N] += buf[i]
    return out


# (basse, notes de nappe, notes d'arpège) par accord de 2 mesures
CHORDS = [
    (45, [57, 60, 64, 67, 71], [64, 67, 71, 72, 76]),   # Am9
    (41, [53, 57, 60, 64], [60, 64, 69, 72, 76]),       # Fmaj7
    (48, [55, 60, 64, 67, 71], [64, 67, 71, 72, 76]),   # Cmaj7
    (43, [55, 59, 62, 64, 69], [62, 64, 67, 71, 74]),   # G6/9
]
MELODY = [
    [(0, 76, 3.0), (2.5, 79, 1.5), (4, 76, 2.0), (6, 72, 2.0)],
    [(0, 72, 2.5), (2.5, 76, 1.5), (4, 77, 2.0), (6, 76, 2.0)],
    [(0, 79, 3.0), (2.5, 76, 1.5), (4, 72, 2.0), (6, 76, 2.0)],
    [(0, 74, 2.5), (2.5, 76, 1.5), (4, 69, 2.0), (6, 71, 2.0)],
]
ARP_A = [0, 2, 1, 3, 2, 4, 3, 1]
ARP_B = [0, 1, 3, 2, 4, 3, 2, 1]


def build():
    padb, bass, drums, arp, mel = new(), new(), new(), new(), new()
    for slot in range(8):
        pass2 = slot >= 4
        root, pad_notes, arp_notes = CHORDS[slot % 4]
        t0 = slot * 8 * BEAT
        # nappe : tient les 2 mesures, léger recouvrement avec la suivante
        for m in pad_notes:
            add(padb, t0, pad_note(mhz(m), int(8.4 * BEAT), 0.085, RATE * 0.6, RATE * 1.0), 1.0)
        # basse : la note de fond aux temps 1 et 3 de chaque mesure
        for bar in range(2):
            for b in ((0, 2, 3.5) if pass2 else (0, 2)):
                add(bass, t0 + (bar * 4 + b) * BEAT, pluck(mhz(root), int(BEAT * 1.6), 0.34, 3.2), 1.0)
        # arpège pincé en croches
        for bar in range(2):
            pat = ARP_A if bar == 0 else ARP_B
            for k, idx in enumerate(pat):
                m = arp_notes[idx]
                vol = (0.17 if pass2 else 0.13) * (1.0 if k % 2 == 0 else 0.8)
                add(arp, t0 + (bar * 4 + k * 0.5) * BEAT, pluck(mhz(m), int(BEAT * 1.4), vol, 5.5), 1.0)
        # batterie
        for bar in range(2):
            for b in (0, 2):
                add(drums, t0 + (bar * 4 + b) * BEAT, kick(0.52 if pass2 else 0.34), 1.0)
            if pass2:
                add(drums, t0 + (bar * 4 + 3.5) * BEAT, kick(0.3), 1.0)
                for b in (1, 3):
                    add(drums, t0 + (bar * 4 + b) * BEAT, noise_band(int(RATE * 0.14), 1700, 1.1, 6.0, 0.55, slot * 7 + bar * 3 + b), 1.0)
            for k in range(8):
                if (not pass2) and k % 2 == 0:
                    continue
                vol = 0.1 if k % 2 else 0.06
                add(drums, t0 + (bar * 4 + k * 0.5) * BEAT, noise_band(int(RATE * 0.045), 7500, 1.4, 6.0, vol, slot * 11 + bar * 5 + k), 1.0)
        # mélodie de carillons (second passage seulement)
        if pass2:
            for beat, m, ln in MELODY[slot % 4]:
                add(mel, t0 + beat * BEAT, glass(mhz(m), int(BEAT * (ln + 1.2)), 0.2, 2.2), 1.0)
    # échos en croches pointées sur l'arpège et la mélodie
    d = int(BEAT * 0.75)
    echo(arp, d, 0.42)
    echo(mel, d, 0.5)
    padb, bass, drums, arp, mel = fold(padb), fold(bass), fold(drums), fold(arp), fold(mel)
    # stéréo : nappe élargie (copie retardée de 13 ms à droite), arpège en ping-pong, le reste au centre
    h = int(RATE * 0.013)
    L = [0.0] * N
    R = [0.0] * N
    for i in range(N):
        c = bass[i] + drums[i]
        p = padb[i]
        pr = padb[i - h] if i >= h else padb[i - h + N]
        a = arp[i]
        ar = arp[i - int(BEAT * 0.5)] if i >= int(BEAT * 0.5) else arp[i - int(BEAT * 0.5) + N]
        m = mel[i]
        L[i] = c + p * 0.9 + a * 0.85 + ar * 0.25 + m * 0.8
        R[i] = c + pr * 0.9 + a * 0.35 + ar * 0.75 + m * 0.6
    peak = max(max(abs(x) for x in L), max(abs(x) for x in R), 1e-9)
    g = 0.97 / peak
    with wave.open(OUT, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        frames = bytearray()
        for i in range(N):
            frames += struct.pack("<hh", int(max(-1, min(1, L[i] * g)) * 32767), int(max(-1, min(1, R[i] * g)) * 32767))
        w.writeframes(bytes(frames))
    print(f"{OUT} : {N / RATE:.1f} s")


if __name__ == "__main__":
    build()
