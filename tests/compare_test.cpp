// Clocked Tone with the transposer off and DIVIDE at 1 against an untouched copy of dotriaconta-tone 0.31.1's sequencer
// (tests/reference): random patterns, settings, tempos, block sizes, cycle jumps, slot switches and chains must give the same events.
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>
#include "../engine/StepSequencer.h"
namespace ref
{
#include "reference/StepSequencer.h"
#include "reference/StepSequencer.cpp"
}

static std::mt19937_64 rng(20261225);
static int rnd(int lo, int hi) { return lo + (int) (rng() % (uint64_t) (hi - lo + 1)); }

template <class S> void settings(S& s, uint64_t seed, bool follow)
{
    std::mt19937_64 r(seed);
    auto n = [&](int lo, int hi) { return lo + (int) (r() % (uint64_t) (hi - lo + 1)); };
    s.play = true; s.followHost = follow; s.division = n(0, 7); s.gate = n(5, 100) / 100.f; s.mute = n(0, 19) == 0; s.loopLen = n(0, 1) ? 0 : n(1, 32);
    s.direction = n(0, 10); s.pendRepeat = n(0, 1); s.prob = n(0, 2) ? 1.f : n(0, 100) / 100.f; s.seed = n(1, 99);
    s.scale = n(-1, 27); s.root = n(0, 11); s.transpose = n(0, 2) ? 0 : n(-30, 30); s.swing = n(0, 1) ? 50.f : n(50, 75); s.accent = n(0, 100) / 100.f; s.octMode = n(0, 5);
    for (int& w : s.chance.weight) w = n(0, 100);
    s.chance.runMin = n(1, 32); s.chance.runMax = n(1, 32);
}

static std::string pattern()
{
    std::string t;
    const int len = rnd(0, 9) == 0 ? 0 : rnd(1, 32);
    for (int i = 0; i < len; ++i)
    {
        if (i) t += ',';
        if (rnd(0, 4) == 0) { t += "r"; continue; }
        t += std::to_string(rnd(0, 127)) + ":" + std::to_string(rnd(1, 127));
        if (rnd(0, 3) == 0) t += ":" + std::to_string(rnd(0, 100));
        if (rnd(0, 3) == 0) t += ":x" + std::to_string(rnd(1, 8));
        if (rnd(0, 3) == 0) t += ":g" + std::to_string(rnd(5, 100));
        if (rnd(0, 3) == 0) t += ":a";
        if (rnd(0, 3) == 0) t += ":o" + std::to_string(rnd(0, 100));
        if (rnd(0, 3) == 0) { const int b = rnd(2, 8); t += ":c" + std::to_string(rnd(1, b)) + "/" + std::to_string(b); }
    }
    return t;
}

int main()
{
    long long events = 0, blocks = 0;
    int bad = 0;
    for (int run = 0; run < 6000 && bad < 5; ++run)
    {
        StepSequencer a; ref::StepSequencer b;
        const bool follow = rnd(0, 1);
        uint64_t setSeed = rng();
        SeqSettings sa; ref::SeqSettings sb;
        settings(sa, setSeed, follow); settings(sb, setSeed, follow);
        const std::string p = pattern();
        a.deserialize(p); b.deserialize(p);
        std::string bank[16];
        for (auto& t : bank) if (rnd(0, 2) == 0) t = pattern();
        a.setChainBank(bank, 0); b.setChainBank(bank, 0);
        const bool chain = rnd(0, 2) == 0;
        a.setChain(chain); b.setChain(chain);
        for (int i = 0; i < 16; ++i) { const int n = rnd(1, 3); a.setChainRepeat(i, n); b.setChainRepeat(i, n); }
        const double sr = rnd(0, 1) ? 44100 : 48000;
        double bpm = rnd(40, 240), ppq = follow ? rnd(-8, 40) + rnd(0, 3) * 0.25 : 0.0;
        for (int k = 0; k < 150 && bad < 5; ++k)
        {
            const int n = rnd(0, 3) ? 512 : rnd(1, 2048);
            if (rnd(0, 40) == 0) ppq = rnd(-4, 32);                       // a jump
            if (rnd(0, 60) == 0) bpm = rnd(40, 240);
            if (rnd(0, 60) == 0) { a.requestStep1(); b.requestStep1(); }
            if (rnd(0, 60) == 0) { const auto t = pattern(); const int sl = rnd(0, 15); a.queueSwitch(t, sl); b.queueSwitch(t, sl); }
            if (rnd(0, 80) == 0) { const auto t = pattern(); a.deserialize(t); b.deserialize(t); a.restart(); b.restart(); }
            if (rnd(0, 80) == 0) { setSeed = rng(); settings(sa, setSeed, follow); settings(sb, setSeed, follow); }
            const bool playing = rnd(0, 50) != 0;
            sa.play = sb.play = playing;
            if (rnd(0, 20) == 0) { std::string l1, l2, t1[16], t2[16]; int s1 = 0, s2 = 0; a.takeSwitchAll(&l1, t1, s1, false); b.takeSwitchAll(&l2, t2, s2, false); if (l1 != l2 || s1 != s2) { ++bad; printf("FAIL slot state differs, run %d\n", run); } }
            SeqHostInfo ha; ref::SeqHostInfo hb;
            ha.hostPlaying = hb.hostPlaying = playing; ha.havePpq = hb.havePpq = true; ha.ppq = hb.ppq = ppq; ha.bpm = hb.bpm = bpm;
            // the transposer's own settings are moved about as well: switched off, they must not matter
            sa.transposer.moves = rnd(0, 2); sa.transposer.divide = rnd(1, 16); a.transposer().setInterval(rnd(0, 7), rnd(-24, 24));
            static SeqEvent ea[4096]; static ref::SeqEvent eb[4096];
            const int na = a.process(sr, n, ha, sa, ea, 4096), nb = b.process(sr, n, hb, sb, eb, 4096);
            bool same = na == nb;
            for (int i = 0; i < na && same; ++i) same = ea[i].offset == eb[i].offset && ea[i].on == eb[i].on && ea[i].note == eb[i].note && ea[i].vel == eb[i].vel;
            if (!same) { ++bad; printf("FAIL run %d block %d: %d events against %d\n", run, k, na, nb); break; }
            events += na; ++blocks;
            ppq += n * bpm / 60.0 / sr;
        }
    }
    printf("compare_test: %lld events in %lld blocks compared with dotriaconta-tone 0.31.1\n%s\n", events, blocks, bad ? "FAILED" : "PASS");
    return bad ? 1 : 0;
}
