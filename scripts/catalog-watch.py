#!/usr/bin/env python3
"""Vérifie que les catalogues homebrew Vita suivent la dernière release publiée.

NeoVitaDB (test et principal) relit les releases GitHub tout seuls ;
ce script ne soumet rien, il constate. Sortie : un résumé Markdown sur stdout et, si une entrée existante
est restée sur une ancienne version au-delà du délai propre à son catalogue, code de sortie 1.
Une chanson absente d'un catalogue n'est pas une erreur (l'entrée n'y a pas encore été ajoutée).

Usage : scripts/catalog-watch.py [OWNER/REPO]   (GH_TOKEN requis pour lire la release)
"""
import json, os, re, subprocess, sys, urllib.request
from datetime import datetime, timezone

TITLEID = "DNEN00001"
# (nom, URL, délai en heures avant de parler de retard) : le principal et le test se reconstruisent chacun une fois
# par semaine (dimanche). VitaHomebrewDB (archivé le 11/10/2026) n'est plus suivi ; VitaForge a sa propre API, trop lourde à parcourir.
CATALOGS = [
    ("NeoVitaDB (catalogue principal)", "https://robin994.github.io/NeoVitaDB-Catalog/vita.json", 9 * 24),
    ("NeoVitaDB (catalogue de test)", "https://robin994.github.io/NeoVitaDB-Catalog-Test/vita.json", 9 * 24),
]


def fetch_json(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "dne-catalog-watch"}), timeout=60) as r:
        return json.load(r)


def norm(version):
    """'v1.1.0', 'v.1.1.0' et '1.1.0' deviennent '1.1.0'."""
    return re.sub(r"^[^0-9]*", "", version or "").strip()


def find_entry(data):
    apps = data if isinstance(data, list) else data.get("apps", data.get("entries", []))
    return next((a for a in apps if a.get("titleid") == TITLEID), None)


def main():
    repo = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("GITHUB_REPOSITORY", "m-a-fr/dancing-every-night")
    rel = json.loads(subprocess.run(["gh", "api", f"repos/{repo}/releases/latest"], capture_output=True, text=True, check=True).stdout)
    tag, published = rel["tag_name"], datetime.fromisoformat(rel["published_at"].replace("Z", "+00:00"))
    age_h = (datetime.now(timezone.utc) - published).total_seconds() / 3600
    print(f"Dernière release : {tag} (publiée il y a {age_h:.0f} h)\n")
    print("| Catalogue | État |\n|---|---|")
    late = False
    for name, url, late_after in CATALOGS:
        try:
            entry = find_entry(fetch_json(url))
        except Exception as e:  # catalogue injoignable : à signaler, mais ce n'est pas un retard de notre côté
            print(f"| {name} | illisible ({e}) |")
            continue
        if not entry:
            print(f"| {name} | pas d'entrée {TITLEID} |")
        elif norm(entry.get("version")) == norm(tag):
            print(f"| {name} | à jour ({entry.get('version')}) |")
        else:
            behind = age_h > late_after
            late = late or behind
            print(f"| {name} | **{entry.get('version')}** au lieu de {tag}{' : en retard' if behind else ' (délai normal)'} |")
    return 1 if late else 0


if __name__ == "__main__":
    sys.exit(main())
