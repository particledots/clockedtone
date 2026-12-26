# Changelog

## 0.2.0 (build 2, milestone 2)

- Twelve factory presets, and the `<` and `>` buttons.
- SAVE for your own presets: small files on the Mac, in the same menu, for any project. Replace, delete (to the Trash) and SHOW MY PRESETS.
- A preset loads as a whole, also while playing: no note is played with half of the old and half of the new.
- `* name` shows that something has changed since; loading asks first when that would be lost. The project remembers the name.
- The full README.

The 34 controls, the names, the codes and the window's layout are those of build 1. Projects saved with build 1 open and play the same: 24 of them,
saved with the code of build 1, are compared note by note at every build.

Tested in Logic by particledots on 25 December 2026, no issues found:
- Mac: Intel Mac (macOS 12.7.8, Logic Pro 10.7.8).
- It installs over build 1, and a project saved with build 1 looks and sounds as before.
- All twelve factory presets are kept as they are. No note hangs after Stop.
- SAVE works, also typing a name with spaces, without Logic reacting to the keys. Replacing asks first.
- A saved preset is in the menu of another project and loads there. Loading asks first when there are unsaved changes, and CANCEL keeps them.
- DELETE removes the preset from the menu.

## 0.1.0 (build 1, milestone 1)

First build: the melody sequencer of dotriaconta-tone 0.31.1 (without its GRID, RING and 2 RINGS views: two rings of eight instead), the
transpose sequencer with three ways of moving on, a DIVIDE for each, the adder, 16 melody and 8 transpose pattern slots, and the complete
control list (34).

Different from dotriaconta-tone: starts on SYNC Logic with a pattern loaded; a transposing key's note-off is no longer sent; a note that is
sounding when the plugin is bypassed is ended; a trackpad moves values in small steps.

Tested in Logic by particledots on 25 December 2026, no issues found:
- Macs: M4 Mac mini (macOS Tahoe, Logic Pro 11.2.2) and Intel Mac (macOS 12.7.8, Logic Pro 10.7.8).
- It installs with the installer, the window fits the screen and looks like the approved picture.
- The melody shifts once per phrase through all eight transpose steps, and keeps going through them in a two-bar cycle (Run on).
- Every N steps, own clock, snap to scale, step editing and the melody DIVIDE work.
- A saved project comes back as it was. No note hangs after Stop or bypass.
