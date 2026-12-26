# Changelog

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
