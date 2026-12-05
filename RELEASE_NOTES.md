# Dancing Every Night 1.2.0

*[Version française plus bas](#version-française)*

A community rhythm game for the **PS Vita** (and your computer). Notes fly in towards two arcs of
targets; hit the right button on the beat, keep your combo, chase the S rank.

**1.2 gives the game a new look, After Hours, and teaches the song generator many new patterns.**

## What's new since 1.1.0

### A new interface
- Every screen is redrawn on a night city: title, menus, song list, library, options, calibration, gameplay, pause,
  loading and results. Flat panels, ivory lettering, mint for the selection, lilac for accents.
- New icon and LiveArea, new menu music and new interface sounds.
- **OPTIONS > NOTE STYLE**: CLASSIC, ORB (default), ORB + SYMBOL or GLASS.
- On the results screen the hostess speaks first, with Japanese subtitles, then your rank appears.

### Song creation
- The automatic draft (online editor and `make song`) finds the beat more reliably and uses many new patterns: level
  doubles and runs of doubles, double taps, 3-3-2 accents, climbs into the next bar, answers after a rest, more
  scratches. All of them are described in the [pattern catalogue](tools/MAPPING_PATTERNS.md).
- The song library has many new songs; they work with 1.1.0 as well.

## Download

| System | File |
|---|---|
| PS Vita | `DancingEveryNight-1.2.0.vpk` |
| Windows | `DancingEveryNight-1.2.0-windows.zip` |
| macOS (11+, Intel and Apple Silicon) | `DancingEveryNight-1.2.0-macos.zip` |
| Linux | `DancingEveryNight-1.2.0-linux.tar.gz` |

**Vita**: you need a console with custom firmware and VitaShell ([guide](https://vita.hacks.guide)). Copy the
`.vpk` to the console, open it in VitaShell and press Cross to install. Updating from an earlier version keeps your songs
and scores.

**Computer**: nothing to install. Windows is not signed (SmartScreen: *More info → Run anyway*); on macOS, right-click
the app → *Open* the first time. On Linux the LIBRARY needs the `libcurl` package (`libcurl4` on Debian and
Ubuntu); the game itself runs without it.

## Good to know
- Official songs ship with the game; every other song comes from the library or from a `.zip` you add yourself.
- Songs with a video are bigger (up to a few tens of MB): the download takes longer on a slow connection.
- No search box in the library yet: use the filter and sort for now.
- Your saves and songs stay in `ux0:data/dancingeverynight/` on the Vita, whatever the version.

## Songs and credits
The three official songs are charted and distributed under the free rhythm-game terms of **HARDCORE TANO\*C**:
- *Break Through Myself feat. Risa Yuzuki* — DJ Myosuke & Laur — https://youtu.be/9D8NJxSMHrk
- *Breaking Dawn feat. Itsuki Natsume* — Getty & Kobaryo — https://youtu.be/Dgs41A6VjJM
- *Make Up Your World feat. Ci-chan & Rappubito* — t+pazolite & Srav3R — https://youtu.be/oXQjnmYjFFs

The code is under the GNU GPL v3; the game's visual identity is under a separate licence
([LICENSE-ASSETS.md](LICENSE-ASSETS.md)). Community songs keep their own authors and licences, shown in the library.

## Feedback
- Bug or idea: open an issue (forms for bugs, ideas and reporting a song). Mention the version shown on the title
  screen; for a crash, attach the `.psp2dmp` file from `ux0:data/`.
- Chat and share songs: [Discord](https://discord.gg/vTJDvgJe74).
- Make your own song: [online editor](https://dancing-every-night.pages.dev/editor/) and
  [creator guide](https://dancing-every-night.pages.dev/guide.html), then send it to the
  [library](https://dancing-every-night.pages.dev/songs/).

Full list of changes: [CHANGELOG.md](CHANGELOG.md).

---

# Version française

Un jeu de rythme communautaire pour la **PS Vita** (et ton ordinateur). Les notes arrivent vers deux arcs de
cibles ; appuie sur le bon bouton en rythme, garde ton combo, vise le rang S.

**La 1.2 donne au jeu une nouvelle allure, After Hours, et apprend au générateur de chansons beaucoup de nouveaux patterns.**

## Nouveautés depuis la 1.1.0

### Une nouvelle interface
- Tous les écrans sont redessinés sur une ville de nuit : titre, menus, liste des chansons, bibliothèque, options,
  calibration, jeu, pause, chargement et résultats. Panneaux à plat, lettrage ivoire, menthe pour la sélection, lilas
  en accent.
- Nouvelle icône et nouvelle LiveArea, nouvelle musique de menu et nouveaux bruitages.
- **OPTIONS > NOTE STYLE** : CLASSIC, ORB (par défaut), ORB + SYMBOL ou GLASS.
- Sur l'écran de résultats, l'hôtesse parle d'abord, avec des sous-titres japonais, puis le rang apparaît.

### Création de chansons
- Le brouillon automatique (éditeur en ligne et `make song`) trouve la pulsation plus sûrement et utilise beaucoup de
  nouveaux patterns : doubles à hauteur égale et enchaînées, double appui, accents 3-3-2, montées vers la mesure
  suivante, réponses après un silence, scratchs plus nombreux. Ils sont décrits dans le
  [catalogue des patterns](tools/MAPPING_PATTERNS.md).
- La bibliothèque compte beaucoup de nouvelles chansons ; elles marchent aussi avec la 1.1.0.

## Téléchargement

| Système | Fichier |
|---|---|
| PS Vita | `DancingEveryNight-1.2.0.vpk` |
| Windows | `DancingEveryNight-1.2.0-windows.zip` |
| macOS (11+, Intel et Apple Silicon) | `DancingEveryNight-1.2.0-macos.zip` |
| Linux | `DancingEveryNight-1.2.0-linux.tar.gz` |

**Vita** : il faut une console avec firmware personnalisé et VitaShell ([guide](https://vita.hacks.guide)). Copie le
`.vpk` sur la console, ouvre-le dans VitaShell et appuie sur Croix pour l'installer. Depuis une version précédente, tes chansons
et tes scores sont conservés.

**Ordinateur** : rien à installer. Windows n'est pas signé (SmartScreen : *Informations complémentaires →
Exécuter quand même*) ; sur macOS, clic droit sur l'app → *Ouvrir* la première fois. Sous Linux, la LIBRARY demande
le paquet `libcurl` (`libcurl4` sous Debian et Ubuntu) ; le jeu lui-même démarre sans.

## Bon à savoir
- Les chansons officielles sont dans le jeu ; toutes les autres viennent de la bibliothèque ou d'un `.zip` que tu
  ajoutes toi-même.
- Une chanson avec vidéo est plus lourde (jusqu'à quelques dizaines de Mo) : le téléchargement est plus long sur une
  connexion lente.
- Pas encore de recherche par texte dans la bibliothèque : utilise le filtre et le tri.
- Tes sauvegardes et tes chansons restent dans `ux0:data/dancingeverynight/` sur la Vita, quelle que soit la version.

## Chansons et crédits
Les trois chansons officielles sont mappées et distribuées selon les conditions libres pour jeux de rythme de
**HARDCORE TANO\*C** (liens ci-dessus). Le code est sous GNU GPL v3 ; l'identité visuelle du jeu est sous une
licence séparée ([LICENSE-ASSETS.md](LICENSE-ASSETS.md)). Les chansons de la communauté gardent leurs auteurs et
leurs licences, affichés dans la bibliothèque.

## Retours
- Bug ou idée : ouvre une issue (formulaires pour un bug, une idée ou signaler une chanson). Indique la version
  affichée sur l'écran titre ; pour un plantage, joins le fichier `.psp2dmp` de `ux0:data/`.
- Discuter et partager des chansons : [Discord](https://discord.gg/vTJDvgJe74).
- Créer ta chanson : [éditeur en ligne](https://dancing-every-night.pages.dev/editor/) et
  [guide du créateur](https://dancing-every-night.pages.dev/guide.fr.html), puis envoie-la à la
  [bibliothèque](https://dancing-every-night.pages.dev/songs/).
