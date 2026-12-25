// The transpose sequencer: when it moves on, what it adds, and that no note is ever left on. Notes come out of the real
// StepSequencer; the expected steps come from plain arithmetic written separately here.
#include "../engine/StepSequencer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <vector>

static int failures = 0; static long long checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; if (failures < 40) { std::printf("  FAIL (line %d): ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } } while (0)

struct Ev { long long t; bool on; int note; int vel; };
using V = std::vector<int>;
static std::string str(const V& v) { std::string s; for (int x : v) s += std::to_string(x) + " "; return s; }

struct Rig
{
    StepSequencer q; SeqSettings s; SeqHostInfo h;
    double sr = 48000, bpm = 120; long long t = 0; std::vector<Ev> ev;
    Rig(int steps, bool follow = true)
    {
        for (int i = 0; i < steps; ++i) q.recordNote(60, 100);
        s.play = true; s.followHost = follow; s.division = 2; s.gate = 0.5f; s.transposer.on = true; s.transposer.steps = 8;
        for (int i = 0; i < 8; ++i) q.transposer().setInterval(i, i + 1); // step n adds n, so the notes show the step: 61 = step 1
        h.hostPlaying = true; h.havePpq = true; h.bpm = bpm;
    }
    void block(int n)
    {
        static SeqEvent e[4096]; h.bpm = bpm;
        const int c = q.process(sr, n, h, s, e, 4096);
        for (int i = 0; i < c; ++i) { CHECK(e[i].offset >= 0 && e[i].offset < n, "event outside its block"); ev.push_back({t + e[i].offset, e[i].on, e[i].note, e[i].vel}); }
        t += n; h.ppq += n * bpm / 60.0 / sr;
    }
    void quarters(double x, int bs = 512) { long long left = std::llround(x * 60.0 / bpm * sr); while (left > 0) { const int n = (int) std::min<long long>(bs, left); block(n); left -= n; } }
    V steps(size_t from = 0) const { V v; for (auto& e : ev) if (e.on) v.push_back(e.note - 60); return from < v.size() ? V(v.begin() + (long) from, v.end()) : V(); }
};
static V rep(std::initializer_list<std::pair<int, int>> l) { V v; for (auto& p : l) for (int i = 0; i < p.second; ++i) v.push_back(p.first); return v; }
#define SAME(got, want) do { const V g_ = (got), w_ = (want); CHECK(g_ == w_, "got %s, expected %s", str(g_).c_str(), str(w_).c_str()); } while (0)

static long long fdiv(long long a, long long b) { return (long long) std::floor((double) a / (double) b); }

// every note has its end, nothing doubled, nothing left on once stopped
static void checkPairs(const std::vector<Ev>& ev, const char* what)
{
    int on = -1; long long last = 0; bool ok = true;
    for (auto& e : ev) { if (e.t < last) ok = false; last = e.t; if (e.on) { if (on >= 0) ok = false; on = e.note; } else { if (on != e.note) ok = false; on = -1; } }
    CHECK(ok, "%s: note-ons and note-offs do not alternate with matching pitches", what);
    CHECK(on == -1, "%s: note %d was left on", what, on);
}

int main()
{
    using T = TransposerSettings;
    std::printf("moves on once per melody phrase\n");
    { Rig r(4); r.quarters(4); SAME(r.steps(), rep({{1, 4}, {2, 4}, {3, 4}, {4, 4}})); }
    { Rig r(4); r.s.transposer.steps = 3; r.quarters(4); SAME(r.steps(), rep({{1, 4}, {2, 4}, {3, 4}, {1, 4}})); }
    { Rig r(4); r.s.transposer.divide = 2; r.quarters(4); SAME(r.steps(), rep({{1, 8}, {2, 8}})); }
    { Rig r(16); r.s.loopLen = 4; r.quarters(3); SAME(r.steps(), rep({{1, 4}, {2, 4}, {3, 4}})); }
    { Rig r(4); r.s.direction = 2; r.quarters(3); SAME(r.steps(), rep({{1, 6}, {2, 6}})); }                       // pendulum: 6 steps a phrase
    { Rig r(4); r.s.direction = 2; r.s.pendRepeat = true; r.quarters(4); SAME(r.steps(), rep({{1, 8}, {2, 8}})); }
    { Rig r(0); for (int i = 0; i < 4; ++i) { if (i == 0 || i == 3) r.q.addRest(); else r.q.recordNote(60, 100); } r.quarters(3); SAME(r.steps(), rep({{1, 2}, {2, 2}, {3, 2}})); } // rests count

    std::printf("moves on every N melody steps\n");
    { Rig r(4); r.s.transposer.moves = T::Steps; r.s.transposer.everySteps = 3; r.quarters(3); SAME(r.steps(), rep({{1, 3}, {2, 3}, {3, 3}, {4, 3}})); }
    { Rig r(4); r.s.transposer.moves = T::Steps; r.s.transposer.everySteps = 1; r.quarters(2.5); SAME(r.steps(), (V{1, 2, 3, 4, 5, 6, 7, 8, 1, 2})); }
    { Rig r(4); r.s.transposer.moves = T::Steps; r.s.transposer.everySteps = 2; r.s.transposer.divide = 3; r.quarters(3); SAME(r.steps(), rep({{1, 6}, {2, 6}})); }

    std::printf("its own clock\n");
    { Rig r(3); r.s.transposer.moves = T::Clock; r.s.transposer.clock = 4; r.quarters(3); SAME(r.steps(), rep({{1, 4}, {2, 4}, {3, 4}})); }                  // 1/4
    { Rig r(3); r.s.transposer.moves = T::Clock; r.s.transposer.clock = 1; r.quarters(2); SAME(r.steps(), (V{1, 1, 2, 3, 4, 4, 5, 6})); }                     // 1/8T against 1/16
    { Rig r(3); r.s.transposer.moves = T::Clock; r.s.transposer.clock = 6; r.quarters(8); SAME(r.steps(), rep({{1, 16}, {2, 16}})); }                       // 1 bar
    { Rig r(3); r.h.quartersPerBar = 3; r.s.transposer.moves = T::Clock; r.s.transposer.clock = 6; r.quarters(6); SAME(r.steps(), rep({{1, 12}, {2, 12}})); } // 1 bar of 3/4
    { Rig r(3); r.s.transposer.moves = T::Clock; r.s.transposer.clock = 2; r.s.transposer.divide = 3; r.quarters(3); SAME(r.steps(), rep({{1, 6}, {2, 6}})); }
    { Rig r(4); r.s.divide = 4; r.s.transposer.moves = T::Clock; r.s.transposer.clock = 0; r.quarters(4); SAME(r.steps(), (V{1, 5, 1, 5})); }              // clock faster than the melody
    { Rig r(4); r.s.divide = 3; r.quarters(12); SAME(r.steps(), rep({{1, 4}, {2, 4}, {3, 4}, {4, 4}})); CHECK(r.ev[2].t == 18000, "melody DIVIDE 3 at 1/16 is 18000 samples, got %lld", r.ev[2].t); }

    std::printf("a sounding note and its repeats keep their pitch\n");
    {
        Rig r(1); r.s.divide = 4; r.s.gate = 1.f; r.q.setRatchet(0, 4); r.s.transposer.moves = T::Clock; r.s.transposer.clock = 0;
        r.quarters(2); SAME(r.steps(), rep({{1, 4}, {5, 4}}));
    }

    std::printf("starting in the middle of a song gives the step that playing up to there gives\n");
    for (int moves = 0; moves < 3; ++moves)
        for (int div : {1, 3})
        {
            Rig a(5); a.s.transposer.moves = moves; a.s.transposer.divide = div; a.s.transposer.everySteps = 7; a.s.transposer.clock = 3; a.quarters(40);
            Rig b(5); b.s.transposer = a.s.transposer; b.h.ppq = 13.0; b.quarters(27);
            SAME(b.steps(), a.steps(52));
            Rig c(5); c.s.transposer = a.s.transposer; c.h.ppq = -4.0; c.quarters(44); // a count-in before bar 1
            SAME(c.steps(16), a.steps());
        }

    std::printf("Logic's cycle: Run on keeps counting, Restart follows the bar; also when a block ends a hair past the cycle\n");
    for (int bs : {64, 441, 512, 1024, 997})
        for (double over : {0.0, 1e-9, 2e-5, 4e-5, -2e-5})
            for (int moves = 0; moves < 3; ++moves)
            {
                Rig r(4); r.s.transposer.moves = moves; r.s.transposer.everySteps = 4; r.s.transposer.clock = 4;
                Rig z(4); z.s.transposer = r.s.transposer; z.s.transposer.runOn = false;
                for (Rig* p : {&r, &z})
                    for (int pass = 0; pass < 40; ++pass) { p->h.ppq = 0; p->quarters(2 + over, bs); }
                // one step number per phrase of four notes (a step at the very end may be sounded twice, a sample apart)
                auto perBeat = [](const Rig& q) { V all, v; long long last = -100; for (auto& e : q.ev) if (e.on) { if (e.t - last < 50) all.pop_back(); last = e.t; all.push_back(e.note - 60); } for (size_t i = 0; i < all.size(); i += 4) v.push_back(all[i]); return v; };
                V want, wantR; for (int i = 0; i < 80; ++i) { want.push_back(i % 8 + 1); wantR.push_back(i % 2 + 1); }
                V got = perBeat(r), gotR = perBeat(z);
                got.resize(80); gotR.resize(80);
                CHECK(got == want, "Run on, moves %d, block %d, over %g: %s", moves, bs, over, str(got).c_str());
                CHECK(gotR == wantR, "Restart, moves %d, block %d, over %g: %s", moves, bs, over, str(gotR).c_str());
            }
    {   // a forward jump follows the position again
        Rig r(4); r.quarters(2); r.h.ppq = 5; r.quarters(1); SAME(r.steps(), rep({{1, 4}, {2, 4}, {6, 4}}));
    }

    std::printf("changing knobs while playing never makes it leap\n");
    {
        std::mt19937 rng(5);
        auto n = [&](int lo, int hi) { return lo + (int) (rng() % (unsigned) (hi - lo + 1)); };
        int big = 0;
        for (int run = 0; run < 300; ++run)
        {
            Rig r(n(1, 32)); r.s.transposer.moves = n(0, 1); r.h.ppq = n(0, 200); int before = 0;
            for (int i = 0; i < 60; ++i)
            {
                const int w = n(0, 4);
                if (w == 0) r.s.transposer.everySteps = n(1, 64); else if (w == 1) r.s.transposer.divide = n(1, 16); else if (w == 2) r.s.loopLen = n(0, 32); else if (w == 3) r.s.transposer.moves = n(0, 1);
                r.block(6000);
                const int now = r.q.transposer().playingStep();
                if (i > 0 && now != before && now != (before + 1) % 8) ++big;
                before = now;
            }
        }
        CHECK(big == 0, "%d leaps", big);
        Rig r(4); r.s.transposer.moves = T::Clock; r.s.transposer.clock = 0; r.quarters(5); // step 4 (20 ticks)
        const int a = r.q.transposer().playingStep(); r.s.transposer.clock = 9; r.block(6000);
        CHECK(r.q.transposer().playingStep() == a, "a longer clock goes on from the same step");
    }

    std::printf("RETRIG, slots and chains\n");
    {
        Rig r(4, false); r.quarters(2.5); r.q.transposer().requestStep1(); r.quarters(1); SAME(r.steps(), rep({{1, 4}, {2, 4}, {3, 2}, {1, 2}, {2, 2}}));
        Rig c(4, false); c.s.transposer.moves = T::Clock; c.s.transposer.clock = 4; c.quarters(1.5); c.q.transposer().requestStep1(); c.quarters(2); SAME(c.steps(), rep({{1, 4}, {2, 2}, {1, 4}, {2, 4}}));
        Rig f(4, true); f.quarters(1.5); f.q.transposer().requestStep1(); f.quarters(1); SAME(f.steps(), rep({{1, 4}, {2, 4}, {3, 2}})); // Logic sync: ignored
        Rig m(4, false); m.quarters(1.5); m.q.requestStep1(); m.quarters(1.5); SAME(m.steps(), rep({{1, 4}, {2, 2}, {3, 4}, {4, 2}})); // the melody's RETRIG begins a new phrase
        // a click on another melody slot (Free sync): the melody starts over, the transposer goes on
        Rig s(4, false); s.s.transposer.moves = T::Clock; s.s.transposer.clock = 4; s.quarters(2); s.q.deserialize("60:100,60:100"); s.q.restart(); s.q.restart(); s.quarters(2);
        SAME(s.steps(), rep({{1, 4}, {2, 4}, {3, 4}, {4, 4}}));
        // a chain of slots with 2 and 3 steps: every pass is a phrase
        Rig k(0); std::string bank[16]; k.q.deserialize("60:100,60:100"); bank[1] = "60:100,60:100,60:100"; k.q.setChainBank(bank, 0); k.q.setChain(true); k.quarters(2.5);
        SAME(k.steps(), rep({{1, 2}, {2, 3}, {3, 2}, {4, 3}}));
        // stopping and starting in Free sync starts from step 1
        Rig p(4, false); p.quarters(1.5); p.s.play = false; p.block(512); CHECK(p.q.transposer().playingStep() == -1, "no light when stopped"); p.s.play = true; p.quarters(1.25);
        SAME(p.steps(6), rep({{1, 4}, {2, 1}}));
    }

    std::printf("the sum: transpose, keys, octave jump, then the scale\n");
    {
        Rig r(0); r.q.recordNote(65, 100); r.q.transposer().setInterval(0, 3); r.s.scale = 0; r.s.root = 0; r.block(100);
        CHECK(r.ev[0].note == 67, "F3 + 3 = G#3 snaps to G3 in C major, got %d", r.ev[0].note);
        auto a = r.q.adder(); CHECK(a.valid && a.sounding && a.melody == 65 && a.transpose == 3 && a.keys == 0 && a.sum == 68 && a.out == 67, "read-out");
        Rig k(0); k.q.recordNote(60, 100); k.q.setOctChance(0, 100); k.s.transpose = -5; k.q.transposer().setInterval(0, -24); k.block(100);
        a = k.q.adder(); CHECK(k.ev[0].note == 43 && a.melody == 72 && a.transpose == -24 && a.keys == -5 && a.sum == 43 && a.out == 43, "octave jump and keys: %d", k.ev[0].note);
        Rig hi(0); hi.q.recordNote(120, 100); hi.q.transposer().setInterval(0, 24); hi.block(100); CHECK(hi.ev[0].note == 127, "kept inside the MIDI range");
        Rig off(4); off.s.transposer.on = false; off.quarters(2); SAME(off.steps(), rep({{0, 8}})); CHECK(off.q.transposer().playingStep() == 1, "switched off it still counts");
    }
    {
        Transposer t; t.deserialize("0,5,3,-2,0,7,3,-5"); CHECK(t.serialize() == "0,5,3,-2,0,7,3,-5", "text form");
        t.deserialize("99,-99,x,,7"); CHECK(t.serialize() == "24,-24,0,0,7,0,0,0", "damaged text: %s", t.serialize().c_str());
        t.deserialize(""); CHECK(t.serialize() == "0,0,0,0,0,0,0,0", "empty text");
    }

    std::printf("against plain arithmetic: random settings, linear play\n");
    {
        std::mt19937 rng(77);
        auto n = [&](int lo, int hi) { return lo + (int) (rng() % (unsigned) (hi - lo + 1)); };
        for (int run = 0; run < 3000; ++run)
        {
            Rig r(n(1, 32)); auto& t = r.s.transposer; r.bpm = n(40, 240); r.sr = n(0, 1) ? 44100 : 48000;
            r.s.division = n(0, 7); r.s.divide = n(0, 1) ? 1 : n(1, 16); r.s.swing = n(0, 1) ? 50.f : (float) n(50, 75); r.s.loopLen = n(0, 32); r.s.direction = n(0, 10); r.s.pendRepeat = n(0, 1); r.s.seed = 1;
            t.steps = n(1, 8); t.moves = n(0, 2); t.everySteps = n(1, 64); t.clock = n(0, 9); t.divide = n(0, 1) ? 1 : n(1, 16); r.h.quartersPerBar = n(0, 2) ? 4 : 3.5;
            r.h.ppq = n(-8, 60); const double start = r.h.ppq;
            const double len = StepSequencer::divisionQuarterNotes(r.s.division) * r.s.divide, late = (r.s.swing - 50.0) / 50.0 * len;
            const int L = r.s.loopLen ? std::min(r.s.loopLen, r.q.length()) : r.q.length();
            const long long phrase = r.s.direction == 2 && L > 1 ? (r.s.pendRepeat ? 2 * L : 2 * L - 2) : L;
            const double span = std::min(60.0, len * 40);
            r.quarters(span, n(16, 1500));
            V want;
            for (long long k = (long long) std::floor(start / len) - 1;; ++k)
            {
                const double at = (double) k * len + ((k % 2 != 0) ? late : 0.0);
                if (at < start - 1e-7) continue;
                if (at >= start + span - 1e-3) break;
                const long long tick = t.moves == T::Phrase ? fdiv(fdiv(k, phrase), t.divide) : t.moves == T::Steps ? fdiv(k, (long long) t.everySteps * t.divide)
                                     : (long long) std::floor((at + 5e-5) / (t.divide * Transposer::clockQuarterNotes(t.clock, r.h.quartersPerBar)));
                want.push_back((int) (((tick % t.steps) + t.steps) % t.steps) + 1);
            }
            V got = r.steps(); if (got.size() > want.size()) got.resize(want.size());
            CHECK(want.size() < 2 || got == want, "run %d (moves %d): got %s, expected %s", run, t.moves, str(got).c_str(), str(want).c_str());
        }
    }

    std::printf("every order stays inside 1..STEPS; with a SEED it repeats; the same at any block size\n");
    {
        std::mt19937 rng(9);
        auto n = [&](int lo, int hi) { return lo + (int) (rng() % (unsigned) (hi - lo + 1)); };
        for (int run = 0; run < 1500; ++run)
        {
            Rig a(n(1, 16)), b(0); auto& t = a.s.transposer; t.order = n(0, 8); t.steps = n(1, 8); t.endsTwice = n(0, 1); t.moves = n(0, 2); t.everySteps = n(1, 6); t.clock = n(0, 6); t.divide = n(1, 4); t.runOn = n(0, 1);
            a.s.seed = n(1, 99); a.s.swing = (float) n(50, 75); a.s.direction = n(0, 10); a.bpm = n(60, 200); for (int i = 0; i < 6; ++i) { a.q.setRatchet(n(0, 15), n(1, 8)); a.q.setProb(n(0, 15), n(0, 100)); }
            b.q.deserialize(a.q.serialize()); b.s = a.s; b.bpm = a.bpm;
            const int bs = n(1, 2000);
            for (int pass = 0; pass < 3; ++pass) { a.h.ppq = b.h.ppq = 1.0; a.quarters(6, 512); b.quarters(6, bs); }
            bool same = a.ev.size() == b.ev.size(), inside = true;
            for (size_t i = 0; same && i < a.ev.size(); ++i) same = a.ev[i].on == b.ev[i].on && a.ev[i].note == b.ev[i].note && std::llabs(a.ev[i].t - b.ev[i].t) <= 1;
            for (int v : a.steps()) if (v < 1 || v > t.steps) inside = false;
            CHECK(same, "run %d: block size %d gives other notes", run, bs); CHECK(inside, "run %d: a step outside 1..%d", run, t.steps);
        }
        Rig r(1); r.s.transposer.order = 8; r.quarters(16); V v = r.steps(); // Random no-repeat, SEED off, a cycle in the middle
        for (size_t i = 0; i + 8 <= v.size(); i += 8) { V w(v.begin() + (long) i, v.begin() + (long) i + 8); std::sort(w.begin(), w.end()); SAME(w, (V{1, 2, 3, 4, 5, 6, 7, 8})); }
        Rig c(1); c.s.transposer.order = 8; for (int p = 0; p < 16; ++p) { c.h.ppq = 0; c.quarters(1); } v = c.steps();
        for (size_t i = 0; i + 8 <= v.size(); i += 8) { V w(v.begin() + (long) i, v.begin() + (long) i + 8); std::sort(w.begin(), w.end()); SAME(w, (V{1, 2, 3, 4, 5, 6, 7, 8})); }
    }

    std::printf("the light of its own clock moves between slow melody steps\n");
    { Rig r(1); r.s.divide = 16; r.s.transposer.moves = T::Clock; r.s.transposer.clock = 4; V v; for (int i = 0; i < 4; ++i) { r.block(24000 - 100); v.push_back(r.q.transposer().playingStep()); r.block(100); } SAME(v, (V{0, 1, 2, 3})); }

    std::printf("no stuck notes: everything changed at random while playing, then stopped\n");
    {
        std::mt19937 rng(123);
        auto n = [&](int lo, int hi) { return lo + (int) (rng() % (unsigned) (hi - lo + 1)); };
        for (int run = 0; run < 2000; ++run)
        {
            Rig r(n(1, 32), n(0, 1)); std::string bank[16]; bank[3] = "60:100:x4,r,62:90"; bank[7] = "r,64:100:g100"; r.q.setChainBank(bank, 0);
            for (int i = 0; i < 120; ++i)
            {
                auto& t = r.s.transposer;
                switch (n(0, 24))
                {
                    case 0: r.s.divide = n(1, 16); break;           case 1: t.divide = n(1, 16); break;       case 2: t.moves = n(0, 2); break;
                    case 3: t.clock = n(0, 9); break;               case 4: t.everySteps = n(1, 64); break;   case 5: t.on = n(0, 1); break;
                    case 6: t.order = n(0, 8); break;               case 7: r.q.transposer().setInterval(n(0, 7), n(-24, 24)); break;
                    case 8: r.s.scale = n(-1, 27); r.s.root = n(0, 11); break; case 9: r.s.transpose = n(-60, 60); break;
                    case 10: r.s.mute = !r.s.mute; break;           case 11: r.h.ppq = n(0, 16); break;       case 12: r.bpm = n(30, 300); break;
                    case 13: r.s.play = r.h.hostPlaying = n(0, 3) != 0; break; case 14: r.q.setChain(n(0, 1)); break; case 15: r.q.queueSwitch(bank[3], 3); break;
                    case 16: r.q.deserialize(bank[7]); r.q.restart(); break; case 17: r.q.requestStep1(); break; case 18: r.q.transposer().requestStep1(); break;
                    case 19: r.s.gate = (float) n(5, 100) / 100.f; break; case 20: r.s.recording = n(0, 3) == 0; break; case 21: r.q.setRatchet(n(0, 31), n(1, 8)); break;
                    case 22: t.runOn = n(0, 1); break;              case 23: r.s.followHost = n(0, 1); break; case 24: r.q.resetTransport(); break;
                }
                r.block(n(1, 3000));
            }
            r.s.play = false; r.h.hostPlaying = false; r.block(64);
            checkPairs(r.ev, "random run");
        }
    }
    std::printf("transposer_test: %lld checks, %d failed\n%s\n", checks, failures, failures ? "FAILED" : "PASS");
    return failures ? 1 : 0;
}
