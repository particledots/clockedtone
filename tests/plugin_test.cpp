// Drives the real plugin the way Logic does (tempo, position, time signature, play, stop, cycle, bypass, projects saved and opened)
// and looks at the MIDI that comes out.
#include "../plugin/PluginEditor.h"
#include <cstdio>
#include <map>
#include <random>
#include <thread>

static int failures = 0; static long long checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; if (failures < 40) { std::printf("  FAIL (line %d): ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } } while (0)

struct Host : juce::AudioPlayHead
{
    bool playing = false; double ppq = 0, bpm = 120; int num = 4, den = 4;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setIsPlaying(playing); i.setPpqPosition(ppq); i.setBpm(bpm); i.setTimeSignature(TimeSignature{num, den}); return i;
    }
};
struct Ev { long long t; bool on; int note, vel, ch; };

struct Rig
{
    ClockedToneProcessor p; Host h; double sr = 48000; long long t = 0; std::vector<Ev> ev; std::vector<juce::MidiMessage> other;
    explicit Rig(double rate = 48000) : sr(rate) { p.setPlayHead(&h); p.setRateAndBufferSizeDetails(sr, 512); p.prepareToPlay(sr, 512); }
    ~Rig() { p.setPlayHead(nullptr); }
    void set(const char* id, float real) { auto* r = dynamic_cast<juce::RangedAudioParameter*>(p.apvts.getParameter(id)); jassert(r); r->setValueNotifyingHost(r->convertTo0to1(real)); }
    float get(const char* id) { return p.apvts.getRawParameterValue(id)->load(); }
    void block(int n, juce::MidiBuffer in = {}, bool bypass = false)
    {
        juce::AudioBuffer<float> a(0, n);
        if (bypass) p.processBlockBypassed(a, in); else p.processBlock(a, in);
        for (const auto m : in)
        {
            CHECK(m.samplePosition >= 0 && m.samplePosition < n, "event outside its block");
            const auto x = m.getMessage();
            if (x.isNoteOnOrOff()) ev.push_back({t + m.samplePosition, x.isNoteOn(), x.getNoteNumber(), x.getVelocity(), x.getChannel()}); else other.push_back(x);
        }
        t += n; if (h.playing) h.ppq += n * h.bpm / 60.0 / sr;
    }
    void quarters(double q, int bs = 512) { long long left = std::llround(q * 60 / h.bpm * sr); while (left > 0) { const int n = (int) std::min<long long>(left, bs); block(n); left -= n; } }
    std::vector<int> notes(size_t from = 0) const { std::vector<int> v; for (auto& e : ev) if (e.on) v.push_back(e.note); return {v.begin() + (long) std::min(from, v.size()), v.end()}; }
    bool nothingLeftOn() const { std::map<int, int> n; for (auto& e : ev) { int& c = n[e.ch * 128 + e.note]; c += e.on ? 1 : -1; if (c < 0) return false; } for (auto& x : n) if (x.second != 0) return false; return true; }
};
static juce::MidiBuffer key(int note, bool on, int at = 5, int ch = 1) { juce::MidiBuffer b; b.addEvent(on ? juce::MidiMessage::noteOn(ch, note, (juce::uint8) 90) : juce::MidiMessage::noteOff(ch, note), at); return b; }
static juce::MemoryBlock save(ClockedToneProcessor& p) { juce::MemoryBlock m; p.getStateInformation(m); return m; }
static juce::String asText(const juce::MemoryBlock& m) { auto x = juce::AudioProcessor::getXmlFromBinary(m.getData(), (int) m.getSize()); return x ? x->toString() : juce::String(); }

static std::string randomPattern(std::mt19937& r)
{
    std::string s; const int len = (int) (r() % 33);
    for (int i = 0; i < len; ++i) { if (i) s += ","; if (r() % 5 == 0) { s += "r"; continue; } s += std::to_string(20 + r() % 90) + ":" + std::to_string(1 + r() % 127); if (r() % 3 == 0) s += ":x" + std::to_string(2 + r() % 7); if (r() % 4 == 0) s += ":g" + std::to_string(5 + r() % 96); if (r() % 5 == 0) s += ":a"; if (r() % 5 == 0) s += ":o" + std::to_string(1 + r() % 100); if (r() % 6 == 0) s += ":c2/3"; }
    return s;
}
static void randomise(ClockedToneProcessor& p, std::mt19937& r)
{
    for (auto* q : p.getParameters()) if (dynamic_cast<juce::RangedAudioParameter*>(q)->paramID != "seq_play") q->setValueNotifyingHost((float) (r() % 1001) / 1000.f);
    for (int s = 0; s < 16; ++s) { p.selectPatternSlot(s); p.sequencer().deserialize(randomPattern(r)); p.setSlotRepeats(s, 1 + (int) (r() % 16)); }
    for (int s = 0; s < 8; ++s) { p.selectTransposeSlot(s); for (int i = 0; i < 8; ++i) p.transposer().setInterval(i, (int) (r() % 49) - 24); }
    p.selectPatternSlot((int) (r() % 16)); p.selectTransposeSlot((int) (r() % 8));
    p.setChain(r() % 2); p.setSlotAtLoopEnd(r() % 2); p.setKeyTranspose((int) (r() % 40) - 20);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::printf("what it is\n");
    {
        Rig r;
        CHECK(r.p.isMidiEffect() && r.p.producesMidi() && r.p.acceptsMidi() && r.p.getTotalNumInputChannels() == 0 && r.p.getTotalNumOutputChannels() == 0, "a MIDI effect without audio");
        CHECK(r.p.getName() == "Clocked Tone" && r.p.isInit(), "name and a fresh start");
    }

    std::printf("a new instance: silent until Logic plays, then the starting melody, moved on once per phrase\n");
    {
        const std::vector<int> mel{57, 60, 64, 62, 60, 55, 57, 60, 64, 65, 64, 62, 60}; const int tr[] = {0, 5, 3, -2, 0, 7, 3, -5};
        std::vector<int> want; for (int ph = 0; ph < 10; ++ph) for (int n : mel) want.push_back(n + tr[ph % 8]);
        for (double rate : {44100.0, 48000.0, 96000.0})
            for (int bs : {32, 333, 512, 1024, 4096})
            {
                Rig r(rate); r.block(512); r.block(512); CHECK(r.ev.empty(), "nothing before play");
                r.h.playing = true; r.t = 0; r.quarters(40, bs);
                CHECK(r.notes() == want, "the notes of ten phrases (rate %g, block %d)", rate, bs);
                const int at[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14}; size_t k = 0; bool onTime = true;
                for (auto& e : r.ev) if (e.on) { const double q = (double) (k / 13) * 4 + at[k % 13] * 0.25; if (std::abs((double) e.t - q * 0.5 * rate) > 1.0) onTime = false; ++k; }
                CHECK(onTime, "every note within one sample of its place");
                r.h.playing = false; r.block(512); CHECK(r.nothingLeftOn(), "nothing left on after stop");
            }
    }

    std::printf("Logic's cycle: four bars round and round reach all eight transpose steps (Run on), or the first four (Restart)\n");
    for (int restart = 0; restart < 2; ++restart)
    {
        Rig r; r.set("tr_cycle", (float) restart); r.h.playing = true; std::vector<int> first;
        for (int pass = 0; pass < 4; ++pass) { r.h.ppq = 0; r.quarters(16); }
        auto v = r.notes(); for (size_t i = 0; i < v.size(); i += 13) first.push_back(v[i] - 57);
        const std::vector<int> run{0, 5, 3, -2, 0, 7, 3, -5, 0, 5, 3, -2, 0, 7, 3, -5}, re{0, 5, 3, -2, 0, 5, 3, -2, 0, 5, 3, -2, 0, 5, 3, -2};
        CHECK(first == (restart ? re : run), "cycle, restart = %d", restart);
    }

    std::printf("the controls reach the sequencers\n");
    {
        auto firsts = [](Rig& r, int perPhrase, int n) { std::vector<int> f; auto v = r.notes(); for (int i = 0; i < n && (size_t) (i * perPhrase) < v.size(); ++i) f.push_back(v[(size_t) (i * perPhrase)]); return f; };
        { Rig r; r.set("tr_moves", 2); r.set("tr_clock", 4); r.p.sequencer().deserialize("60:100"); r.h.playing = true; r.quarters(3); CHECK(firsts(r, 4, 3) == (std::vector<int>{60, 65, 63}), "own clock 1/4"); }
        { Rig r; r.set("tr_moves", 2); r.h.num = 3; r.p.sequencer().deserialize("60:100"); r.h.playing = true; r.quarters(9); CHECK(firsts(r, 12, 3) == (std::vector<int>{60, 65, 63}), "own clock 1 bar in 3/4"); }
        { Rig r; r.set("tr_moves", 1); r.set("tr_every", 5); r.p.sequencer().deserialize("60:100"); r.h.playing = true; r.quarters(4); CHECK(firsts(r, 5, 3) == (std::vector<int>{60, 65, 63}), "every 5 steps"); }
        { Rig r; r.set("tr_divide", 2); r.h.playing = true; r.quarters(16); CHECK(firsts(r, 13, 4) == (std::vector<int>{57, 57, 62, 62}), "transpose DIVIDE 2"); }
        { Rig r; r.set("seq_divide", 2); r.h.playing = true; r.quarters(8); CHECK(r.notes().size() == 13, "melody DIVIDE 2"); }
        { Rig r; r.set("tr_steps", 2); r.set("tr_dir", 1); r.h.playing = true; r.quarters(12); CHECK(firsts(r, 13, 3) == (std::vector<int>{62, 57, 62}), "transpose STEPS 2, Reverse"); }
        { Rig r; r.set("tr_on", 0); r.h.playing = true; r.quarters(8); CHECK(firsts(r, 13, 2) == (std::vector<int>{57, 57}), "transpose off"); }
        { Rig r; r.set("seq_scale", 1); r.h.playing = true; r.quarters(32); for (int n : r.notes()) CHECK(StepSequencer::inScale(n, 0, 0), "note %d is not in C major", n); }
        { Rig r; r.set("seq_sync", 0); r.quarters(1); CHECK(r.ev.empty(), "Free sync waits for PLAY"); r.set("seq_play", 1); r.quarters(4); CHECK(r.notes().size() == 13, "Free sync plays without Logic"); r.set("seq_play", 0); r.block(64); CHECK(r.nothingLeftOn(), "PLAY off"); }
    }

    std::printf("keys: MIDI XPOSE, REC, and everything else passing through\n");
    {
        Rig r; r.set("seq_xpose", 1); r.set("seq_gate", 1); r.p.sequencer().deserialize("64:100"); r.set("tr_on", 0); r.h.playing = true; r.block(512);
        const size_t before = r.ev.size();
        r.block(512, key(64, true)); r.block(512, key(64, false));
        CHECK(r.ev.size() == before, "a transposing key sends neither its note nor its note-off");
        CHECK(r.p.getKeyTranspose() == 4, "E3 = +4"); r.quarters(1); CHECK(r.notes().back() == 68, "the melody follows the key");
        r.h.playing = false; r.block(512); CHECK(r.nothingLeftOn(), "all ended");
        r.block(512, key(50, true)); r.block(512, key(50, false)); CHECK(r.notes().back() == 50 && r.nothingLeftOn(), "stopped: the key sounds and ends");
        // held across a change of the switch
        r.h.playing = true; r.block(512, key(40, true)); r.set("seq_xpose", 0); r.block(512, key(40, false)); r.set("seq_xpose", 0); r.block(512, key(41, true)); r.set("seq_xpose", 1); r.block(512, key(41, false));
        r.h.playing = false; r.block(512); CHECK(r.nothingLeftOn(), "a key held while MIDI XPOSE is switched");
    }
    {
        Rig r; juce::MidiBuffer in; in.addEvent(juce::MidiMessage::controllerEvent(3, 64, 99), 7); in.addEvent(juce::MidiMessage::pitchWheel(2, 9000), 8); r.block(512, in);
        CHECK(r.other.size() == 2 && r.other[0].getControllerValue() == 99 && r.other[1].isPitchWheel(), "controllers and bends pass through");
        r.block(512, key(72, true, 100, 5)); CHECK(r.ev.back().on && r.ev.back().note == 72 && r.ev.back().ch == 5, "played notes pass through on their own channel");
        r.p.sequencer().clear(); r.p.setSeqRecording(true); for (int n : {60, 62, 64}) { r.block(512, key(n, true)); r.block(512, key(n, false)); } r.p.setSeqRecording(false);
        CHECK(r.p.sequencer().serialize() == "60:90,62:90,64:90", "REC records: %s", r.p.sequencer().serialize().c_str());
    }

    std::printf("bypass ends a sounding note and lets keys through\n");
    {
        Rig r; r.set("seq_gate", 1); r.h.playing = true; r.block(512); CHECK(!r.nothingLeftOn(), "a note is sounding"); r.block(512, {}, true); CHECK(r.nothingLeftOn(), "bypass ends it");
        r.block(512, key(60, true), true); r.block(512, key(60, false), true); CHECK(r.notes().back() == 60 && r.nothingLeftOn(), "keys pass while bypassed"); const size_t n = r.ev.size(); r.quarters(1); CHECK(r.ev.size() > n, "and it plays on afterwards");
    }

    std::printf("projects: everything comes back, and plays the same\n");
    {
        std::mt19937 rng(42);
        for (int run = 0; run < 60; ++run)
        {
            Rig a, b; randomise(a.p, rng); a.set("seq_seed", 1 + (float) (rng() % 99)); a.set("seq_sync", 1); a.set("seq_mute", 0);
            const auto s = save(a.p); b.p.setStateInformation(s.getData(), (int) s.getSize());
            CHECK(asText(save(b.p)) == asText(s), "saved again, it is the same (run %d)", run);
            for (int i = 0; i < 16; ++i) CHECK(a.p.patternSlotHasSteps(i) == b.p.patternSlotHasSteps(i) && a.p.getSlotRepeats(i) == b.p.getSlotRepeats(i), "melody slot %d", i);
            CHECK(a.p.getTransposeSlot() == b.p.getTransposeSlot() && a.p.getPatternSlot() == b.p.getPatternSlot() && a.p.getChain() == b.p.getChain() && a.p.getKeyTranspose() == b.p.getKeyTranspose(), "slots, chain, keys");
            a.p.prepareToPlay(48000, 512); a.h.playing = b.h.playing = true; a.h.ppq = b.h.ppq = 3; a.quarters(24); b.quarters(24);
            bool same = a.ev.size() == b.ev.size(); for (size_t i = 0; same && i < a.ev.size(); ++i) same = a.ev[i].t == b.ev[i].t && a.ev[i].note == b.ev[i].note && a.ev[i].on == b.ev[i].on && a.ev[i].vel == b.ev[i].vel;
            CHECK(same, "it plays the same after being opened (run %d)", run);
            a.h.playing = b.h.playing = false; a.block(64); b.block(64); CHECK(a.nothingLeftOn() && b.nothingLeftOn(), "nothing left on");
        }
        Rig f; f.set("seq_sync", 0); f.set("seq_play", 1); const auto s = save(f.p); Rig g; g.p.setStateInformation(s.getData(), (int) s.getSize()); CHECK(g.get("seq_play") < 0.5f, "a project never starts by itself");
        // opened while a note sounds
        Rig o; o.set("seq_gate", 1); o.h.playing = true; o.block(512); o.p.setStateInformation(s.getData(), (int) s.getSize()); o.h.playing = false; o.block(512); CHECK(o.nothingLeftOn(), "opening a project ends a sounding note");
        // damaged files
        for (int run = 0; run < 300; ++run) { auto d = s; for (int i = 0; i < 12; ++i) ((char*) d.getData())[8 + rng() % (d.getSize() - 8)] = (char) (32 + rng() % 90); Rig x; x.p.setStateInformation(d.getData(), (int) (run % 3 ? d.getSize() : rng() % d.getSize())); x.h.playing = true; x.quarters(1); x.h.playing = false; x.block(64); CHECK(x.nothingLeftOn(), "damaged project"); }
        Rig z; z.p.setStateInformation("nonsense", 8); CHECK(z.p.isInit(), "nonsense is ignored");
    }

    std::printf("slots and INIT\n");
    {
        Rig r; auto& p = r.p; p.copyPatternSlot(0, 4); CHECK(p.patternSlotHasSteps(4) && !p.patternSlotHasSteps(3), "copy"); p.selectPatternSlot(4); p.sequencer().setNote(0, 80); p.selectPatternSlot(0);
        CHECK(p.sequencer().serialize() == ClockedToneProcessor::initMelody(), "slot 1 is untouched"); p.selectPatternSlot(4); CHECK(p.sequencer().serialize().substr(0, 2) == "80", "slot 5 kept its change");
        p.copyTransposeSlot(0, 2); p.selectTransposeSlot(2); p.transposer().setInterval(0, 9); p.selectTransposeSlot(0); CHECK(p.transposer().serialize() == ClockedToneProcessor::initTranspose(), "transpose slot 1 untouched"); p.selectTransposeSlot(2); CHECK(p.transposer().interval(0) == 9, "transpose slot 3 kept its change");
        p.clearTranspose(); CHECK(!p.transposeSlotUsed(2), "cleared"); r.set("seq_scale", 1); for (int k = 0; k < 50; ++k) { p.randomizeTranspose(); for (int i = 0; i < 8; ++i) CHECK(std::abs(p.transposer().interval(i)) <= 12 && StepSequencer::inScale(60 + p.transposer().interval(i), 0, 0), "random intervals of the scale"); }
        r.set("seq_gate", 0.9f); p.setKeyTranspose(3); CHECK(!p.isInit(), "changed"); p.loadInit(); CHECK(p.isInit() && p.getPatternSlot() == 4 && p.getTransposeSlot() == 2, "INIT, in the slots that are playing");
        // a queued switch waits for the end of the phrase
        Rig q; q.p.selectPatternSlot(1); q.p.sequencer().deserialize("90:100,90:100"); q.p.selectPatternSlot(0); q.p.setSlotAtLoopEnd(true); q.h.playing = true; q.quarters(1); q.p.requestPatternSlot(1); CHECK(q.p.getQueuedPatternSlot() == 1, "queued"); q.quarters(3.5); auto v = q.notes(); CHECK(v.size() == 15 && v[12] == 60 && v[13] == 95 && v[14] == 95, "switched at the phrase end, and the transpose moved on");
    }

    std::printf("everything at once: knobs, edits, slots, keys and transport at random\n");
    {
        std::mt19937 rng(7);
        for (int run = 0; run < 150; ++run)
        {
            Rig r; randomise(r.p, rng); r.h.playing = true; std::map<int, bool> held;
            for (int i = 0; i < 250; ++i)
            {
                juce::MidiBuffer in;
                switch (rng() % 14)
                {
                    case 0: case 1: { auto& ps = r.p.getParameters(); ps[(int) (rng() % (unsigned) ps.size())]->setValueNotifyingHost((float) (rng() % 101) / 100.f); break; }
                    case 2: r.p.requestPatternSlot((int) (rng() % 16)); break;          case 3: r.p.selectTransposeSlot((int) (rng() % 8)); break;
                    case 4: r.p.sequencer().toggleRest((int) (rng() % 32)); break;      case 5: r.h.playing = rng() % 4 != 0; break;
                    case 6: r.h.ppq = (double) (rng() % 64) / 4; break;                 case 7: { const int n = 30 + (int) (rng() % 60); const bool on = !held[n]; held[n] = on; in = key(n, on, (int) (rng() % 32)); break; }
                    case 8: r.p.setSeqRecording(rng() % 5 == 0); break;                 case 9: r.p.copyPatternSlot((int) (rng() % 16), (int) (rng() % 16)); break;
                    case 10: r.p.requestStep1(); r.p.transposer().requestStep1(); break; case 11: r.h.bpm = 30 + (double) (rng() % 250); break;
                    case 12: if (rng() % 6 == 0) { auto s = save(r.p); r.p.setStateInformation(s.getData(), (int) s.getSize()); } break; case 13: r.p.randomizePattern(); break;
                }
                r.block(32 + (int) (rng() % 1500), in, rng() % 15 == 0);
            }
            r.p.setSeqRecording(false); for (auto& k : held) if (k.second) r.block(64, key(k.first, false)); r.h.playing = false; r.set("seq_play", 0); r.block(64);
            CHECK(r.nothingLeftOn(), "run %d: every note-off matches a note-on and none is missing", run);
        }
    }

    std::printf("the window's side and Logic's audio side working at the same time\n");
    {
        Rig r; r.h.playing = true; std::atomic<bool> stop{false};
        std::thread audio([&] { while (!stop.load()) { r.block(128); if (r.h.ppq > 16) r.h.ppq = 0; } });
        std::mt19937 rng(3); const auto end = juce::Time::getMillisecondCounter() + 1500;
        while (juce::Time::getMillisecondCounter() < end)
        {
            r.p.requestPatternSlot((int) (rng() % 16)); r.p.setChain(rng() % 2); r.p.setSlotAtLoopEnd(rng() % 2); r.p.copyPatternSlot((int) (rng() % 16), (int) (rng() % 16)); r.p.selectTransposeSlot((int) (rng() % 8)); r.p.copyTransposeSlot((int) (rng() % 8), (int) (rng() % 8));
            r.p.sequencer().toggleRest((int) (rng() % 32)); r.p.sequencer().setNote((int) (rng() % 32), 40 + (int) (rng() % 40)); r.p.transposer().setInterval((int) (rng() % 8), (int) (rng() % 25) - 12); (void) save(r.p); (void) r.p.adder(); (void) r.p.isInit();
        }
        stop = true; audio.join(); r.h.playing = false; r.block(64); CHECK(r.nothingLeftOn(), "nothing left on");
    }
    std::printf("plugin_test: %lld checks, %d failed\n%s\n", checks, failures, failures ? "FAILED" : "PASS");
    return failures ? 1 : 0;
}
