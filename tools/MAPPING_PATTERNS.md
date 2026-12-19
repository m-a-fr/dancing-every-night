# Mapper patterns

What `mapper.py` can put in a difficulty, and when. [`MAPPING_GUIDE.md`](MAPPING_GUIDE.md) explains how to work on a song; this file is the catalogue. The code is the reference: if they disagree, fix this file.

## How a bar is built

0. **Form.** The song is read in phrases of four bars. A phrase returns when its harmony, with the song's key removed,
   follows an earlier phrase and, where the voice sings in both, its melody returns at least half the time.
1. **Rhythm.** The audio decides which attacks become notes, within the limits of the difficulty.
2. **Doubles, holds, scratches.** Placed from accents, sustained voice and section starts.
3. **Gesture.** For each bar, the arranger picks who plays which button: a musical return first, then a phrase plan,
   then one of the patterns below. It never adds an attack. Notes already played on the easier difficulty keep their hand
   and button.
4. **Constraints.** A button that cannot be played is moved, or the note is dropped.
5. **Extra doubles and scratches.** Accented, isolated taps are turned into them, up to a share per level.
6. **Cleanup.** A last physical pass removes what cannot be played.

## The six buttons

| Position | Left hand (D-pad) | Right hand (face buttons) |
|---|---|---|
| top (0) | ↑ | △ |
| middle (1) | ← | ○ |
| bottom (2) | ↓ | ✕ |

"Same height" means the same row on both sides (↑ and △, ← and ○, ↓ and ✕). The **leading hand** starts the gesture.

## Gestures

Each example starts with the left hand on the top button. The real starting hand and height are drawn at random, so the same gesture also appears mirrored or upside down. Examples show eight notes (six for `turnaround`, `contour` and `orbit`), with the level side switch applied.

| Name | What the player does | Example | Levels | Needed in the bar |
|---|---|---|---|---|
| `doubletap` | Linked double tap: the same button twice, then its neighbour; the other hand takes over at the same height | ↑ ↑ ← ← ○ ○ △ △ | all | two attacks ½ to 1 beat apart, far enough for the same button |
| `jack` | Repeated button, then the other hand once | ↑ ↑ △ ↑ ↑ △ ↑ ↑ | all | |
| `jack3` | Same button three times, then the other hand | ↑ ↑ ↑ △ ↑ ↑ ↑ △ | all | |
| `jackpair` | Each hand repeats its button | ↑ ↑ △ △ ↑ ↑ △ △ | all | |
| `roll` | One hand rolls over its buttons; in longer bars the other hand takes over | ↑ ← ↓ ✕ ○ ✕ ○ ✕ | all | 3 notes |
| `handtrill` | One hand goes back and forth between two buttons | ↑ ← ↑ ← ↑ ← ↑ ← | NORMAL and up | 3 notes |
| `callresp` | One hand calls, the other answers with the same shape | ↑ ← ↑ ← ○ △ ○ △ | all | |
| `anchor` | One hand holds the same button, the other moves | ↑ ○ ↑ △ ↑ ○ ↑ ✕ | all | |
| `alternate` | Left, right, on every note, at one height | ↑ △ ↑ △ ↑ △ ↑ △ | all | |
| `sweep` | Both hands travel down (or up), changing hands at each height | ↑ △ ○ ← ↓ ✕ △ ↑ | NORMAL and up | 3 notes |
| `jump` | One hand jumps between top and bottom, the other answers | ↑ ↓ ✕ ↓ ↑ △ ↑ ↓ | HARD, EXPERT | 3 notes |
| `pedal_return` | Anchor, neighbour, anchor, then the other hand | ↑ ← ↑ △ ↑ ← ↑ △ | NORMAL and up | 4 notes |
| `relay_pair` | One call, two identical replies from the other hand, then a release | ↑ △ △ ↑ ← ○ ○ ← | all | 3 notes |
| `turnaround` | Cross over, take a short detour, come back | ↑ △ ○ ← ↑ △ | HARD, EXPERT | 5 notes |
| `oompah` | Bass on the strong beat (always the same button), the other hand plays "chords" in between | ↑ ○ ✕ ○ ↑ ✕ ○ ✕ | all | 3 notes, on a strong beat and between |
| `push_land` | An off-beat note leans into the next beat; the other hand lands on it at the same height | ↑ ↑ △ ← ○ ↓ ✕ △ | NORMAL and up | 3 notes, one off-beat note at most ¾ beat before an on-beat one |
| `tresillo` | The three 3-3-2 accents walk down or up the arc; passing notes are played at the same height and the hand changes after them | ↑ △ ○ ← ↓ ✕ | NORMAL and up | 4/4, attacks on beats 1, 2½ and 4 |
| `runup` | The other hand waits at the bottom, then one hand climbs into the next bar | ✕ ✕ ↓ ← ↑ | NORMAL and up | two or more attacks in the last 1½ beats, one on the last beat, at most ½ beat apart |
| `breath` | A group, a silence, then the other hand answers with the same shape | ↑ ← △ ○ | all | a silence of 1½ beats or more with two attacks on each side |
| `batterie` | Each instrument has its own button for the whole song: kick ↓, snare ○, hi-hat △ | ↓ △ ○ △ ↓ ↓ ○ △ | NORMAL and up | two different percussion instruments heard in the bar, at least 60 % of its attacks recognised, and the same-button gap respected |
| `deuxvoix` | The left hand plays the rhythm section (kick ↓, other drums ←); the right hand plays the voice, which follows its melody | ↓ ✕ ← △ ↓ ○ | NORMAL and up | at least two voice attacks and two drum attacks in the bar |
| `poids` | Height follows how hard each note is hit: loud at the bottom, soft at the top; hands alternate | ↓ △ ← ✕ ↑ ○ | all | 3 notes whose loudness differs by at least 35 % of the loudest |
| `clavier` | The right hand plays the melody on fixed keys: low notes at the bottom, high notes at the top, with thresholds set once for the whole song, so a note always lands on the same button | ✕ ✕ ○ △ △ ✕ | all | 3 pitched notes spanning at least two of the song's pitch thirds |
| `canon` | One hand plays a figure, the other repeats it one note later | ↓ ✕ ↑ ✕ ↑ △ | NORMAL and up | a sequence in the melody: the same interval pattern repeating every 2 or 3 notes, 5 notes or more |
| `hemiole` | Two pulses at once in 3/4: the left hand keeps the three beats, the right hand accents every 1½ beats | △ ↓ ○ ↓ | all, 3/4 songs only | an attack at 1½ beats and one on beat 2 or 3 |
| `rebond` | Gaps get shorter and shorter, and the leap gets smaller, like a bouncing ball: extremes first, then settling in the middle | ↑ ✕ ↑ ○ ← ○ | NORMAL and up | at least 4 notes with gaps shrinking by a quarter each time, never below the difficulty's minimum gap |
| `ciseaux` | The hands move in opposite directions, one up while the other goes down | ↓ △ ← ○ ↑ ✕ | NORMAL and up | 4 notes or more |
| `ouverture` | After a double, one hand walks the arc from the double's height | (double) ← ↓ ↓ | NORMAL and up | a double in the bar followed by 2 or more notes at least a same-hand gap apart, each within 1.2 beats of the last |
| `palier` | One hand walks the arc, repeating one rung at the start or at the end, then the other hand continues at the same height | ↑ ↑ ← ↓ ✕ ↓ | NORMAL and up | 4 notes whose gaps allow it, with the repeated pair far enough apart for the same button |
| `chute` | At a drop: a sweep from the top, hands crossing at each height | ↑ △ ○ ← ↓ ✕ | chosen by the music, not by the palette | the bar is at least 6 dB louder than the one before and has 3 notes or more |
| `decompte` | Just before a drop: a few regular hits at one height | ← ○ ← ○ | chosen by the music | the next bar is at least 6 dB louder, this one has 2 to 5 notes |
| `mono` | One button, one hand: the first step of a rising phrase (or the last of a falling one) | ↑ ↑ ↑ ↑ | chosen by the music | see the phrase energy rule below |
| `contour` | Buttons follow the melody: higher pitch, higher button, with one hand | ↓ ← ← ↑ ← ↓ | all | 3 pitched notes spanning at least 4 semitones |
| `orbit` | A walk around the six buttons, one neighbour at a time | △ ○ ✕ ↓ ← ↑ | NORMAL and up | 4 notes, spaced by at least the same-hand gap |
| `triolet` | Three notes per beat: hands alternate and the shape crosses the three heights | ↑ ○ ↓ △ ← ✕ | NORMAL and up | 3 notes a third of a beat apart (swung songs only) |
| `sequence` | A figure of the melody comes back one step higher or lower, and the buttons move one row with it | ← ↓ ↑ ← | NORMAL and up | an even number of pitched notes whose second half repeats the first, 1 to 7 semitones away |
| `echo` | A sound and its echoes: twice the same button, then its neighbour | ← ← ↑ | NORMAL and up | three attacks of one pitch, at most ¾ beat apart, each at least 30 % quieter than the one before |

Strong beats are beat 1, plus beat 3 in 4/4. The `contour` example is for the pitches C, E, G, high C, G, C. The `oompah` and `push_land` examples are for eight eighth notes, the `doubletap` one for eight quarter notes. The `tresillo`, `runup` and `breath` examples use their own typical rhythms. The game draws no link between the two notes of a double tap.

## Swung and triplet songs

The generator listens for where attacks fall inside the beat. When they fall at two thirds rather than halfway (swing), or at both thirds (triplets), off-beat notes are placed on those thirds instead of halves and quarters. Straight songs are unaffected.

## Level side switch

When the line passes to the other hand within one beat, the next note keeps **the same height**; heights change while one hand plays. This applies to every bar, including repeats, and again when the constraints move a note. `anchor`, `oompah`, `push_land`, `batterie`, `deuxvoix`, `poids`, `canon`, `hemiole`, `rebond` and `ciseaux` are exempt, since a height or a hand imposed by the sound, or a crossing, is what they are. Notes forced elsewhere by the limits can still cross.

## How a gesture is chosen

Every song gets its own **palette**. Base weights per level (`FEEL_SETS`) are adjusted to what the song does, then five favourites are drawn: favourites weigh ×2.2, the others ×0.6.

| The song… | Favours |
|---|---|
| has a voice that repeats notes | `doubletap`, `jack`, `jack3`, `jackpair`, `pedal_return` |
| has a moving melody | `roll`, `sweep`, `contour`, `turnaround`, `orbit`, `tresillo`, `runup` |
| trades between voice and drums | `callresp`, `relay_pair`, `push_land`, `breath` |
| has a steady kick | `anchor`, `alternate`, `oompah`, `pedal_return` |
| is in 3/4 | `oompah` |
| is slow (under 125 BPM) | `jack3`, `handtrill` |

The gestures taken from the sound (`batterie`, `deuxvoix`, `poids`, `clavier`), from music theory (`canon`, `hemiole`) and from geometry or physics (`rebond`, `ciseaux`, `ouverture`, `palier`) enter every palette with a weight comparable to the older gestures (0.9 to 1.4 against about 1). Their rarity comes from how rarely a bar has what they need, never from a boosted weight.

Then, bar by bar:

- A melody stuck on one note raises `jack`, `jack3`, `jackpair` and `anchor`; a rising or falling line raises `roll` and `sweep`.
- Just before a stronger section, `roll`, `sweep`, `handtrill` and `runup` prepare the arrival.
- `tresillo` and `breath` start with a high weight: their rhythm is not in every bar.
- The two previous gestures are strongly discouraged.
- `doubletap` starts with a high weight on every level; `anchor` with a low one.
- `alternate` and the repeated-button gestures are capped as a share of the difficulty.
- Bars with one or two notes do not use `roll`, `sweep`, `handtrill` or `jump`.

## Form: phrases, returns and continuity

Applied before a new gesture is picked, in this order.

| Pattern | When | Effect |
|---|---|---|
| Musical return | The bar belongs to a phrase that returns in the music (see step 0 above) | The buttons of the first time come back. A note at the same place takes the same button; a note in a new place takes the button of the nearest note. Needs at least 40 % of the notes at the same place |
| Variation of a return | Every third use of the same original bar | Hands swapped, height inverted, or both |
| Repeat | Same rhythm and harmony as an earlier bar | Same hands and buttons come back |
| Phrase plan | Four bars without a return: statement (bar 1), answer (bar 2), contrast (bar 3), return (bar 4) | Bar 2 answers bar 1 with swapped hands when their rhythms share 60 % of their attacks, otherwise uses the same gesture. Bar 3 picks another gesture. Bar 4 replays bar 1 (or answers bar 3) when the rhythm allows, otherwise uses the gesture of bar 1 |
| Phrase energy | Four bars whose volume climbs (or falls) steadily by 4.5 dB or more, never receding by more than 1 dB between two bars | Bars use `mono`, `handtrill`, `alternate`, `sweep` in turn (reverse when falling): the hands' complexity follows the energy |
| Drop | A bar 6 dB louder than the one before | That bar plays `chute`; the bar before plays `decompte` |
| Section width | Every section, from its volume compared with the rest of the song | Quiet sections lean on one-hand gestures (`jack`, `roll`, `handtrill`, `anchor`, `mono`…), loud ones on two-hand gestures (`alternate`, `callresp`, `ciseaux`…) |
| Melodic inversion | A return or repeat whose melody now goes the other way | Its heights are flipped |
| Approach note | The pickup just before a phrase (its last beat) | It moves to the button next to the arrival note, same hand, when the gap allows |
| Cadence | Last bar of the phrase | The last note repeats the one before |
| Section copy | A whole block of 16 beats or more returns identically | Notes mirrored left-right, scratch direction reversed |
| Continuity between difficulties | A note at the same beat exists in the easier difficulty (EASY for NORMAL, NORMAL for HARD, HARD for EXPERT) | It keeps that hand and button, so moving up a level keeps the song's shape |

The level side switch and the limits below still apply afterwards: they can change a button the form asked for.

The generator report shows, for each difficulty, how many bars return in the music and how many are played as a return,
how many shared notes kept their hand and button, and the share of each gesture.

## Doubles, holds and scratches

**Doubles** use one button per hand, **at the same height**. Only EXPERT sometimes pairs different heights (about a third of its added doubles). Two doubles at most one beat apart never jump from top to bottom.

| Level | Target share of attacks | Free time around an added double | At most per 10 s |
|---|---|---|---|
| EASY | 6 % (intense sections only) | 450 ms | |
| NORMAL | 15 % | 380 ms | 4 |
| HARD | 20 % | 250 ms | 6 |
| EXPERT | 25 % | 250 ms | 8 |

First come the section doubles (start of an intense section, then every two bars on NORMAL and HARD, every bar on EXPERT; half as often on NORMAL from 170 BPM). Then accented taps are turned into doubles until the share is reached, on the beat, or also on half beats on HARD and EXPERT. The share is a target: dense passages often leave no room, so songs usually end below it.

**Double ladder** (HARD, EXPERT): once per intense section, three accented hits at most one beat apart become three doubles that go down, up, or move one row.

**Holds** come from sustained singing (at least 2 beats on EASY, 1.5 above). On HARD and EXPERT the free hand keeps playing: at most 2 notes (HARD, one beat apart) or 3 (EXPERT, half a beat apart), otherwise the hold is shortened.

**Bass hold** (HARD, EXPERT): at a bar start of a lively section, when the harmony stays still for 3 or 4 beats while the melody moves, the left hand holds the bottom button and the right hand plays the melody over it (more notes allowed than during a sung hold). At most one every four bars.

**Release hit** (HARD, EXPERT): when a hold ends on a drum hit or a sung attack and nothing else is near, the other hand taps at the instant of the release, at the same height.

**Hold relay** (all levels): two holds that follow each other while the sung pitch changes go to alternate hands.

**Scratches** need free time on both sides. They land on section accents, then accented taps are turned into scratches.

| Level | Section scratches | Target share with the added ones | Apart | Free time before and after |
|---|---|---|---|---|
| EASY | Start of the most intense sections, at least 32 beats apart | none added | 32 beats | 450 ms |
| NORMAL | Start of intense sections | 8 % | 4 beats | 400 ms |
| HARD | Start of intense sections, then about every 16 beats | 9 %, a quarter off the beat | 2 beats | 350 ms |
| EXPERT | Same as HARD | 10 %, almost half off the beat | 1.5 beats | 300 ms |

An added off-beat scratch may remove one neighbouring tap to make room; an on-beat one never removes a note. Shares and off-beat parts are targets, rarely reached where notes are dense.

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

The final pass removes what remains unplayable: notes for a hand that is holding, notes too close to a scratch or an EXPERT double, notes placed in silence, note peaks on EASY and NORMAL, and runs longer than the HARD or EXPERT maximum where two sections meet.

## Observed, not yet in the generator

Patterns identified while studying charts and not applied today. Move each one to the sections above once it is coded and played.

| Pattern | What is missing |
|---|---|
| Visible link between the two notes of a double tap | A chart marker and its drawing in the game |
| Eighth-note double taps on fast songs | The 270 ms same-button limit forbids them above about 110 BPM |
| Denser doubles and off-beat scratches | The free-time limits leave less room than the charts studied use |
| Scratch in the phrase | A tap just before or after the scratch, often on the same button or its neighbour (`a a S b`, `a S a'`). The charts studied leave a median 250–390 ms around a scratch; the scratch free time (300–450 ms) forbids it |
| Scratch launch | A scratch, then one hand walks the arc (`S a0 a1 a2`). Same limit |
| Impact block | Doubles and a scratch in a row on a climax (`D D S`, `D S D`). Same limit, plus the free time around doubles |
| Relay after a scratch | After a scratch, the other hand takes over at the same height and repeats or walks (`a S b b`, `a S b0 b1 b2`). Same limit |

## Adding a pattern

1. Name and describe it in `FEELS`, give it weights in `FEEL_SETS`.
2. Write its sequence in `feel_template` (it chooses buttons, never timing).
3. Say what the bar must contain in `Arranger.choose_feel`.
4. Test it in `test_mapper.py`, then generate songs and read the report's "preserved gestures" count: a pattern that the constraints always deform does not work.
5. Add it here, and play it.
