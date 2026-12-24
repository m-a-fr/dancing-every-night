# Dancing Every Night 1.3.0

*[Version française plus bas](#version-française)*

A community rhythm game for the **PS Vita** (and your computer). Notes fly in towards two arcs of
targets; hit the right button on the beat, keep your combo, chase the S rank.

**1.3 is about playing comfort: a playable tutorial, a smoother song list and library, ranks and favourites,
full keyboard support on PC, and a smarter song generator.**

## What's new since 1.2.0

### First night
- HOW TO PLAY is now a short tutorial you play on the real playing screen: taps, holds, doubles and scratches. Each
  note first waits on its target, then a short try in rhythm repeats until it has no MISS. Start skips it.
- Audio calibration is offered at its end, the first time. Results show how many GOOD hits were early or late.

### Songs and library
- The song list opens on the song and difficulty you last chose. Hold Up / Down to scroll faster, L / R jump a page
  (or a letter when sorted by title or artist). Triangle changes the sort: title, artist, ADDED or PLAYED.
- Best rank, Full Combo and All Perfect are kept per difficulty. Favourites: Start in the song list, Square opens them.
- The song card shows all four difficulties, the chart length and a level from 1 to 15.
- LIBRARY downloads in the background: keep browsing and queue up to 16 songs. Nothing downloads while you play.

### Fewer accidents
- Restarting a song needs Select held for one second; quitting the game, Select + Start held for one second.
- Results ignore buttons for a second and a half. Cross retries, Triangle plays the next song, Circle goes back.

### PC
- New default keys that match the six targets (E / S / X, I / K / comma, Space to scratch), by position on any layout.
  OPTIONS > KEYBOARD changes them.
- Buttons are drawn for what you play with: PlayStation, Xbox or keyboard (OPTIONS > BUTTON STYLE).
- The macOS download has a README that explains how to open the app the first time.

### Screens and sound
- Separate volumes for music, effects and the hostess voice.
- The judgment and combo no longer cover the notes; the song progress is a thin line along the top edge.
- Larger small text, aligned titles and rows, a roomier OPTIONS screen and many visual fixes.

### Song creation
- The automatic draft reads songs in phrases: a returning verse or chorus brings its buttons back. Harder difficulties
  keep the easier ones' shape. Swung and triplet songs are charted on thirds of a beat. Many new gestures and
  patterns (bass holds, release hits, echoes, triplet runs…), listed in the [pattern catalogue](tools/MAPPING_PATTERNS.md).

## Download

| System | File |
|---|---|
| PS Vita | `DancingEveryNight-1.3.0.vpk` |
| Windows | `DancingEveryNight-1.3.0-windows.zip` |
| macOS (11+, Intel and Apple Silicon) | `DancingEveryNight-1.3.0-macos.zip` |
| Linux | `DancingEveryNight-1.3.0-linux.tar.gz` |

**Vita**: you need a console with custom firmware and VitaShell ([guide](https://vita.hacks.guide)). Copy the
`.vpk` to the console, open it in VitaShell and press Cross to install. Updating from an earlier version keeps your songs
and scores.

**Computer**: nothing to install. Windows is not signed (SmartScreen: *More info → Run anyway*); macOS blocks the app the first
time because it is not notarised: the `README.txt` in the zip shows how to open it (*Open Anyway* in Privacy & Security). On Linux the LIBRARY needs the `libcurl` package (`libcurl4` on Debian and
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

**La 1.3 rend le jeu plus confortable : un tutoriel jouable, une liste de chansons et une bibliothèque plus fluides,
des rangs et des favoris, le clavier complet sur PC et un générateur de chansons plus musical.**

## Nouveautés depuis la 1.2.0

### Premiers pas
- HOW TO PLAY est maintenant un court tutoriel à jouer sur le vrai écran de jeu : appuis, notes tenues, doubles et
  scratchs. Chaque note attend d'abord sur sa cible, puis un court essai en rythme recommence jusqu'à zéro MISS.
  Start le passe.
- La calibration audio est proposée à la fin, la première fois. Les résultats indiquent les GOOD en avance et en retard.

### Chansons et bibliothèque
- La liste s'ouvre sur la dernière chanson et la dernière difficulté choisies. Haut / Bas maintenus font défiler plus
  vite, L / R sautent d'une page (ou d'une lettre en tri par titre ou artiste). Triangle change le tri : titre,
  artiste, ADDED ou PLAYED.
- Meilleur rang, Full Combo et All Perfect sont gardés par difficulté. Favoris : Start dans la liste, Carré les ouvre.
- La fiche montre les quatre difficultés, la durée et un niveau de 1 à 15.
- La LIBRARY télécharge en arrière-plan : continue à naviguer et mets jusqu'à 16 chansons en file. Rien ne se
  télécharge pendant une partie.

### Moins d'accidents
- Relancer une chanson demande Select maintenu une seconde ; quitter le jeu, Select + Start maintenus une seconde.
- Les résultats ignorent les boutons une seconde et demie. Croix rejoue, Triangle lance la chanson suivante, Rond revient.

### PC
- Nouvelles touches par défaut, calquées sur les six cibles (E / S / X, I / K / virgule, Espace pour le scratch),
  repérées par position sur tous les claviers. OPTIONS > KEYBOARD les change.
- Les boutons affichés suivent ce que tu utilises : PlayStation, Xbox ou clavier (OPTIONS > BUTTON STYLE).
- Le téléchargement macOS contient un README qui explique comment ouvrir l'app la première fois.

### Écrans et son
- Volumes séparés pour la musique, les effets et la voix de l'hôtesse.
- Le jugement et le combo ne cachent plus les notes ; la progression est une fine ligne en haut de l'écran.
- Petits textes plus grands, titres et lignes alignés, OPTIONS plus aéré et beaucoup de corrections visuelles.

### Création de chansons
- Le brouillon automatique lit les chansons par phrases : un couplet ou un refrain qui revient ramène ses boutons. Les
  difficultés plus dures gardent la forme des plus faciles. Les chansons swing et ternaires sont mappées sur des tiers
  de temps. Beaucoup de nouveaux gestes et patterns (basses tenues, frappes au relâchement, échos, triolets…),
  décrits dans le [catalogue des patterns](tools/MAPPING_PATTERNS.md).

## Téléchargement

| Système | Fichier |
|---|---|
| PS Vita | `DancingEveryNight-1.3.0.vpk` |
| Windows | `DancingEveryNight-1.3.0-windows.zip` |
| macOS (11+, Intel et Apple Silicon) | `DancingEveryNight-1.3.0-macos.zip` |
| Linux | `DancingEveryNight-1.3.0-linux.tar.gz` |

**Vita** : il faut une console avec firmware personnalisé et VitaShell ([guide](https://vita.hacks.guide)). Copie le
`.vpk` sur la console, ouvre-le dans VitaShell et appuie sur Croix pour l'installer. Depuis une version précédente, tes chansons
et tes scores sont conservés.

**Ordinateur** : rien à installer. Windows n'est pas signé (SmartScreen : *Informations complémentaires →
Exécuter quand même*) ; macOS bloque l'app la première fois car elle
n'est pas notariée : le `README.txt` du zip explique comment l'ouvrir (*Ouvrir quand même* dans Confidentialité et sécurité). Sous Linux, la LIBRARY demande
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
