#!/usr/bin/env python3
"""Audit d'une chanson générée : lit la musique et vérifie que les quatre difficultés sont justes et jouables.

    tools/.venv/bin/python tools/audit_song.py assets/songs/<ID> [--ref-bpm 154] [--json]

Le dossier contient audio.ogg et les quatre .chart. Quatre contrôles, dans l'ordre :

 1. TEMPO   régression de toutes les attaques fortes de la piste sur la grille BPM / OFFSET_MS écrite dans les cartes :
            BPM réel, dérive sur la durée, décalage constant. Un BPM à 0,03 près tient sur 4 minutes à moins de 30 ms ;
            --ref-bpm compare au tempo publié du morceau (alias x2, /2, 3/2, 2/3 signalés, jamais écartés d'office).
 2. PHASE   la grille tombe-t-elle sur les temps, ou sur les contretemps (alias d'une croche) ? Trois indices
            votent (mapper.phase_cues) : grosse caisse, énergie toutes bandes, attaques d'accords et de basse.
 3. PLACE   où tombent réellement les notes par rapport à la musique : part sur une attaque réelle, notes dans le
            silence, attaques fortes laissées sans note (EXPERT / HARD), tenues sans son tenu.
 4. PHYSIQUE  les deux mains : tenue + même main, doubles pendant une tenue, zone dégagée des scratchs, écarts réels,
            rafales, pics de notes par seconde, fourchettes VALIDATED (mêmes constantes que tools/mapper.py).

Un problème « bloquant » donne le code de sortie 1 ; une « réserve » demande une écoute humaine. Sortie : texte, ou
--json pour un traitement par lots. Ce que ce contrôle ne remplace pas : jouer la chanson.
"""
import argparse
import collections
import json
import math
import os
import re
import sys
from pathlib import Path

import numpy as np
from scipy.signal import find_peaks, stft

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mapper as M   # noqa: E402

LEFT = ("UP", "LEFT", "DOWN")
DIFFS = ("EASY", "NORMAL", "HARD", "EXPERT")
ALIASES = ((1, 1, "identique"), (2, 1, "x2 (impulsion à la croche)"), (1, 2, "/2 (impulsion à la blanche)"),
           (3, 2, "x3/2"), (2, 3, "x2/3"), (4, 3, "x4/3"), (3, 4, "x3/4"))

# seuils (calibrés sur les 60 chansons des deux premiers lots, dont aucune n'a dépassé ces bornes une fois corrigée)
TEMPO_BPM_ERR = 0.08        # écart de BPM (régression) au-delà duquel on corrige
TEMPO_DRIFT_MS = 25         # dérive cumulée sur la piste
OFFSET_ERR_MS = 12          # décalage constant corrigeable
ON_ONSET_MIN = {"EASY": 0.55, "NORMAL": 0.55, "HARD": 0.5, "EXPERT": 0.5}   # part des notes sur une attaque réelle
SILENT_LEVEL = 0.025        # niveau (part du niveau fort) en dessous duquel un instant est un silence réel
SILENT_MAX = 0.03           # part maximale de notes posées dans le silence
COVER_MIN = {"HARD": 0.25, "EXPERT": 0.30}    # part des attaques fortes qui reçoivent une note (valeurs vues : 29-53 % HARD, 36-59 % EXPERT)


# --------------------------------------------------------------------------- cartes

def parse_chart(path):
    head, notes = {}, []
    for raw in open(path, encoding="utf-8"):
        s = raw.strip()
        if not s or s.startswith("#"):
            continue
        p = s.split()
        if re.match(r"^[\d.]+$", p[0]) and len(p) >= 3:
            b = float(p[0])
            if p[1] == "SCRATCH":
                notes.append(dict(b=b, t="SCRATCH", lanes=[], dur=0.0))
            elif p[2] == "TAP":
                notes.append(dict(b=b, t="TAP", lanes=[p[1]], dur=0.0))
            elif p[2] == "HOLD":
                notes.append(dict(b=b, t="HOLD", lanes=[p[1]], dur=float(p[3])))
            elif p[2] == "DOUBLE":
                notes.append(dict(b=b, t="DOUBLE", lanes=[p[1], p[3]], dur=0.0))
        elif p[0] not in head:
            head[p[0]] = " ".join(p[1:])
    return head, notes


hand = lambda lane: "L" if lane in LEFT else "R"


# --------------------------------------------------------------------------- audio

class Audio:
    """Enveloppes d'attaques (mêmes que celles du mapper : tout, grave, harmonie) et niveau sonore."""

    def __init__(self, path):
        y, self.sr = M.load_mono(path)
        self.y = y
        self.env, self.low, self.harm, self.fps = M.onset_bands(y, self.sr)
        rms = np.sqrt(np.convolve(y ** 2, np.ones(int(self.sr * 0.05)) / int(self.sr * 0.05), mode="same"))
        self.rms = rms
        self.dur = len(y) / self.sr
        self.loud = np.percentile(rms[rms > 1e-4], 90) if np.any(rms > 1e-4) else 1e-4

    def at(self, env, t, half_ms=12):
        """Valeur maximale de env dans +/- half_ms autour de chaque instant t (secondes)."""
        w = max(1, int(self.fps * half_ms / 1000))
        i = np.clip(np.round(np.asarray(t) * self.fps).astype(int), 0, len(env) - 1)
        out = np.zeros(len(i))
        for k in range(-w, w + 1):
            out = np.maximum(out, env[np.clip(i + k, 0, len(env) - 1)])
        return out

    def level(self, t):
        return self.rms[np.clip((np.asarray(t) * self.sr).astype(int), 0, len(self.rms) - 1)]


# --------------------------------------------------------------------------- 1. tempo

def tempo_report(au, bpm, off, ref=None):
    L = 60.0 / bpm
    pk, _ = find_peaks(au.env, height=0.5, distance=int(au.fps * 0.06))
    t = pk / au.fps - M.ONSET_BIAS_S
    w = au.env[pk]
    step = L / 2 if L * 1000 / 2 > 120 else L            # croches, ou noires si elles sont trop serrées
    idx = np.round((t - off) / step)
    res = (t - off) - idx * step
    ok = np.abs(res) < step / 3
    x, r, ww = idx[ok], res[ok], w[ok]
    out = dict(bpm=bpm, offset_ms=round(off * 1000), attacks=int(len(x)), grid_ms=round(step * 1000))
    if len(x) < 40:
        out.update(fit_bpm=bpm, d_bpm=0.0, drift_ms=0.0, offset_corr_ms=0.0, jitter_ms=0.0, verdict="trop peu d'attaques")
        return out
    A = np.vstack([np.ones_like(x), x]).T * np.sqrt(ww)[:, None]
    (a, b), *_ = np.linalg.lstsq(A, r * np.sqrt(ww), rcond=None)
    new_step = step + b
    fit_bpm = 60.0 / (new_step * (L / step))
    resid = r - (a + b * x)
    out.update(fit_bpm=round(float(fit_bpm), 3), d_bpm=round(float(fit_bpm - bpm), 3), offset_corr_ms=round(float(a) * 1000, 1),
               drift_ms=round(float(b * x.max()) * 1000, 1),
               jitter_ms=round(float(np.sqrt(np.average(resid ** 2, weights=ww))) * 1000, 1), aligned=round(float(ok.mean()), 2))
    if ref:
        rel = bpm / ref
        match = next((label for p, q, label in ALIASES if abs(rel - p / q) < 0.015 * p / q), None)
        out.update(ref_bpm=ref, ref_relation=match or "AUCUN RAPPORT SIMPLE")
    return out


# --------------------------------------------------------------------------- 2. phase

def phase_report(au, bpm, off):
    """Même décision que mapper.analyze (phase_cues / phase_score), relue sur les cartes écrites."""
    L = 60.0 / bpm
    cues = M.phase_cues(au.env, au.low, au.harm, au.fps, bpm, off + M.ONSET_BIAS_S)
    score = M.phase_score(cues)
    verdict = "temps" if score >= M.PHASE_DECISIVE else "CONTRETEMPS PROBABLE" if score <= -M.PHASE_DECISIVE else "ambigu"
    return dict(cues=cues, vote=score, verdict=verdict, shift_ms=round(L * 500))


# --------------------------------------------------------------------------- 3. placement

def placement_report(au, head, notes, diff):
    bpm, off = float(head["BPM"]), float(head["OFFSET_MS"]) / 1000.0
    L = 60.0 / bpm
    hits = [n for n in notes if n["t"] != "SCRATCH"]
    if not hits:
        return dict(notes=0)
    t = np.array([off + n["b"] * L for n in hits])
    pk, _ = find_peaks(au.env, height=0.25, distance=int(au.fps * 0.04))
    onset_t = pk / au.fps - M.ONSET_BIAS_S
    d = np.abs(t[:, None] - onset_t[None, :]).min(axis=1) if len(onset_t) else np.full(len(t), 9.0)
    on_onset = float(np.mean(d <= 0.045))
    silent = float(np.mean(au.level(t) < SILENT_LEVEL * au.loud))
    soft = float(np.mean(au.level(t) < 0.08 * au.loud))      # nuances douces (piano, intro) : information seulement
    strong = pk[au.env[pk] >= 0.6] / au.fps - M.ONSET_BIAS_S
    cover = float(np.mean([np.min(np.abs(t - s)) <= 0.07 for s in strong])) if len(strong) else 1.0
    holds = [n for n in hits if n["t"] == "HOLD"]
    held = [float(au.level(np.array([off + (n["b"] + n["dur"] * 0.7) * L]))[0] >= 0.15 * au.loud) for n in holds]
    # sur le temps : part des notes dont la position est une noire / une croche entière (lecture rythmique)
    frac = np.array([n["b"] % 1 for n in hits])
    return dict(notes=len(hits), on_onset=round(on_onset, 2), silent=round(silent, 3), soft=round(soft, 3), cover=round(cover, 2),
                holds_sounding=round(float(np.mean(held)), 2) if held else None,
                on_beat=round(float(np.mean(frac < 1e-6)), 2), off_beat=round(float(np.mean(np.abs(frac - 0.5) < 1e-6)), 2),
                rest=round(float(np.mean((frac >= 1e-6) & (np.abs(frac - 0.5) >= 1e-6))), 2))


# --------------------------------------------------------------------------- 4. physique

def physical_report(head, notes, diff):
    bpm = float(head["BPM"])
    beat = 60000.0 / bpm
    approach = int(head.get("APPROACH_MS", 1500))
    sp = M.SIMPLE[diff]
    P, info = [], {}
    ev = sorted(notes, key=lambda n: n["b"])
    times = sorted({round(n["b"] * beat) for n in ev})
    gaps = [b - a for a, b in zip(times, times[1:])]
    info["min_gap_ms"] = min(gaps) if gaps else None
    short = [g for g in gaps if g < sp["gap_ms"] * 0.9]
    if short:
        P.append(f"{len(short)} écarts < {sp['gap_ms']} ms (min {min(short)})")
    tup = [((n["b"], "", "SCRATCH", 0) if n["t"] == "SCRATCH" else
            (n["b"], n["lanes"][0], "DOUBLE", n["lanes"][1]) if n["t"] == "DOUBLE" else
            (n["b"], n["lanes"][0], n["t"], n["dur"])) for n in ev]
    change, same = M.placement_stats(tup, dict(sp), bpm)
    lim = M.VALIDATED[diff]
    info.update(change=round(change, 2), same_hand=round(same, 3))
    if change > lim["change"] + 0.05:
        P.append(f"changements de bouton {change:.2f} > {lim['change']}")
    if same > lim["same_hand"] + 0.04:
        P.append(f"notes d'une main trop proches {same:.3f} > {lim['same_hand']}")
    need, last, ov = max(M.SAME_LANE_FRACTION * approach, beat / 2), {}, 0
    for n in ev:
        for ln in n["lanes"]:
            tt = n["b"] * beat
            if ln in last and tt - last[ln] < need * 0.95:
                ov += 1
            last[ln] = tt + n["dur"] * beat
    if ov:
        P.append(f"{ov} notes trop proches sur le même bouton (< {need:.0f} ms)")
    holds = [n for n in ev if n["t"] == "HOLD"]
    for hn in holds:
        hd, end = hand(hn["lanes"][0]), hn["b"] + hn["dur"]
        inside = [n for n in ev if n is not hn and hn["b"] < n["b"] < end - M.HOLD_TAIL_BEATS + 1e-6 and n["t"] != "SCRATCH"]
        if any(hd in {hand(x) for x in n["lanes"]} for n in inside):
            P.append(f"tenue @{hn['b']:g} : la main qui tient joue autre chose")
        oth = sorted(n["b"] for n in inside if n["t"] in ("TAP", "HOLD") and hand(n["lanes"][0]) != hd)
        if "hold_others" in sp:
            bass = hn["lanes"][0] in ("DOWN", "CROSS") and hn["dur"] >= 2.5          # tenue de basse : la mélodie continue à l'autre main
            cap = max(sp["hold_others"], int(2 * hn["dur"])) if bass else sp["hold_others"]
            space = min(sp.get("hold_spacing", 1.0), 0.5) if bass else sp.get("hold_spacing", 1.0)
            if len(oth) > cap:
                P.append(f"tenue @{hn['b']:g} : {len(oth)} notes de l'autre main (max {cap})")
            sps = [b - a for a, b in zip(oth, oth[1:])]
            if sps and min(sps) < space - 1e-6:
                P.append(f"tenue @{hn['b']:g} : autre main espacée de {min(sps):.2f} temps")
    info["holds"] = len(holds)
    clr = M.SCRATCH_CLEAR_MS[diff] / beat
    sc = [n for n in ev if n["t"] == "SCRATCH"]
    bad = sum(1 for s in sc if any(o is not s and not (o["b"] + o["dur"] < s["b"] - clr + 1e-6 or o["b"] > s["b"] + clr - 1e-6) for o in ev))
    if bad:
        P.append(f"{bad} scratchs avec une note dans les {M.SCRATCH_CLEAR_MS[diff]} ms")
    info["scratches"] = len(sc)
    dbl = [n for n in ev if n["t"] == "DOUBLE"]
    for d_ in dbl:
        if {hand(x) for x in d_["lanes"]} != {"L", "R"}:
            P.append(f"double @{d_['b']:g} sur la même main")
    if "dbl_clear_ms" in sp:
        c = sp["dbl_clear_ms"] / beat
        if any(abs(o["b"] - d_["b"]) < c - 1e-6 for d_ in dbl for o in ev if o is not d_):
            P.append(f"double avec une note à moins de {sp['dbl_clear_ms']} ms")
    info["doubles"] = len(dbl)
    if "max_run" in sp:
        run = mx = 1
        for a, b in zip(times, times[1:]):
            run = run + 1 if b - a < sp["run_ms"] else 1
            mx = max(mx, run)
        info["max_run"] = mx
        if mx > sp["max_run"]:
            P.append(f"rafale de {mx} notes (max {sp['max_run']} à {sp['run_ms']} ms)")
    dur = max(n["b"] for n in ev) * beat / 1000 if ev else 1
    win = [sum(1 for n in ev if t0 * 1000 <= n["b"] * beat < (t0 + 10) * 1000) / 10 for t0 in range(0, int(dur), 5)]
    info["nps_avg"], info["nps_peak10s"] = round(len(ev) / max(dur, 1), 2), round(max(win or [0]), 2)
    if max(win or [0]) > sp["max_nps"] * 1.45:
        P.append(f"pic {max(win):.2f} notes/s > {sp['max_nps']}")
    return P, info


# --------------------------------------------------------------------------- ensemble

def audit(folder, ref_bpm=None):
    folder = Path(folder)
    charts = {d: parse_chart(folder / f"{d.lower()}.chart") for d in DIFFS}
    head = charts["NORMAL"][0]
    bpm, off = float(head["BPM"]), float(head["OFFSET_MS"]) / 1000.0
    au = Audio(folder / head.get("AUDIO", "audio.ogg"))
    rep = dict(id=folder.name, duration_s=round(au.dur, 1), blocking=[], notes=[], difficulties={})
    tempo = tempo_report(au, bpm, off, ref_bpm)
    phase = phase_report(au, bpm, off)
    rep["tempo"], rep["phase"] = tempo, phase
    # --- tempo
    if abs(tempo["d_bpm"]) > TEMPO_BPM_ERR or abs(tempo["drift_ms"]) > TEMPO_DRIFT_MS:
        rep["blocking"].append(f"tempo : régression à {tempo['fit_bpm']} BPM (carte {bpm:g}), dérive {tempo['drift_ms']} ms : "
                               f"relancer avec --bpm {tempo['fit_bpm']}")
    if abs(tempo["offset_corr_ms"]) > OFFSET_ERR_MS:
        rep["blocking"].append(f"décalage constant de {tempo['offset_corr_ms']} ms : relancer avec --offset-ms "
                               f"{int(round(off * 1000 + tempo['offset_corr_ms']))}")
    if tempo.get("ref_relation") == "AUCUN RAPPORT SIMPLE":
        rep["blocking"].append(f"BPM {bpm:g} sans rapport simple avec le tempo publié {tempo['ref_bpm']:g}")
    elif tempo.get("ref_relation") not in (None, "identique"):
        rep["notes"].append(f"BPM {bpm:g} = tempo publié {tempo['ref_bpm']:g} {tempo['ref_relation']} : vérifier que ce pas convient au jeu")
    if tempo["jitter_ms"] > 0.2 * tempo["grid_ms"]:
        rep["notes"].append(f"attaques peu régulières (écart-type {tempo['jitter_ms']} ms sur une grille de {tempo['grid_ms']} ms) : "
                            f"tempo souple ou piste très syncopée, à écouter")
    # --- phase
    if phase["verdict"] == "CONTRETEMPS PROBABLE":
        rep["blocking"].append(f"phase : indices {phase['cues']} en faveur d'un décalage d'une croche : essayer --offset-ms "
                               f"{int((off * 1000 + phase['shift_ms']) % (60000 / bpm))}")
    elif phase["verdict"] == "ambigu":
        rep["notes"].append(f"phase ambiguë (indices {phase['cues']}) : à écouter")
    # --- difficultés
    prev = 0
    for d in DIFFS:
        h, notes = charts[d]
        place = placement_report(au, h, notes, d)
        phys, info = physical_report(h, notes, d)
        rep["difficulties"][d] = dict(placement=place, physical=info, problems=phys)
        for p in phys:
            rep["blocking"].append(f"{d} : {p}")
        if place["notes"]:
            if place["on_onset"] < ON_ONSET_MIN[d]:
                rep["notes"].append(f"{d} : seulement {place['on_onset']:.0%} des notes sur une attaque réelle (min {ON_ONSET_MIN[d]:.0%})")
            if place["silent"] > SILENT_MAX:
                rep["blocking"].append(f"{d} : {place['silent']:.1%} des notes dans le silence")
            if d in COVER_MIN and place["cover"] < COVER_MIN[d]:
                rep["notes"].append(f"{d} : {place['cover']:.0%} des attaques fortes ont une note (min {COVER_MIN[d]:.0%})")
            if place["holds_sounding"] is not None and place["holds_sounding"] < 0.6:
                rep["notes"].append(f"{d} : {place['holds_sounding']:.0%} des tenues tombent sur un son tenu")
        count = place["notes"]
        if count and count <= prev and d != "EXPERT":
            rep["blocking"].append(f"progression : {d} n'a pas plus de notes que la difficulté précédente")
        prev = count
    return rep


def suggest_corrections(rep):
    """(bpm, offset_ms, raisons) si l'audit demande une régénération de tempo, de décalage ou de phase, sinon None."""
    t, p = rep["tempo"], rep["phase"]
    bpm, off = t["bpm"], t["offset_ms"]
    new_bpm, new_off, why = bpm, off, []
    if abs(t["d_bpm"]) > TEMPO_BPM_ERR or abs(t["drift_ms"]) > TEMPO_DRIFT_MS or abs(t["offset_corr_ms"]) > OFFSET_ERR_MS:
        new_bpm, new_off = round(t["fit_bpm"], 3), off + t["offset_corr_ms"]
        why.append(f"régression {new_bpm} BPM, décalage {t['offset_corr_ms']:+} ms")
    if p["verdict"] == "CONTRETEMPS PROBABLE":
        L = 60000.0 / new_bpm
        new_off = (new_off + L / 2) % L
        why.append("phase décalée d'une demi-pulsation")
    return (new_bpm, int(round(new_off)), why) if why else None


def render(rep):
    t, p = rep["tempo"], rep["phase"]
    lines = [f"== {rep['id']}  ({rep['duration_s']} s)",
             f"tempo   carte {t['bpm']:g} BPM / offset {t['offset_ms']} ms ; régression {t['fit_bpm']} BPM, dérive {t['drift_ms']} ms, "
             f"décalage {t['offset_corr_ms']} ms, écart-type {t['jitter_ms']} ms ({t['attacks']} attaques)"
             + (f" ; tempo publié {t['ref_bpm']:g} : {t['ref_relation']}" if 'ref_bpm' in t else ""),
             f"phase   {p['verdict']} (vote {p['vote']:+.1f}) indices temps/contretemps {p['cues']}"]
    for d, v in rep["difficulties"].items():
        pl, ph = v["placement"], v["physical"]
        lines.append(f"{d:7} {pl['notes']:4d} notes | sur attaque {pl.get('on_onset', 0):.0%} silence {pl.get('silent', 0):.1%} "
                     f"couverture {pl.get('cover', 0):.0%} | sur temps {pl.get('on_beat', 0):.0%} croches {pl.get('off_beat', 0):.0%} "
                     f"autres {pl.get('rest', 0):.0%} | pic {ph['nps_peak10s']} n/s changements {ph['change']} main {ph['same_hand']}")
    lines += [f"  BLOQUANT : {b}" for b in rep["blocking"]] + [f"  réserve : {n}" for n in rep["notes"]]
    lines.append("  => " + ("A CORRIGER" if rep["blocking"] else "à écouter" if rep["notes"] else "propre"))
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("folder", nargs="+", help="dossier(s) de chanson (assets/songs/<ID>)")
    ap.add_argument("--ref-bpm", type=float, help="tempo publié du morceau (une seule chanson)")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()
    reps = [audit(f, args.ref_bpm if len(args.folder) == 1 else None) for f in args.folder]
    if args.json:
        print(json.dumps(reps, ensure_ascii=False, indent=1))
    else:
        print("\n\n".join(render(r) for r in reps))
    sys.exit(1 if any(r["blocking"] for r in reps) else 0)


if __name__ == "__main__":
    main()
