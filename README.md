# Clocked Tone

An AU MIDI effect for Logic Pro by particledots: two linked step sequencers. One plays a melody of up to 32 steps, shown as two rings of
eight. The other moves that melody up and down by up to eight intervals. An adder sums the two, and the result plays any instrument in Logic.

It is inspired by particledots' own Eurorack patch: two linked sequencers making one 16-step melody, a third one transposing it, and a
precision adder summing the two. It is not a copy of any module and is not affiliated with any maker.

**Status: finished. Version 0.2.0 (build 2) was tested in Logic Pro on the Intel Mac on 25 December 2026, no issues.** Build 1 (0.1.0) was
tested on both test Macs (M4 Mac mini and Intel Mac) the same day, no issues. Projects saved with build 1 open and play the same in build 2.

Contents: [Install](#install) | [First notes](#first-notes) | [Melody](#melody) | [Transpose](#transpose) | [Adder](#adder) |
[Presets](#presets) | [What is saved where](#what-is-saved-where) | [Controls for automation](#controls-for-automation) |
[If something is not right](#if-something-is-not-right) | [How it is made](#how-it-is-made)

## Install
Needs macOS 11 or newer (Apple silicon or Intel) and Logic Pro.

1. Quit Logic. Unzip, and keep all the files together in one folder.
2. Double-click `Install-Unofficial-Plugin.command`. If macOS says it cannot be opened: System Settings (System Preferences on older
   Macs) > Privacy & Security > Open Anyway, then double-click it again.
3. Type your Mac password when it asks (nothing shows while you type) and press Return.

A newer build is installed the same way, over the old one. Your projects and presets stay.

To remove it, delete `ClockedTone.component` from `/Library/Audio/Plug-Ins/Components`.

## First notes
1. On a Software Instrument track, click the MIDI FX slot > Audio Units > particledots > Clocked Tone.
2. Press Play in Logic. The melody plays, and moves to a new interval after every phrase.
3. Press `>` at the top to go through the factory presets while it plays.

The window: melody on the left, adder in the middle, transpose on the right. ZOOM at the top right (60 to 150 %) or the bottom right corner
changes its size; this Mac remembers it. Double-click a knob to put it back to its default; click its value to type one.

## Melody

### Steps
**LANE** chooses what the two rings show and edit. **SHOW 17-32** reaches the other 16 steps; a dot on a page button means the playing step
is on that page.

| Lane | What it is | Drag up or down, or use the wheel | Click | Double-click |
|---|---|---|---|---|
| PITCH | The note (C3 = middle C). In scale steps when a scale is set | Changes the note | Note or rest | |
| PROB | The step's chance of playing | 0 to 100 % | | 100 % |
| RATCH | Repeats inside the step | x1 to x8 | | x1 |
| GATE | The step's own note length | 5 to 100 % | | Follows the GATE knob |
| ACCENT | Louder, by the ACCENT knob | | On or off | |
| OCT | The chance of an octave jump (OCT JUMP says which) | 0 to 100 % | | 0 % |
| COND | On which pass it plays: 2:3 is the 2nd of every 3 passes | ALL, 1:2 to 8:8 | | ALL |

A *pass*, or phrase, is one full trip through the melody, rests included. Clicking a step past the end makes the pattern longer.

**EDIT**: REC writes the keys you play as steps, one after the other (the sequence does not play meanwhile). REST adds a rest. DEL removes the
last step. CLEAR empties the pattern. RANDOM fills it with random notes from C3 to C5 (of the scale, if one is set) and about a quarter rests.

### Play and order
- **SYNC Logic**: plays when Logic plays, in step with its bars. **SYNC Free**: plays from the PLAY button at Logic's tempo; the two RETRIG
  buttons, which go back to step 1 at the next step, work here.
- **MUTE** silences it at once. **STEP** is the step length, 1/4 to 1/32, straight or triplet (T).
- **DIRECTION** (steps 1 to 8 as the example):

| Direction | Order |
|---|---|
| Forward, Reverse | 1 2 3 ... 8, or 8 7 6 ... 1 |
| Pendulum | There and back. With ENDS x2 the two end steps play twice |
| Random | Any step, each time |
| Converge | 1 8 2 7 3 6 4 5 |
| Diverge | 5 4 6 3 7 2 8 1 |
| Converge & Diverge | One pass of each in turn |
| Page Jump | Eight steps forward, then a jump to a random page of eight |
| Drunk walk | One step on, one step back, or the same again |
| Random no-repeat | Every step once, in a new order each time round |
| Chance mix | Runs of six orders, picked by weight. CHANCE opens the weights and the shortest and longest run |

- **OCT JUMP**: which way, and how far, a step with a chance in the OCT lane jumps.

### Patterns
- **PATTERN 1-16**: sixteen melodies in the project. The lit one plays; a dot means the slot holds a pattern. A slot holds the steps only: the
  settings are shared.
- **COPY**: press it, then the slot to copy into.
- **AT LOOP END**: a slot you click waits until the current pass has ended.
- **CHAIN**: goes through all the slots that hold a pattern. SLOT n PLAYS sets how many passes each one gets.

### Timing and chance
| Knob | What it does |
|---|---|
| STEPS | Plays only the first 1 to 32 steps. ALL = the whole pattern |
| DIVIDE | Makes every step 2 to 16 times as long |
| GATE | Note length. 100 % = up to the next note |
| SWING | Delays every second step. 50 % = straight, 66.7 % = triplet feel |
| PROB | Scales the chance of every step |
| ACCENT | How much louder an accented step is |
| SEED | RANDOM: other random choices at every start. 1 to 99: the same choices every time, so a bounce matches what you heard. Used by both sequencers |

## Transpose
Eight intervals from -24 to +24 semitones: drag a step or use the wheel, double-click for 0. A change is heard from the next melody note; a
note that is sounding keeps its pitch.

**MOVES ON** decides when it goes to its next step:
- **EACH PHRASE**: after every pass of the melody.
- **EVERY N STEPS**: after as many melody steps as the EVERY N knob says (1 to 64).
- **OWN CLOCK**: every 1/16 to 8 bars, whatever the melody does.

**DIVIDE** makes it wait 2 to 16 times as long, whichever way you chose. **STEPS** uses the first 1 to 8 intervals.

**LOGIC CYCLE** matters when Logic's cycle is on. *Run on* keeps counting when the cycle jumps back, so a two-bar cycle still goes through all
the intervals. *Restart* follows the bar position, so every round of the cycle is the same.

**ON** switches it in and out. The orders are those of the melody without Page Jump and Chance mix. **PATTERN 1-8** are eight slots that switch at
once; COPY, CLEAR and RANDOM work on them (RANDOM: -12 to +12, and only intervals of the scale if one is set).

## Adder
MELODY + TRANSPOSE + KEYS = SUM, then **SNAP TO SCALE** (28 scales, any ROOT) gives OUT, the note that goes to Logic. A note exactly between two
notes of the scale goes down. The pattern itself is never changed.

**MIDI XPOSE**: the last key you play shifts everything. C3 = 0, D3 = +2, A2 = -3. It stays until you play another key or press RESET. The key
itself is silent while the pattern runs.

Everything else you play passes through to the instrument.

## Presets
A preset holds the melody pattern and the transpose pattern that are playing, the MIDI XPOSE amount, and every setting **except PLAY, SYNC and
MUTE**. Loading one replaces the patterns in the two slots that are playing. Your other slots, CHAIN, its counts and AT LOOP END stay as they are.

- **The menu** lists INIT (the starting point), FACTORY and MY PRESETS. `<` and `>` step through all of them, round and round.
- **It loads at once**, also while playing. Pattern and settings change together. The transpose sequencer keeps its place and goes on from there;
  press Play again to start at its step 1.
- **`* name` in gold** means you have changed something since. Load the preset again to undo that.
- **It asks before you lose something**: when what is playing has changes that are not in a preset, LOAD or CANCEL. If nothing changed, it does not ask.
- **SAVE** asks for a name, with one already filled in. A name you used before asks REPLACE or CANCEL. INIT and the factory names are taken.
- **DELETE**, at the bottom of the menu, is for the preset of yours that is loaded. It goes to the Trash; what is playing does not change.
- **SHOW MY PRESETS** opens the folder in Finder. Each preset is one small file. Rename a file and the preset is renamed; copy it to the same
  folder on another Mac and it is there too: `~/Library/Application Support/particledots/ClockedTone/Presets`

With CHAIN on, the preset plays until the chain goes on to your next slot. If a track in Logic has automation for a control, Logic sets that
control again after the preset has loaded.

### Factory presets
All of them stay in C major / A minor, so you can step through them over one track.

| Preset | What it does |
|---|---|
| Rack Patch | Sixteen notes with no rests, shifted by a new interval after every pass. No scale: the plain sum |
| Chord Walk | A broken chord that walks through C, A minor, F and G, one bar each |
| Falling Fifths | Eight chords around the circle of fifths, two bars each |
| Slow Canopy | A few long pentatonic notes, shifted every second phrase. Good for pads |
| Seven Drift | A 7-step melody against a transpose that moves once a bar. In 4/4 it repeats after 56 bars |
| Mirror Walk | The melody plays forwards, then backwards; the transpose steps go inwards and out again |
| Ratchet Engine | Short accented notes with fast repeats and swing, shifted every 8 steps |
| Octave Rain | High notes that sometimes drop an octave |
| Triplet Tide | A bar of triplets, shifted every half bar |
| Long Story | All 32 steps, some of them only on every 2nd, 3rd or 4th pass. Repeats after 48 bars |
| Loaded Dice | Every step has its own chance of playing. SEED is fixed: the same every time you play from bar 1 |
| Weather | The order keeps changing between forward, backward, pendulum and random. Different every time you press Play |

## What is saved where
- **In the Logic project**: all settings, all 16 + 8 pattern slots, CHAIN and its counts, AT LOOP END, the MIDI XPOSE amount, and the name of the
  preset. A project never needs a preset's file. It never starts playing by itself because it was opened.
- **On this Mac**: your presets, and the size of the window.

## Controls for automation
Logic can automate 34 controls. The steps, the slots, CHAIN, AT LOOP END and the MIDI XPOSE amount are not among them.

- **Melody (25)**: Play, Sync, Step Length, Gate, Mute, Steps, Direction, Ends x2, Probability, Seed, Scale, Scale Root, MIDI Transpose, Swing,
  Accent, Octave Jump, six Chance Weights, Chance Shortest Run, Chance Longest Run, Divide.
- **Transpose (9)**: On, Steps, Direction, Ends x2, Moves On, Every N, Clock, Divide, Logic Cycle.

## If something is not right
| What you see | What to do |
|---|---|
| It is not in Logic's list | Logic > Settings (Preferences) > Plug-in Manager > Reset & Rescan Selection |
| PLAY and RETRIG are grey | SYNC is on Logic: use Logic's Play button. They work with SYNC on Free |
| It is silent | Is MUTE on, REC on, or an empty pattern slot chosen? |
| The notes are not the ones on the rings | The rings show the melody as written. TRANSPOSE, KEYS and SNAP TO SCALE come after it: the ADDER shows each part |
| A preset of yours is not in the menu | SHOW MY PRESETS: its file has to be in that folder and end in `.clockedtone` |

## How it is made
- `engine/`: plain C++, no JUCE. `StepSequencer` (the melody) and `Transposer`.
- `plugin/`: controls, MIDI, saving, presets, window (JUCE 8.0.8). The factory presets are in `plugin/FactoryPresets.h`, as readable text.
- `tests/`, all run on GitHub at every push:
  - `compare_test`: transpose off and DIVIDE 1 = note for note dotriaconta-tone 0.31.1. `seq_test`, `transposer_test`: the engine.
  - `plugin_test`: the real plugin with a simulated Logic. It opens 24 projects that were saved with the code of build 1 and compares every note
    (`tests/golden/build1-projects.txt`), checks what each factory preset says it does, and saves, loads, replaces and deletes presets.
  - `panel_check`: the window, its menu and its questions.
- GitHub Actions builds the universal plugin and runs Apple's validator (auval) and pluginval. Nothing has to be built by hand. To build it anyway:
  `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`
- The control list is fixed since build 1 (`tests/golden/control-list.txt`). New controls only go at the end, with a higher version hint.
- Codes: `aumi Cktn Pdot`, bundle `com.particledots.clockedtone`. Never change them.

## Later (ideas outside the approved plan)
- More factory presets, or changes to the twelve, when particledots asks for them.

## Where things come from
- The melody sequencer, the look and the ZOOM menu are copied from particledots' dotriaconta-tone 0.31.1
  (github.com/particledots/CHOMPI, branch wt8-plugin), whose sequencer was modelled on the CHOMPI WAVE sequencer. That repository is MIT,
  (c) 2026 CHOMPI Club: `third_party/CHOMPI-LICENSE.txt`. No CHOMPI sound engine, wavetable, name or artwork is used here.
- The step orders Drunk walk, Random no-repeat and Chance mix are particledots' own, from Unofficial Dub Stab Plaits (MIT, (c) 2026 particledots).
- Fonts: Space Grotesk and Marcellus (SIL Open Font License, `plugin/Fonts/`).
- JUCE is downloaded when building (AGPLv3 or commercial licence).
