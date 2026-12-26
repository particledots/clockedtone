#pragma once
// The factory presets: particledots' own patterns, made for Clocked Tone. They are read-only and part of the plugin.
//
// melody     as StepSequencer::serialize() writes it: note:velocity[:chance][:xRepeats][:gGate][:a = accent][:oOctave chance][:cPass/Of], r = rest
// transpose  eight intervals in semitones
// settings   "control=value; ..." with the words the window uses. A control that is not named is at its default. PLAY, SYNC and MUTE never appear.
//
// Notes in a chord preset are written with major thirds: moved to another chord and snapped to the scale (a tie goes down), every chord
// comes out as the scale's own major or minor one.
namespace FactoryPresets
{
struct Preset { const char* name; const char* melody; const char* transpose; const char* settings; };

inline constexpr Preset kAll[] = {
    // sixteen notes, no rests, a new interval after every pass; no scale: what you hear is the plain sum
    {"Rack Patch",
     "57:104,64:78,60:86,62:74,67:98,64:76,60:84,57:72,55:100,60:78,62:86,64:74,69:102,67:80,64:88,62:74",
     "0,7,5,12,7,-5,0,-7",
     "seq_gate=0.55"},

    // C, A minor, F, G: one bar each
    {"Chord Walk",
     "60:104,64:82,67:88,72:96,76:102,72:84,67:80,64:76",
     "0,-3,-7,-5,0,0,0,0",
     "seq_div=1/8; seq_gate=0.8; seq_scale=Major (Ionian); seq_root=C; tr_steps=4"},

    // A minor, D minor, G, C, F, B diminished, E minor, A minor: two bars each
    {"Falling Fifths",
     "57:104,r,64:82,69:88,r,73:96,69:80,64:76,57:98,64:80,69:86,r,76:100,73:84,r,64:76",
     "0,5,-2,3,-4,2,-5,0",
     "seq_div=1/8; seq_gate=0.7; seq_scale=Aeolian (Natural Minor); seq_root=A"},

    {"Slow Canopy",
     "57:78,r,64:68,72:62,r,67:74,69:58:70,r",
     "0,3,-2,5,0,-5,7,-3",
     "seq_div=1/4; seq_divide=2; seq_gate=0.95; seq_scale=Minor Pentatonic; seq_root=A; tr_divide=2"},

    // seven steps against one bar: together again after 7 bars, with the same interval after 56
    {"Seven Drift",
     "57:102,64:80,60:88,r,67:94,62:78,69:86",
     "0,3,5,-2,0,7,3,-4",
     "seq_gate=0.45; seq_scale=Aeolian (Natural Minor); seq_root=A; tr_moves=Own clock; tr_clock=1 bar"},

    {"Mirror Walk",
     "57:96,60:78,62:82,64:88,67:80,69:86,72:92,76:104",
     "0,2,3,5,7,5,3,-2",
     "seq_dir=Pendulum; seq_pendrep=On; seq_gate=0.6; seq_scale=Aeolian (Natural Minor); seq_root=A; tr_dir=Converge & Diverge"},

    {"Ratchet Engine",
     "45:92:a,r,45:78:x2,57:84,r,48:80:x3,45:92:a,r,52:86,45:76:x4,r,57:92:a,45:74,55:84:x2,r,48:80:x3",
     "0,3,0,5,0,-2,3,7",
     "seq_gate=0.3; seq_swing=58; seq_accent=0.25; seq_scale=Aeolian (Natural Minor); seq_root=A; tr_moves=Every N steps; tr_every=8"},

    {"Octave Rain",
     "84:92:o30,79:74:o25,r,76:80:o40,81:86:o20,72:72:o30,r,79:78:o35,88:98:o45,r,84:82:o30,76:74:o25,79:80:o40,r,81:88:o30,74:72:o20",
     "0,-5,-3,2,0,5,-2,-7",
     "seq_gate=0.35; seq_octmode=Down 1 octave; seq_scale=Major Pentatonic; seq_root=C; tr_moves=Own clock; tr_clock=2 bars"},

    {"Triplet Tide",
     "57:62,61:70,64:78,69:88,73:98,76:108,73:98,69:88,64:80,61:72,57:64,64:74",
     "0,-4,3,-2,0,5,3,-5",
     "seq_div=1/8T; seq_gate=0.6; seq_scale=Aeolian (Natural Minor); seq_root=A; tr_moves=Own clock; tr_clock=1/2"},

    // passes 1:2, 1:3 and 1:4 repeat after 12 passes; with eight intervals that makes 24 passes of two bars
    {"Long Story",
     "57:104,r,64:80,r,60:86:c2/2,r,62:80,64:76:c3/3,r,67:92,r,60:80:c1/3,57:96,r,r,55:82:c4/4,"
     "57:102,r,64:80,69:86:c2/3,r,72:82:c4/4,r,67:86,62:92,r,60:80:c1/2,r,64:90,r,59:76:c3/4,r",
     "0,3,5,-2,0,7,-4,-5",
     "seq_gate=0.55; seq_scale=Aeolian (Natural Minor); seq_root=A"},

    {"Loaded Dice",
     "57:104:95,64:80:60,60:86:45,67:92:70,57:78:35,62:86:80,69:96:55,64:76:30,55:100:90,60:80:50,64:88:65,72:98:40,57:82:75,67:78:35,62:86:60,59:74:45",
     "0,3,-2,5,0,7,-5,3",
     "seq_gate=0.5; seq_seed=23; seq_scale=Aeolian (Natural Minor); seq_root=A; tr_dir=Drunk walk"},

    {"Weather",
     "57:96,60:78,r,64:86,69:92,67:76:70,r,62:82,72:98,64:74:60,60:84,r,55:90,59:72:50,64:88,76:100:75",
     "0,2,-3,5,-5,7,3,-2",
     "seq_dir=Chance mix; seq_cw_fwd=100; seq_cw_back=80; seq_cw_pend=60; seq_cw_ping=0; seq_cw_rand=40; seq_cw_drunk=0; seq_run_min=3; seq_run_max=9; "
     "seq_gate=0.6; seq_scale=Aeolian (Natural Minor); seq_root=A; tr_dir=Random no-repeat"},
};
inline constexpr int kCount = (int) (sizeof(kAll) / sizeof(kAll[0]));
} // namespace FactoryPresets
