#!/usr/bin/env python3
"""Lot de chansons : import, audit, régénération corrigée, en-têtes de la chanson, ZIP validés par le jeu.

    tools/.venv/bin/python tools/batch_songs.py lot.tsv [--jobs 3] [--remap] [--package] [--only ID ...]

lot.tsv : une chanson par ligne, champs séparés par « | » :  id | titre | artiste | identifiant YouTube | options
(options : novideo ; les chansons de plus de 200 s n'ont pas de vidéo, pour tenir sous les 25 Mo d'un envoi).

Pour chaque chanson : song_import (téléchargement, piste, vidéo, fond, quatre difficultés), puis jusqu'à trois tours
audit_song -> relance de mapper.py avec --bpm / --offset-ms si l'audit demande une correction de tempo, de décalage ou
de phase, puis MAPPER / SOURCE / LICENSE sur les quatre cartes. --remap régénère à l'aveugle avec le mapper courant sans
retélécharger ; --package écrit dist/<lot>/<id>.zip, les valide avec le jeu (build-desktop/vitagame --check-json) et
écrit manifest.json (taille, empreinte SHA-256). Un rapport par chanson : art/analysis/<id>.audit.txt.
Ne publie rien : l'envoi à la bibliothèque est une décision à part (library/PUBLISHING.md).
"""
import argparse
import hashlib
import json
import re
import subprocess
import sys
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
import audit_song as A  # noqa: E402

PY = sys.executable
SONGS = ROOT / "assets" / "songs"
VIDEO_MAX_S = 200
LICENSE = "Redistribution permission not established"


def read_lot(path):
    rows = []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        f = [x.strip() for x in line.split("|")]
        rows.append(dict(id=f[0], title=f[1], artist=f[2], vid=f[3], opts=set(f[4].split(",")) if len(f) > 4 and f[4] else set()))
    return rows


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, stdin=subprocess.DEVNULL, cwd=ROOT)


def meter3(folder):
    for line in (folder / "normal.chart").read_text(encoding="utf-8").splitlines()[:1]:
        return "Mesure à 3" in line
    return False


def mapper_cmd(row, folder, extra):
    cmd = [PY, str(HERE / "mapper.py"), str(folder / "audio.ogg"), "--name", row["id"], "--title", row["title"],
           "--artist", row["artist"], "--force"] + extra
    if (folder / "background.jpg").exists(): cmd += ["--background", "background.jpg"]
    if (folder / "video.h264").exists(): cmd += ["--video", "video.h264"]
    if meter3(folder) and "--meter" not in extra: cmd += ["--meter", "3"]
    return cmd


def headers(folder, row):
    src = f"https://www.youtube.com/watch?v={row['vid']}"
    for d in A.DIFFS:
        p = folder / f"{d.lower()}.chart"
        s = re.sub(r"^(MAPPER|SOURCE|LICENSE) .*\n", "", p.read_text(encoding="utf-8"), flags=re.M)
        s = re.sub(r"^(VERSION \d+\n)", lambda m: m.group(1) + f"MAPPER {row['mapper']}\nSOURCE {src}\nLICENSE {LICENSE}\n", s, count=1, flags=re.M)
        p.write_text(s, encoding="utf-8")


def job(row, args):
    folder = SONGS / row["id"]
    log = lambda m: print(f"[{row['id']}] {m}", flush=True)
    try:
        if not (folder / "expert.chart").exists() or not args.remap and not (folder / "audio.ogg").exists():
            url = f"https://www.youtube.com/watch?v={row['vid']}"
            dur = int(run(["yt-dlp", "--no-playlist", "--print", "%(duration)s", url]).stdout.strip() or 0)
            novideo = ["--no-video"] if dur > VIDEO_MAX_S or "novideo" in row["opts"] else []
            log(f"import ({dur} s) {'sans vidéo' if novideo else 'avec vidéo'}")
            r = run([PY, str(HERE / "song_import.py"), url, "--title", row["title"], "--artist", row["artist"], "--name", row["id"],
                     "--force"] + novideo)
            if r.returncode: raise RuntimeError("song_import : " + (r.stderr.strip().splitlines() or r.stdout.strip().splitlines() or ["?"])[-1])
        elif args.remap:
            r = run(mapper_cmd(row, folder, []))
            if r.returncode: raise RuntimeError("remap : " + (r.stderr.strip().splitlines() or ["?"])[-1])
            log("régénérée à l'aveugle")
        for _ in range(3):
            rep = A.audit(folder)
            c = A.suggest_corrections(rep)
            if not c: break
            bpm, off, why = c
            log(f"correction : {'; '.join(why)} -> --bpm {bpm} --offset-ms {off}")
            r = run(mapper_cmd(row, folder, ["--bpm", str(bpm), "--offset-ms", str(off)]))
            if r.returncode: raise RuntimeError("remap : " + (r.stderr.strip().splitlines() or ["?"])[-1])
        rep = A.audit(folder)
        headers(folder, row)
        (ROOT / "art" / "analysis").mkdir(parents=True, exist_ok=True)
        (ROOT / "art" / "analysis" / f"{row['id']}.audit.txt").write_text(A.render(rep) + "\n", encoding="utf-8")
        log(f"ok : {len(rep['blocking'])} bloquant(s), {len(rep['notes'])} réserve(s), phase {rep['phase']['verdict']}")
        return row["id"], rep
    except Exception as e:  # noqa: BLE001
        log(f"ÉCHEC : {e}")
        return row["id"], None


def package(rows, outdir):
    vg = ROOT / "build-desktop" / "vitagame"
    outdir.mkdir(parents=True, exist_ok=True)
    man = {}
    for row in rows:
        folder, zp = SONGS / row["id"], outdir / f"{row['id']}.zip"
        with zipfile.ZipFile(str(zp) + ".part", "w") as z:
            for f in sorted(folder.iterdir()):
                z.write(f, f"{row['id']}/{f.name}", compress_type=zipfile.ZIP_DEFLATED if f.suffix == ".chart" else zipfile.ZIP_STORED)
        Path(str(zp) + ".part").replace(zp)
        rep = json.loads(run([str(vg), "--check-json", str(zp)]).stdout)
        msgs = [m["text"] for m in rep["messages"]]
        man[row["id"]] = dict(ok=rep["ok"], messages=msgs, size=zp.stat().st_size, version=rep["version"], video=rep["has_video"],
                              duration=rep["duration_s"], sha256=hashlib.sha256(zp.read_bytes()).hexdigest())
        print(f"{row['id']:36} v{rep['version']} ok={rep['ok']} {zp.stat().st_size / 1048576:5.1f} Mo video={rep['has_video']} {msgs[:1]}", flush=True)
    (outdir / "manifest.json").write_text(json.dumps(man, indent=1), encoding="utf-8")
    return man


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("lot")
    ap.add_argument("--jobs", type=int, default=3)
    ap.add_argument("--remap", action="store_true")
    ap.add_argument("--package", action="store_true")
    ap.add_argument("--only", nargs="*", default=[])
    ap.add_argument("--mapper", default="DocteurBob", help="nom de l'auteur écrit dans MAPPER")
    args = ap.parse_args()
    rows = [r for r in read_lot(args.lot) if not args.only or r["id"] in args.only]
    for r in rows: r["mapper"] = args.mapper
    if not args.package or args.remap:
        with ThreadPoolExecutor(args.jobs) as ex:
            res = list(ex.map(lambda r: job(r, args), rows))
        bad = [i for i, rep in res if rep is None]
        print(f"TERMINÉ : {len(res) - len(bad)} ok ; échecs : {bad}")
        for i, rep in res:
            if rep and rep["blocking"]: print(f"  {i} BLOQUANT : {rep['blocking'][:3]}")
    if args.package:
        man = package(rows, ROOT / "dist" / Path(args.lot).stem)
        print(f"ZIP : {len(man)} ; tous valides : {all(v['ok'] and not v['messages'] for v in man.values())}")


if __name__ == "__main__":
    main()
