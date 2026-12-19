# Generating song difficulties

Read this guide before generating a batch or changing `mapper.py`. The shared generator powers `make song`, the local editor and the online editor's automatic draft. Automatic output is a draft to review and play, not a finished human playtest.

## Start with the song

1. Check existing song manifests and the library for duplicates, including translated titles and alternate edits.
2. Identify the exact recording. Prefer original artist/publisher audio and original release artwork. Record source URLs and credits separately for audio, artwork and video. Public availability is not redistribution permission.
3. Measure tempo, phase and meter on that recording. Review half/double-tempo and 3/2 or 4/3 pulse aliases against the audio, especially above 200 BPM. A reference tempo alone does not establish the offset of a different upload. Review changing tempo instead of forcing one grid over a drift.
4. Describe one playable signature for the song: what repeats, what answers it, where it breathes and how it ends. Do not invent section timestamps before analysis.
5. Generate four difficulty drafts, inspect their reports, repair conflicts, validate the packages, then play them.

### Read the music before trusting the numbers

The generator measures; it does not hear. Check every song with `tools/.venv/bin/python tools/audit_song.py assets/songs/<ID> [--ref-bpm N]` after generation and before any delivery. It answers four questions in order:

1. **Tempo.** A regression of every strong attack on the written BPM/OFFSET_MS gives the real BPM (within 0.03), the drift over the song and a constant offset error. Above the thresholds in the tool, regenerate with `--bpm` / `--offset-ms` as it prints. Compare with a published tempo when one exists (`--ref-bpm`; two agreeing sources, never one blog). The relation is classified: identical, ×2 or ÷2 (pulse choice: the grid beat is an eighth or a half note), or **×3/2 / ×2/3 (ternary feel)**. Shuffle, 6/8 and 12/8 songs put the grid's eighths on the triplets, so the detected BPM is 3/2 of the published one (Comedy: 132 for 88). That is a valid representation but its whole beats are not the real beats: say so in the report and do not "correct" it. A relation that is none of these is a wrong period: stop and investigate.
2. **Phase.** Which half of the eighth grid carries the beats? The generator decides with three cues (kick, all-band energy, chord/bass attacks; `mapper.phase_cues`). A score of ±1.5 is decisive; below it the kick decides and the song is reported as ambiguous. A song reported ambiguous, or that the audit reads as "off-beat probable", needs a listen. On the 2026-11-05 batch, up to 10 of 30 songs were half a beat off because the kick alone was ambiguous; an independent beat tracker confirmed 8 of them and agreed with the new rule on every song where it was confident. A strong, clear kick on the grid beats outweighs a louder off-beat guitar (people tap to the kick), so that disagreement stays a review note, not an automatic flip.
3. **Placement.** The audit reports the share of notes on a real attack, notes placed in silence (blocking above 4 %), strong attacks left without a note in HARD/EXPERT, and holds that do not sit on a sustained sound. These are readings of the audio, not a fun score: a clean audit proves the notes are on sound, not that the phrasing is good.
4. **Physical.** Both hands, holds, doubles, scratches, runs and peaks, with the constants of `mapper.py`. `mapper.physical_pass` already removes these at generation; the audit exists to prove it.

An independent beat tracker (librosa in a scratch environment, not a dependency) is a useful second opinion on tempo and phase: remove its ~49 ms onset latency before comparing, and give it no starting tempo. Nothing replaces playing the song.

For a batch, vary musical character, not only lane names. Two button sequences with identical hand changes and repetition relationships may feel interchangeable. More catalogue entries alone are not evidence of more variety.

### Anime opening and ending sources

Prefer **AnimeThemes** over YouTube for anime OP/ED sequences. Match the song, anime, OP/ED number and entry version; a title match alone can select an unrelated theme. Prefer a clean creditless source without episode overlap when available. Download the selected reference before passing its local file to the import workflow, and retain its page and direct media URLs in the credits.

Inspect both the beginning and the end, including audio. YouTube uploads can add a channel ident, recommendation screen, spoken outro or unrelated music. Exclude those additions before rhythm analysis. Do not trim everything to 90 seconds: genuine opening lengths vary, and full songs are intentional versions rather than automatically defective TV edits. Use YouTube only when an appropriate AnimeThemes version is unavailable, with the same boundary review.

If standalone audio and video are used, measure their relative delay rather than assuming that files from the same repository start together. Apply the measured video offset and check the encoded stream's actual duration; a source can contain video-only trailing frames after its audio ends.

For a published correction, audit the exact published version. Preserve its publication ID and travel choices; increment VERSION. Keep existing placement when the musical body is unchanged, correcting the time origin and final events as needed. If the recording, timing or arrangement changes, verify alignment across the whole song before deciding whether a remap is necessary. Prepare validated updates for the existing approval workflow rather than silently replacing production files.

## Musical gestures

Every pattern with an example, its levels and the placement rules: [`MAPPING_PATTERNS.md`](MAPPING_PATTERNS.md). Update it when a pattern or a limit changes.

`feel_template` proposes hand/position sequences for attacks already selected from the audio. It does not add timing events. `Arranger.realize` may change or remove a gesture to respect the physical constraints.

| Internal name | Gesture | Musical use | Eligibility |
|---|---|---|---|
| `doubletap` | The same button twice, then its neighbour; the other hand takes over level | Paired syllables or hits | All levels, two attacks half a beat to a beat apart; counts toward the repeated-gesture cap |
| `jack`, `jack3`, `jackpair` | Repeated button, then release or relay | Repeated syllable, ostinato, repeated impact | Existing per-difficulty palettes and repeat limits |
| `anchor` | One hand returns to a fixed button while the other moves | Bass pulse and melodic reply | All levels |
| `callresp` | Compact call, mirrored reply | Musical dialogue | All levels |
| `roll`, `sweep`, `handtrill`, `jump` | Contour or local movement | Moving line, fill or transition | Existing palette and hand-spacing limits |
| `pedal_return` | A–B–A on one hand, then the other hand | Riff that leaves and returns to an anchor; not a fast same-hand stream | NORMAL/HARD/EXPERT, at least four attacks in the bar |
| `relay_pair` | One call, two identical replies from the other hand, then release | Pickup followed by repeated response; keep its repeated-button identity | All levels, at least three attacks; counts toward the repeated-gesture cap |
| `turnaround` | Cross to the other hand, take a short detour, return to the initial hand/button | A melodic turn or developed phrase; avoid applying it to every bar | HARD/EXPERT, at least five attacks |
| `oompah` | Bass: one hand on the strong beat (beat 1, and beat 3 in 4/4), always the same button; chord: the other hand between the beats, alternating two buttons | Accompaniment feel: waltz in 3/4, a regular kick in 4/4, bass-and-chord arrangements | All levels, at least three attacks, with both a strong-beat attack and an attack between beats in the bar; counts toward the repeated-gesture cap; favoured in 3/4 and with a steady kick |
| `push_land` | An off-beat note (leader hand) leans into the next beat, which the other hand lands on at the same height; other notes keep the pulse | Syncopation: anticipation of a downbeat, vocal pickups | NORMAL/HARD/EXPERT, at least three attacks and at least one off-beat attack followed within 0.75 beat by an on-beat attack; never in EASY |
| `tresillo` | 3-3-2 accents walk the arc; passing notes stay level | Syncopated hooks | NORMAL/HARD/EXPERT, 4/4 bar with attacks on beats 1, 2½ and 4 |
| `runup` | One hand climbs into the next bar while the other has waited low | Pickups and fills | NORMAL/HARD/EXPERT, a tight tail ending on the last beat |
| `breath` | Same shape on the other hand after a silence | Question and answer split by a rest | All levels, two attacks on each side of a 1½-beat silence |
| `batterie`, `deuxvoix`, `poids`, `clavier` | The button follows what is heard: instrument, source (drums or voice), loudness, absolute pitch | Drum-driven bars, voice over rhythm section, accented bars, melodies that return | NORMAL/HARD/EXPERT for the first two, all levels for the others; each needs the audio to contain what it assumes |
| `canon`, `hemiole`, `rebond`, `ciseaux` | Imitation one note later, two pulses in 3/4, a bouncing ball, hands in opposite directions | A melodic sequence, a waltz, a fill that accelerates, a contrary-motion line | See `MAPPING_PATTERNS.md` |
| `ouverture`, `palier` | A run after a double; a run with a repeated rung | Impacts followed by a line | NORMAL/HARD/EXPERT |
| `chute`, `decompte`, `mono` | Drop and its countdown; the first step of a rising phrase | Energy jumps and climbs | Chosen by the music, never by the palette |
| `contour` | One hand follows the melody: higher pitch, higher button | Singing line with a real range | All levels, at least three pitched attacks spanning 4 semitones or more |
| `orbit` | Walk around the six buttons, neighbour by neighbour | A fill or flourish | NORMAL/HARD/EXPERT, at least four attacks spaced by the same-hand gap or more |

These are possibilities, not quotas. Retain ordinary alternation or repeated notes when they fit. Do not force a new gesture into a sparse bar, or add attacks to make it fit. Inspect the report's intended-versus-preserved gesture counts: a template that is always changed by the safety rules is not a successful new feel.

The report compares exact requested hands and positions at the arrangement stage, before final cleanup. It is a diagnostic, not a fun score: a mirrored fallback can still preserve the musical feeling. Review the relationships between touches and the audio as well as the counts.

Two placement rules apply across gestures (details in `MAPPING_PATTERNS.md`): a hand change within a beat keeps the same height (`anchor`, `oompah`, `push_land` excepted), and after arrangement some accented, isolated taps become level doubles or extra scratches, up to a share per level (`DOUBLE_SHARE`, `SCRATCH_SHARE`).

- **Swing and triplets** are detected from the audio; if a song that swings comes out on straight eighths (or the reverse), say so: check by ear before shipping.
- **Bass holds, release hits and hold relays** only appear when the audio supports them; the report line "ajouts" counts them.

## Form and difficulty

- Preserve a recognizable core when the music returns. Variation is subordinate to the musical return, not obligatory every time.
- Think in phrases of four bars (statement, answer, contrast, return) rather than in isolated bars; the generator does (`MAPPING_PATTERNS.md`, Form).
- A harder difficulty develops the easier one: notes they share keep their hands and buttons.
- Check the report's `reprises`, `continuité` and `gestes` lines: a song whose returns are not played as returns, or whose gesture shares are dominated by one recent gesture, needs a look.
- Mirrored answers require matching rhythms in adjacent bars. The same number of notes alone does not establish a response.
- Keep silent bars in the phrase count. Do not bridge every empty space with extra taps.
- Choose holds from sustained lines, doubles from meaningful impacts and scratches from clear accents with free space around them.
- End according to the audio: stop, resonance or fade. Avoid a fixed final button pair.
- EASY teaches pulse and the simplest identity; NORMAL states the hook; HARD develops selected syncopations; EXPERT adds meaningful details. Do not increase difficulty by changing every button or filling every subdivision.

Rhythm-aware gestures (`oompah`, `push_land`) read the bar's attack offsets through `feel_template(..., offs, meter)`; without offsets they are not offered. Their eligibility is a property of the music in that bar, never a quota.

Keep `SIMPLE`, `VALIDATED`, hold restrictions, scratch clearance, burst limits and visual spacing in force. Add no exception merely to preserve a template. Packaging validation alone does not check every ergonomic conflict: audit both hands during holds, actual inter-onset gaps and scratch clearances too.

## Travel time is an author choice

The default remains **1500 ms for every difficulty**. Do not assign a fixed speed ladder by difficulty or derive speed mechanically from BPM or note density. First ask what changing travel time adds to the feel: momentum, anticipation, weight, or readable phrasing. Keep the default when there is no benefit to test.

Try small changes first, normally 50–150 ms from the default, and compare in play. This is an audition range, not an automatic target. EXPERT may keep the same travel time as NORMAL, or a longer one. Store the intention alongside the batch manifest and distinguish an untested intention from player-validated feedback.

```
make song SRC="your-audio.ogg" TITLE="Your song" ARTIST="Artist" \
  APPROACH="NORMAL=1450 HARD=1600"
```

Only those two difficulties change; the others keep 1500 ms. `mapper.py` and `song_import.py` also accept repeated `--approach LEVEL=MS` arguments. The editor stores travel time separately for each difficulty; empty means 1500 ms. The generator's visual same-lane gap uses the actual travel time (at least 18% of travel, and at least half a beat).

## Local delivery checklist

- Keep each song independent unless a pack was requested. Four `.chart` files and their media belong in the same song folder.
- If a video budget was requested, test the completed compressed ZIP, including audio, artwork and credits. A candidate video's size alone is insufficient. Do not include a redundant movie when the source is only a still cover.
- Follow the current shared media defaults: raw H.264 Baseline (`video.h264`), 480×272, 24 fps, 720 kb/s. Existing MPEG-1 songs remain compatible, but do not inherit an old batch's video settings accidentally.
- Retain the original-quality artwork separately and fit the game background without stretching it.
- Run `tools/audit_song.py` (tempo, phase, placement, physical; see above) and `make check MAP=...`; review tempo warnings and actual difficulty progression. Regenerate with the printed `--bpm` / `--offset-ms` when it asks, then audit again. Write what the audit could not settle (ambiguous phase, ternary feel, published tempo disagreeing) into the batch report as "to play".
- Generate individual ZIPs and the requested aggregate archive. Verify hashes and download links. Record what was tested automatically and what remains a human playtest.
- Bound parallel analysis and encoding to avoid memory pressure and thread oversubscription. Write conversions to temporary files and rename only on success; a partial media file is not a cache hit or a completed song.
- Do not publish song media or deploy to the console merely because a local batch is ready.

Regression checks: `tools/.venv/bin/python tools/test_mapper.py` and `node tools/test_editor.cjs` (the latter needs the desktop game validator). Build the desktop and Vita targets according to `AGENTS.md` after shared-tool changes. `scripts/build-editor-site.sh` copies the shared generator into the online editor build.
