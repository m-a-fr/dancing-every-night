# Mapper patterns

What `mapper.py` can put in a difficulty, and when. [`MAPPING_GUIDE.md`](MAPPING_GUIDE.md) explains how to work on a song; this file is the catalogue. The code is the reference: if they disagree, fix this file.

## How a bar is built

1. **Rhythm.** The audio decides which attacks become notes, within the limits of the difficulty.
2. **Doubles, holds, scratches.** Placed from accents, sustained voice and section starts.
3. **Gesture.** For each bar, the arranger picks who plays which button among the patterns below. It never adds an attack.
4. **Constraints.** A button that cannot be played is moved, or the note is dropped. A last physical pass cleans the result.

## The six buttons

| Position | Left hand (D-pad) | Right hand (face buttons) |
|---|---|---|
| top (0) | ↑ | △ |
| middle (1) | ← | ○ |
| bottom (2) | ↓ | ✕ |

"Same height" means the same row on both sides (↑ and △, ← and ○, ↓ and ✕). The **leading hand** starts the gesture.

## Gestures

Each example starts with the left hand on the top button. The real starting hand and height are drawn at random, so the same gesture also appears mirrored or upside down. Examples show eight notes (six for `turnaround`, `contour` and `orbit`).

| Name | What the player does | Example | Levels | Needed in the bar |
|---|---|---|---|---|
| `jack` | Repeated button, then the other hand once | ↑ ↑ ✕ ↑ ↑ ✕ ↑ ↑ | all | |
| `jack3` | Same button three times, then the other hand | ↑ ↑ ↑ ○ ↑ ↑ ↑ ○ | all | |
| `jackpair` | Each hand repeats its button | ↑ ↑ ✕ ✕ ↑ ↑ ✕ ✕ | all | |
| `roll` | One hand rolls over its buttons; in longer bars the other hand takes over | ↑ ← ↓ ○ △ ○ ✕ ○ | all | 3 notes |
| `handtrill` | One hand goes back and forth between two buttons | ↑ ← ↑ ← ↑ ← ↑ ← | NORMAL and up | 3 notes |
| `callresp` | One hand calls, the other answers in mirror | ↑ ← ↑ ← ✕ ○ ✕ ○ | all | |
| `anchor` | One hand holds the same button, the other moves | ↑ ○ ↑ △ ↑ ○ ↑ ✕ | all | |
| `alternate` | Left, right, on every note | ↑ △ ← ○ ↑ △ ← ○ | all | |
| `sweep` | Both hands travel down (or up) together, in turn | ↑ △ ← ○ ↓ ✕ ↑ △ | NORMAL and up | 3 notes |
| `jump` | One hand jumps between top and bottom, the other marks the middle | ↑ ↓ ○ ↓ ↑ ○ ↑ ↓ | HARD, EXPERT | 3 notes |
| `pedal_return` | Anchor, neighbour, anchor, then the other hand | ↑ ← ↑ ✕ ↑ ← ↑ ✕ | NORMAL and up | 4 notes |
| `relay_pair` | One call, two identical replies, then a release | ↑ ✕ ✕ ← ↑ ✕ ✕ ← | all | 3 notes |
| `turnaround` | Cross over, take a short detour, come back | ↑ ○ ✕ ← ↑ ✕ | HARD, EXPERT | 5 notes |
| `oompah` | Bass on the strong beat (always the same button), the other hand plays "chords" in between | ↑ ○ ✕ ○ ↑ ✕ ○ ✕ | all | 3 notes, on a strong beat and between |
| `push_land` | An off-beat note leans into the next beat; the other hand lands on it at the same height | ↑ ↑ △ ← ○ ↓ ✕ △ | NORMAL and up | 3 notes, one off-beat note at most ¾ beat before an on-beat one |
| `contour` | Buttons follow the melody: higher pitch, higher button, with one hand | ↓ ← ← ↑ ← ↓ | all | 3 pitched notes spanning at least 4 semitones |
| `orbit` | A walk around the six buttons, one neighbour at a time | △ ○ ✕ ↓ ← ↑ | NORMAL and up | 4 notes, spaced by at least the same-hand gap |

Strong beats are beat 1, plus beat 3 in 4/4. The `contour` example is for the pitches C, E, G, high C, G, C. `oompah` and `push_land` examples are for eight eighth notes.

## How a gesture is chosen

Every song gets its own **palette**. Base weights per level (`FEEL_SETS`) are adjusted to what the song does, then five favourites are drawn: favourites weigh ×2.2, the others ×0.6.

| The song… | Favours |
|---|---|
| has a voice that repeats notes | `jack`, `jack3`, `jackpair`, `pedal_return` |
| has a moving melody | `roll`, `sweep`, `contour`, `turnaround`, `orbit` |
| trades between voice and drums | `callresp`, `relay_pair`, `push_land` |
| has a steady kick | `anchor`, `alternate`, `oompah`, `pedal_return` |
| is in 3/4 | `oompah` |
| is slow (under 125 BPM) | `jack3`, `handtrill` |

Then, bar by bar:

- A melody stuck on one note raises the repeated-button gestures; a rising or falling line raises `roll` and `sweep`.
- Just before a stronger section, `roll`, `sweep` and `handtrill` prepare the arrival.
- The two previous gestures are strongly discouraged.
- `alternate` and the repeated-button gestures are capped as a share of the difficulty.
- Bars with one or two notes do not use `roll`, `sweep`, `handtrill` or `jump`.

## Form: repeats and answers

Applied before a new gesture is picked.

| Pattern | When | Effect |
|---|---|---|
| Repeat | Same rhythm and harmony as an earlier bar | Same hands and buttons come back |
| Variation | Every third use of that bar | Hands swapped, height inverted, or both |
| Mirrored answer | Second bar of a pair with the same rhythm (about one time in two) | Previous bar with hands swapped, sometimes height inverted too |
| Section copy | A whole section returns | Notes mirrored left-right, scratch direction reversed |
| Cadence | Every fourth bar, on a new gesture | The last note repeats the one before |

## Doubles, holds and scratches

**Doubles** use one button per hand. Pairs at the same height or close to where the hands already are come up more often, then the opposite diagonal; the two latest pairs are strongly discouraged.

| Level | Where |
|---|---|
| EASY | Start of an intense section only |
| NORMAL | Intense sections, every two bars (half as often from 170 BPM) |
| HARD | Intense sections, every two bars, at most 3 per 10 s |
| EXPERT | Intense sections, every bar, at most 4 per 10 s, 250 ms free around |

**Holds** come from sustained singing (at least 2 beats on EASY, 1.5 above). On HARD and EXPERT the free hand keeps playing: at most 2 notes (HARD, one beat apart) or 3 (EXPERT, half a beat apart), otherwise the hold is shortened.

**Scratches** land on section accents and need free time on both sides.

| Level | Where | Free time before and after |
|---|---|---|
| EASY | Start of the most intense sections, at least 32 beats apart | 450 ms |
| NORMAL | Start of intense sections | 400 ms |
| HARD | Start of intense sections, then on a strong accent about every 16 beats | 350 ms |
| EXPERT | Same as HARD | 300 ms |

The direction follows the melody (rising: counter-clockwise, falling: clockwise), else it alternates.

## Endings

| The music… | Ending |
|---|---|
| fades out | Notes thin out over two bars, then one last hold |
| rings after a final hit | Final double, final hold, or (HARD, EXPERT) a two-hand held chord |
| stops short | Final double, repeated-note run into a double, or (HARD, EXPERT) a final scratch |

## Limits that override any pattern

| Limit | EASY | NORMAL | HARD | EXPERT |
|---|---|---|---|---|
| Peak notes per second (target) | 1.0 | 1.6 | 2.6 | 3.0 |
| Aimed gap between notes | 450 ms | 230 ms | 140 ms | 100 ms |
| Same hand, other button | 900 ms | 380 ms | 250 ms | 180 ms |
| Same button again | 400 ms | 300 ms | 270 ms | 270 ms |
| Off-beat notes, at most | 0 % | 15 % | 30 % | 40 % |

The same button also needs at least 18 % of the note travel time. When a wanted button breaks a limit, the arranger tries the other hand (same height, mirrored height, middle), then the same hand on another button, then drops the note.

The final pass removes what remains unplayable: notes for a hand that is holding, notes too close to a scratch or an EXPERT double, notes placed in silence, and note peaks on EASY and NORMAL.

## Adding a pattern

1. Name and describe it in `FEELS`, give it weights in `FEEL_SETS`.
2. Write its sequence in `feel_template` (it chooses buttons, never timing).
3. Say what the bar must contain in `Arranger.choose_feel`.
4. Test it in `test_mapper.py`, then generate songs and read the report's "preserved gestures" count: a pattern that the constraints always deform does not work.
5. Add it here, and play it.
