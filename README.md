# Clocked Tone

An AU MIDI effect for Logic Pro by particledots: two linked step sequencers. One plays a melody of up to 32 steps (shown as two rings of
eight), the other moves it up and down by up to eight intervals, and an adder sums the two. It is inspired by particledots' own Eurorack
patch (two linked sequencers, a third one transposing them, a precision adder). It is not a copy of any module and is not affiliated with
any maker.

**Status: build 1 (0.1.0). Milestone 1 is finished: tested in Logic Pro on both test Macs on 25 December 2026, no issues.**
Next is milestone 2: factory presets, saving your own presets (SAVE and the < > buttons are grey until then) and the full README.

## Use
Software Instrument track > MIDI FX slot > Audio Units > particledots > Clocked Tone. Press Play in Logic.

- **MELODY 1-8 / 9-16**: click a step for note or rest, drag it up or down (or use the wheel) for its pitch. LANE chooses what the rings
  show and edit; SHOW 17-32 reaches the other 16 steps. Double-click puts a value back.
- **TRANSPOSE**: drag a step for its interval (-24 to +24 semitones), double-click for 0.
- **MOVES ON**: the transpose sequencer goes to its next step once per melody phrase, every N melody steps, or on its own clock. DIVIDE
  slows it down further. A change is heard from the next melody note.
- **LOGIC CYCLE**: *Run on* keeps the transpose sequencer counting when Logic's cycle jumps back; *Restart* makes it follow the bar.
- **ADDER**: melody + transpose + keys = sum, snapped to the scale if one is chosen. MIDI XPOSE: the last key played shifts everything (C3 = 0).
- **SYNC** Logic: plays with Logic. Free: plays from the PLAY button at Logic's tempo; the two RETRIG buttons work here.

## How it is made
- `engine/`: plain C++, no JUCE. `StepSequencer` (the melody) and `Transposer`.
- `plugin/`: controls, MIDI, saving, window (JUCE 8.0.8).
- `tests/`: `compare_test` (transpose off and DIVIDE 1 = note for note dotriaconta-tone 0.31.1), `seq_test`, `transposer_test`,
  `plugin_test` (the real plugin with a simulated Logic), `panel_check` (the window). All run on GitHub at every push.
- The control list is fixed since build 1 (`tests/golden/control-list.txt`). New controls only go at the end, with a higher version hint.
- Codes: `aumi Cktn Pdot`, bundle `com.particledots.clockedtone`. Never change them.

## Later (ideas outside the approved plan)
- (empty)

## Where things come from
- The melody sequencer, the look and the ZOOM menu are copied from particledots' dotriaconta-tone 0.31.1
  (github.com/particledots/CHOMPI, branch wt8-plugin), whose sequencer was modelled on the CHOMPI WAVE sequencer. That repository is MIT,
  (c) 2026 CHOMPI Club: `third_party/CHOMPI-LICENSE.txt`. No CHOMPI sound engine, wavetable, name or artwork is used here.
- The step orders Drunk walk, Random no-repeat and Chance mix are particledots' own, from Unofficial Dub Stab Plaits (MIT, (c) 2026 particledots).
- Fonts: Space Grotesk and Marcellus (SIL Open Font License, `plugin/Fonts/`).
- JUCE is downloaded when building (AGPLv3 or commercial licence).
