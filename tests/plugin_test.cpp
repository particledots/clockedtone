// Drives the real plugin the way Logic does (tempo, position, time signature, play, stop, cycle, bypass, projects saved and opened)
// and looks at the MIDI that comes out.
#include "../plugin/PluginEditor.h"
#include "../plugin/FactoryPresets.h"
#include <cstdio>
#include <map>
#include <random>
#include <set>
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

// ---- projects saved by build 1 (0.1.0) and the notes it played from them: tests/golden/build1-projects.txt ----
// The file was written by this same function compiled with the code of build 1 (commit ef0bc81): plugin_test --write-build1 FILE
static void playBuild1(Rig& r, bool freeSync)
{
    if (freeSync) r.set("seq_play", 1);
    r.h.playing = true; r.h.bpm = 113; r.h.ppq = 3; r.quarters(9, 500); r.h.ppq = 1; r.quarters(7, 500); // (a cycle jump on the way)
    r.h.playing = false; if (freeSync) r.set("seq_play", 0); r.block(64);
}
static void writeBuild1(const juce::File& f)
{
    juce::String s; std::mt19937 rng(2026);
    for (int run = 0; run < 24; ++run)
    {
        Rig a; const bool freeSync = run % 6 == 5;
        if (run > 0) { randomise(a.p, rng); a.set("seq_seed", 1 + (float) (rng() % 99)); a.set("seq_mute", 0); a.set("seq_sync", freeSync ? 0.f : 1.f); a.set("seq_divide", 1 + (float) (run % 2)); a.set("seq_prob", 0.5f + 0.02f * (float) run); a.set("seq_div", (float) (run % 3 == 0 ? 3 : 2)); a.set("tr_divide", 1 + (float) (run % 3)); a.set("tr_every", 1 + (float) (run % 9)); if (a.p.sequencer().length() < 5) a.p.sequencer().deserialize("60:100,r,67:90:x3,64:80:50,62:70:a:o50"); }
        const auto m = save(a.p); Rig b; b.p.setStateInformation(m.getData(), (int) m.getSize()); playBuild1(b, freeSync);
        s << "PROJECT " << (freeSync ? 1 : 0) << " " << m.toBase64Encoding() << "\n";
        for (auto& e : b.ev) s << e.t << " " << (e.on ? 1 : 0) << " " << e.note << " " << e.vel << "\n";
    }
    f.replaceWithText(s);
}

static void checkBuild1()
{
    juce::StringArray lines; lines.addLines(juce::File(CT_GOLDEN_DIR).getChildFile("build1-projects.txt").loadFileAsString());
    int projects = 0; long long notes = 0;
    for (int i = 0; i < lines.size();)
    {
        if (!lines[i].startsWith("PROJECT ")) { ++i; continue; }
        const auto head = juce::StringArray::fromTokens(lines[i++], " ", ""); std::vector<Ev> want;
        for (; i < lines.size() && lines[i].isNotEmpty() && !lines[i].startsWith("PROJECT "); ++i) { const auto t = juce::StringArray::fromTokens(lines[i], " ", ""); want.push_back({t[0].getLargeIntValue(), t[1] == "1", t[2].getIntValue(), t[3].getIntValue(), 1}); }
        juce::MemoryBlock m; CHECK(m.fromBase64Encoding(head[2]), "readable"); ++projects; notes += (long long) want.size() / 2;
        Rig b; b.p.setStateInformation(m.getData(), (int) m.getSize());
        CHECK(b.p.getPresetKind() == ClockedToneProcessor::PresetKind::None && b.p.hasUnsavedChanges() == (projects != 1), "a build 1 project has no preset (project %d)", projects);
        // every value, pattern, slot and count comes back, and is saved again as build 1 saved it
        CHECK(asText(save(b.p)) == asText(m), "build 1 project %d: saved again, it is the same", projects);
        playBuild1(b, head[1] == "1");
        bool same = b.ev.size() == want.size(); for (size_t k = 0; same && k < want.size(); ++k) same = std::abs(b.ev[k].t - want[k].t) <= 1 && b.ev[k].on == want[k].on && b.ev[k].note == want[k].note && b.ev[k].vel == want[k].vel;
        CHECK(same, "build 1 project %d plays the same notes (%d, %d)", projects, (int) want.size(), (int) b.ev.size()); CHECK(b.nothingLeftOn(), "nothing left on");
    }
    CHECK(projects == 24 && notes > 1000, "%d projects, %lld notes", projects, notes); std::printf("  %d projects, %lld notes\n", projects, notes);
}

using Kind = ClockedToneProcessor::PresetKind;
static juce::File presetScratch() { return juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("clockedtone_plugin_test_presets"); }
// everything a preset must leave alone: PLAY, SYNC, MUTE, the other slots, CHAIN, counts, AT LOOP END
static juce::String theRest(ClockedToneProcessor& p)
{
    auto x = juce::AudioProcessor::getXmlFromBinary(save(p).getData(), (int) save(p).getSize()); juce::String s;
    for (auto* id : {"slotLoopEnd", "chainOn", "chainRep", "patCur", "trCur"}) s << id << "=" << x->getStringAttribute(id) << ";";
    for (int i = 0; i < 16; ++i) s << x->getStringAttribute("pat" + juce::String(i)) << ";"; for (int i = 0; i < 8; ++i) s << x->getStringAttribute("tr" + juce::String(i)) << ";";
    for (auto* id : {"seq_play", "seq_sync", "seq_mute"}) s << p.apvts.getRawParameterValue(id)->load() << ";"; return s;
}
static juce::String theSound(ClockedToneProcessor& p)
{
    juce::String s; for (auto* q : p.getParameters()) { auto* r = dynamic_cast<juce::RangedAudioParameter*>(q); if (r->paramID != "seq_play" && r->paramID != "seq_sync" && r->paramID != "seq_mute") s << r->paramID << "=" << juce::String(r->convertFrom0to1(r->getValue()), 3) << ";"; }
    return s << p.sequencer().serialize() << ";" << p.transposer().serialize() << ";" << p.getKeyTranspose();
}

static void checkPresets()
{
    std::printf("factory presets: what each one says it does\n");
    CHECK(ClockedToneProcessor::numFactoryPresets() == 12, "twelve");
    std::set<juce::String> names, sounds;
    for (int n = 0; n < ClockedToneProcessor::numFactoryPresets(); ++n)
    {
        const auto& f = FactoryPresets::kAll[n]; Rig r; auto& p = r.p; CHECK(names.insert(f.name).second && juce::String(f.name).length() <= 24, "%s: name", f.name);
        for (const auto& item : juce::StringArray::fromTokens(f.settings, ";", ""))
        {
            const auto id = item.upToFirstOccurrenceOf("=", false, false).trim(), words = item.fromFirstOccurrenceOf("=", false, false).trim(); auto* q = p.apvts.getParameter(id);
            CHECK(q != nullptr && id != "seq_play" && id != "seq_sync" && id != "seq_mute", "%s: %s", f.name, id.toRawUTF8()); if (q == nullptr) continue;
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(q)) CHECK(c->choices.contains(words), "%s: %s has no '%s'", f.name, id.toRawUTF8(), words.toRawUTF8());
        }
        CHECK(p.loadFactoryPreset(n), "loads"); CHECK(p.sequencer().serialize() == f.melody && p.transposer().serialize() == f.transpose, "%s: patterns as written: %s", f.name, p.sequencer().serialize().c_str());
        for (const auto& item : juce::StringArray::fromTokens(f.settings, ";", "")) { auto* q = p.apvts.getParameter(item.upToFirstOccurrenceOf("=", false, false).trim()); const auto words = item.fromFirstOccurrenceOf("=", false, false).trim();
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(q)) CHECK(c->getCurrentChoiceName() == words, "%s: %s", f.name, item.toRawUTF8()); else if (auto* b = dynamic_cast<juce::AudioParameterBool*>(q)) CHECK(b->get() == (words == "On"), "%s: %s", f.name, item.toRawUTF8()); else CHECK(std::abs(q->convertFrom0to1(q->getValue()) - words.getFloatValue()) < 1e-3f, "%s: %s", f.name, item.toRawUTF8()); }
        CHECK(sounds.insert(theSound(p)).second && !p.isPresetModified() && !p.hasUnsavedChanges() && p.getPresetKind() == Kind::Factory && p.getPresetName() == f.name, "%s is the current preset", f.name);
        r.h.playing = true; r.quarters(64 * 4); const auto v = r.notes(); CHECK(v.size() > 60, "%s plays: %d notes in 64 bars", f.name, (int) v.size());
        int lo = 127, hi = 0; bool inKey = true; for (int x : v) { lo = std::min(lo, x); hi = std::max(hi, x); inKey = inKey && StepSequencer::inScale(x, 0, 0); }
        CHECK(inKey, "%s stays in C major / A minor", f.name); CHECK(lo >= 36 && hi <= 100, "%s: from %d to %d", f.name, lo, hi);
        r.h.playing = false; r.block(64); CHECK(r.nothingLeftOn(), "%s: nothing left on", f.name); std::printf("  %-15s %4d notes in 64 bars, %d to %d\n", f.name, (int) v.size(), lo, hi);
    }
    // the note played at each step of a 1/16 grid (or what `per` says), -1 where nothing starts
    auto grid = [](const char* name, int bars, double per = 0.25, std::vector<int>* vel = nullptr) {
        Rig r; for (int i = 0; i < 12; ++i) if (juce::String(FactoryPresets::kAll[i].name) == name) r.p.loadFactoryPreset(i);
        r.h.playing = true; r.quarters(bars * 4.0); const double step = per * 0.5 * r.sr; std::vector<int> g((size_t) std::llround(bars * 4.0 / per), -1); if (vel) vel->assign(g.size(), 0);
        for (auto& e : r.ev) if (e.on) { const auto k = (size_t) std::floor((double) e.t / step + 0.01); if (k < g.size() && g[k] < 0) { g[k] = e.note; if (vel) (*vel)[k] = e.vel; } } return g; };
    auto chords = [&](const char* name, int bars, int barsEach) { std::vector<std::set<int>> c; const auto g = grid(name, bars, 0.5); for (int b = 0; b < bars; b += barsEach) { std::set<int> s; for (int i = b * 8; i < (b + barsEach) * 8; ++i) if (g[(size_t) i] >= 0) s.insert(g[(size_t) i] % 12); c.push_back(s); } return c; };
    using C = std::vector<std::set<int>>;
    CHECK(chords("Chord Walk", 8, 1) == (C{{0, 4, 7}, {9, 0, 4}, {5, 9, 0}, {7, 11, 2}, {0, 4, 7}, {9, 0, 4}, {5, 9, 0}, {7, 11, 2}}), "Chord Walk: C, Am, F, G");
    CHECK(chords("Falling Fifths", 16, 2) == (C{{9, 0, 4}, {2, 5, 9}, {7, 11, 2}, {0, 4, 7}, {5, 9, 0}, {11, 2, 5}, {4, 7, 11}, {9, 0, 4}}), "Falling Fifths: the eight chords");
    // the shortest number of bars after which it repeats (over twice that length)
    auto repeats = [&](const char* name, int bars, std::vector<int> shorter) { std::vector<int> v2; auto g = grid(name, bars * 2, 0.25, &v2); auto at = [&](int b) { const size_t k = (size_t) b * 16; for (size_t i = 0; i + k < g.size(); ++i) if (g[i] != g[i + k] || v2[i] != v2[i + k]) return false; return true; }; if (!at(bars)) return false; for (int b : shorter) if (at(b)) return false; return true; };
    CHECK(repeats("Seven Drift", 56, {7, 8, 14, 28}), "Seven Drift repeats after 56 bars, not sooner");
    CHECK(repeats("Long Story", 48, {2, 8, 12, 16, 24}), "Long Story repeats after 48 bars, not sooner");
    { const auto g = grid("Rack Patch", 8); const int tr[] = {0, 7, 5, 12, 7, -5, 0, -7}; bool ok = true; for (int i = 0; i < 128; ++i) ok = ok && g[(size_t) i] - g[(size_t) (i % 16)] == tr[i / 16]; CHECK(ok && std::count(g.begin(), g.end(), -1) == 0, "Rack Patch: no rests, shifted after every pass"); }
    { const auto g = grid("Mirror Walk", 1); bool ok = true; for (int i = 0; i < 8; ++i) ok = ok && g[(size_t) i] == g[(size_t) (15 - i)] && (i == 0 || g[(size_t) i] > g[(size_t) (i - 1)]); CHECK(ok, "Mirror Walk: forwards, then backwards, in one bar"); }
    { const auto a = grid("Loaded Dice", 32), b = grid("Loaded Dice", 32); CHECK(a == b, "Loaded Dice: the same every time"); CHECK(std::count(a.begin(), a.end(), -1) > 100, "and some steps stay silent"); }
    CHECK(grid("Weather", 32) != grid("Weather", 32), "Weather: different every time");
    { const auto g = grid("Triplet Tide", 2, 1.0 / 3.0); CHECK(std::count(g.begin(), g.end(), -1) == 0, "Triplet Tide: twelve to the bar"); std::set<int> a, b; for (int i = 0; i < 3; ++i) a.insert(g[(size_t) i] % 12); for (int i = 6; i < 9; ++i) b.insert(g[(size_t) i] % 12); CHECK(a == (std::set<int>{9, 0, 4}) && b == (std::set<int>{5, 9, 0}), "and another chord after half a bar"); }
    { Rig r; for (int i = 0; i < 12; ++i) if (juce::String(FactoryPresets::kAll[i].name) == "Octave Rain") r.p.loadFactoryPreset(i); r.h.playing = true; r.quarters(8); int low = 0; for (int n : r.notes()) low += n < 72; CHECK(low > 0, "Octave Rain: some notes fall an octave"); }

    std::printf("loading a preset leaves PLAY, SYNC, MUTE, the other slots, CHAIN and AT LOOP END alone\n");
    const auto folder = presetScratch(); folder.deleteRecursively();
    {
        std::mt19937 rng(11);
        for (int run = 0; run < 60; ++run)
        {
            Rig r; r.p.setPresetFolder(folder); randomise(r.p, rng); r.set("seq_play", (float) (run % 2)); const auto rest = theRest(r.p); r.h.playing = run % 3 != 0; r.p.setChain(false); r.block(512); const auto rest2 = theRest(r.p);
            if (run % 4 == 0) r.p.loadInit(); else CHECK(r.p.loadFactoryPreset(run % 12), "loads");
            CHECK(theRest(r.p) == rest2, "run %d: the rest is untouched", run); CHECK(!r.p.isPresetModified(), "and it is the preset"); juce::ignoreUnused(rest);
            r.quarters(4); r.h.playing = false; r.set("seq_play", 0); r.block(64); CHECK(r.nothingLeftOn(), "nothing left on");
        }
        // CHAIN goes on to the next slot after a preset was loaded; a queued switch is dropped
        Rig c; c.p.loadFactoryPreset(0); c.p.selectPatternSlot(1); c.p.sequencer().deserialize("90:100"); c.p.selectPatternSlot(0); c.p.setChain(true); c.h.playing = true; c.quarters(2); c.p.loadFactoryPreset(4); c.quarters(4); CHECK(c.p.patternSlotHasSteps(1) && std::count_if(c.ev.begin(), c.ev.end(), [](const Ev& e) { return e.on && e.note > 80; }) > 0, "CHAIN goes on");
        Rig q; q.p.selectPatternSlot(1); q.p.sequencer().deserialize("90:100"); q.p.selectPatternSlot(0); q.p.setSlotAtLoopEnd(true); q.h.playing = true; q.quarters(1); q.p.requestPatternSlot(1); q.p.loadFactoryPreset(0); q.quarters(8); CHECK(q.p.getPatternSlot() == 0 && q.p.sequencer().serialize() == FactoryPresets::kAll[0].melody, "a waiting switch is dropped");
    }

    std::printf("your own presets: save, load, replace, delete, and the names\n");
    {
        folder.deleteRecursively(); std::mt19937 rng(5); juce::String err; Rig a; auto& p = a.p; p.setPresetFolder(folder);
        CHECK(p.listUserPresets().empty() && p.suggestPresetName() == "My preset 1", "none yet");
        for (int i = 0; i < 25; ++i)
        {
            randomise(p, rng); const auto sound = theSound(p); const auto name = "Test " + juce::String(i); const auto rest = theRest(p); CHECK(p.saveUserPreset(name, err), "%s", err.toRawUTF8());
            CHECK(theSound(p) == sound && theRest(p) == rest, "saving changes nothing"); CHECK(p.getPresetKind() == Kind::User && p.getPresetName() == name && !p.isPresetModified() && !p.hasUnsavedChanges(), "it is the current preset");
            Rig b; b.p.setPresetFolder(folder); randomise(b.p, rng); const auto rest2 = theRest(b.p); CHECK(b.p.loadUserPreset(name) && theSound(b.p) == sound, "another project gets the same (%d)", i); CHECK(theRest(b.p) == rest2, "and keeps the rest"); CHECK(!b.p.isPresetModified() && b.p.getPresetName() == name, "current there too");
        }
        CHECK(p.listUserPresets().size() == 25 && p.listUserPresets()[2].name == "Test 2" && p.listUserPresets()[10].name == "Test 10", "in order");
        // * and back
        p.loadFactoryPreset(3); const float was = a.get("seq_gate"); a.set("seq_gate", 0.1f); CHECK(p.isPresetModified() && p.hasUnsavedChanges(), "changed"); a.set("seq_gate", was); CHECK(!p.isPresetModified(), "changed back");
        for (auto* id : {"seq_play", "seq_sync", "seq_mute"}) { a.set(id, 1 - a.get(id)); CHECK(!p.isPresetModified(), "%s is not part of it", id); }
        p.transposer().setInterval(7, 11); CHECK(p.isPresetModified(), "an interval"); p.loadFactoryPreset(3); p.sequencer().toggleRest(0); CHECK(p.isPresetModified(), "a step"); p.loadFactoryPreset(3); CHECK(!p.isPresetModified(), "loading it again undoes that"); p.setKeyTranspose(4); CHECK(p.isPresetModified(), "the key amount");
        CHECK(p.saveUserPreset("With key", err), "saved"); p.loadInit(); CHECK(p.getKeyTranspose() == 0 && p.loadUserPreset("with KEY") && p.getKeyTranspose() == 4, "the key amount comes back");
        // replace, in another spelling: one file, the new contents
        const auto n = p.listUserPresets().size(); p.loadFactoryPreset(6); CHECK(p.userPresetExists("test 3") && p.saveUserPreset("TEST 3", err) && p.listUserPresets().size() == n && p.getPresetName() == "Test 3", "replaced"); p.loadInit(); p.loadUserPreset("Test 3"); CHECK(p.sequencer().serialize() == FactoryPresets::kAll[6].melody, "with the new contents");
        CHECK(p.suggestPresetName() == "Test 3", "the loaded one is suggested"); p.loadInit(); CHECK(p.saveUserPreset("My preset 1", err), "saved"); p.loadInit(); CHECK(p.suggestPresetName() == "My preset 2", "the next number");
        // names
        CHECK(!p.saveUserPreset("  ", err) && err.isNotEmpty(), "no name"); for (auto* x : {"init", "Rack Patch", "SEVEN drift", " Weather "}) CHECK(!p.saveUserPreset(x, err), "%s is taken", x);
        CHECK(ClockedToneProcessor::cleanPresetName(" ..a/b:c*d?\"e<f>g|h\\i\n ") == "abcdefghi", "cleaned"); CHECK(ClockedToneProcessor::cleanPresetName(juce::String::repeatedString("x", 60)).length() == 24, "at most 24"); CHECK(ClockedToneProcessor::cleanPresetName("///").isEmpty(), "nothing left");
        const auto odd = juce::String::fromUTF8("Na\xc3\xafve & t\xc5\x8dne #1 100%"); CHECK(p.saveUserPreset(odd, err) && p.getPresetName() == odd, "accents and signs: %s", p.getPresetName().toRawUTF8()); bool listed = false; for (auto& u : p.listUserPresets()) listed = listed || u.name == odd; CHECK(listed && p.loadUserPreset(odd), "listed and loaded");
        // a renamed file is a renamed preset; delete
        for (auto& u : p.listUserPresets()) if (u.name == "Test 4") u.file.moveFileTo(folder.getChildFile("Renamed.clockedtone")); CHECK(p.loadUserPreset("Renamed") && !p.loadUserPreset("Test 4"), "renamed in Finder"); CHECK(p.getPresetName() == "Renamed", "a preset that is not there changes nothing");
        const auto sound = theSound(p); const auto k = p.listUserPresets().size(); CHECK(p.deleteUserPreset("Renamed") && p.listUserPresets().size() == k - 1 && !p.userPresetExists("Renamed"), "deleted"); CHECK(theSound(p) == sound && p.getPresetKind() == Kind::None && p.hasUnsavedChanges(), "what is playing stays, and counts as not saved"); CHECK(!p.deleteUserPreset("Renamed"), "only once");
        // files that are not what they should be
        folder.getChildFile("junk.clockedtone").replaceWithText("not a preset"); folder.getChildFile("other.clockedtone").replaceWithText("<other/>"); folder.getChildFile("empty.clockedtone").create(); const auto s0 = theSound(p); for (auto* x : {"junk", "other", "empty", "missing", ""}) CHECK(!p.loadUserPreset(x) && theSound(p) == s0, "%s does nothing", x);
        folder.getChildFile("sparse.clockedtone").replaceWithText("<clockedTonePreset melody='60:100,zz,r:5' transpose='99,-3' keys='9999'><control id='seq_play' value='1'/><control id='seq_gate' value='1e30'/><control id='nope' value='1'/><control id='seq_swing' value='nan'/><control id='tr_steps' value='3'/></clockedTonePreset>");
        a.set("seq_play", 0); CHECK(p.loadUserPreset("sparse") && a.get("seq_play") < 0.5f && a.get("seq_gate") == 1.0f && a.get("tr_steps") == 3.0f && a.get("tr_every") == 16.0f && p.transposer().interval(0) == 24 && !p.isPresetModified(), "a hand-written one: what it says, within the limits, the rest at the defaults");
        const auto good = [&] { p.loadFactoryPreset(9); p.saveUserPreset("good", err); return folder.getChildFile("good.clockedtone").loadFileAsString(); }();
        for (int run = 0; run < 300; ++run) { auto t = good.toStdString(); for (int i = 0; i < 8; ++i) t[rng() % t.size()] = (char) (32 + rng() % 90); if (run % 3 == 0) t.resize(rng() % t.size()); folder.getChildFile("bad.clockedtone").replaceWithText(t); Rig x; x.p.setPresetFolder(folder); x.p.loadUserPreset("bad"); x.h.playing = true; x.quarters(1); x.h.playing = false; x.block(64); CHECK(x.nothingLeftOn(), "a damaged preset"); }
        // no folder to write to
        const auto blocked = folder.getChildFile("a file"); blocked.replaceWithText("x"); p.setPresetFolder(blocked); CHECK(!p.saveUserPreset("x", err) && err.isNotEmpty(), "says so when it cannot save"); p.setPresetFolder(folder);
    }

    std::printf("a project remembers its preset, and does not need its file\n");
    {
        folder.deleteRecursively(); juce::String err; Rig a; a.p.setPresetFolder(folder); a.p.loadFactoryPreset(5); a.set("seq_gate", 0.33f); a.p.saveUserPreset("Mine", err); auto m = save(a.p); folder.deleteRecursively();
        Rig b; b.p.setPresetFolder(folder); b.p.setStateInformation(m.getData(), (int) m.getSize()); CHECK(b.p.getPresetName() == "Mine" && !b.p.isPresetModified() && theSound(b.p) == theSound(a.p) && asText(save(b.p)) == asText(m), "same name, not changed, same sound");
        b.set("seq_gate", 0.5f); m = save(b.p); Rig c; c.p.setStateInformation(m.getData(), (int) m.getSize()); CHECK(c.p.getPresetName() == "Mine" && c.p.isPresetModified(), "changed stays changed");
        a.p.loadInit(); m = save(a.p); c.p.setStateInformation(m.getData(), (int) m.getSize()); CHECK(c.p.getPresetKind() == Kind::Init && !c.p.isPresetModified(), "INIT");
        for (int i = 0; i < 12; ++i) { a.p.loadFactoryPreset(i); m = save(a.p); c.p.setStateInformation(m.getData(), (int) m.getSize()); CHECK(c.p.getPresetName() == FactoryPresets::kAll[i].name && !c.p.isPresetModified(), "%s", FactoryPresets::kAll[i].name); }
    }

    std::printf("pattern and settings change together, while the notes run\n");
    {
        folder.deleteRecursively(); juce::String err; Rig r; auto& p = r.p; p.setPresetFolder(folder);
        // A plays C#3 loud or not at all; B plays C#4, snapped down to C4, plus 12 = C5, quiet. Any mixture gives another note.
        p.loadInit(); p.sequencer().deserialize("61:120"); p.clearTranspose(); r.set("seq_div", 3); r.set("tr_on", 0); r.set("tr_every", 5); CHECK(p.saveUserPreset("A", err), "A");
        p.loadInit(); p.sequencer().deserialize("73:40,73:40"); for (int i = 0; i < 8; ++i) p.transposer().setInterval(i, 12); r.set("seq_div", 7); r.set("seq_scale", 1); r.set("seq_gate", 1); r.set("tr_moves", 1); p.setKeyTranspose(3); r.set("seq_octmode", 3); CHECK(p.saveUserPreset("B", err), "B");
        p.loadUserPreset("A"); r.h.playing = true; r.h.bpm = 240; std::atomic<bool> stop{false}; int swaps = 0;
        std::thread audio([&] { while (!stop.load()) { r.block(64); if (r.h.ppq > 64) r.h.ppq = 0; } });
        const auto end = juce::Time::getMillisecondCounter() + 2500; while (juce::Time::getMillisecondCounter() < end) { CHECK(p.loadUserPreset(++swaps % 2 ? "B" : "A"), "loads"); if (swaps % 7 == 0) juce::Thread::sleep(1); }
        stop = true; audio.join(); r.h.playing = false; r.block(64); CHECK(r.nothingLeftOn(), "nothing left on");
        int as = 0, bs = 0, mixed = 0; for (auto& e : r.ev) if (e.on) { if (e.note == 61 && e.vel == 120) ++as; else if (e.note == 84 && e.vel == 40) ++bs; else ++mixed; }
        CHECK(as > 100 && bs > 100 && mixed == 0, "%d loads: %d of A, %d of B, %d mixed", swaps, as, bs, mixed); std::printf("  %d loads, %d + %d notes, %d mixed\n", swaps, as, bs, mixed);
    }
    folder.deleteRecursively();
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String(argv[1]) == "--write-build1") { writeBuild1(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2])); return 0; }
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

    std::printf("projects saved by build 1 open and play the same\n"); checkBuild1();
    checkPresets();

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
                    case 12: if (rng() % 6 == 0) { auto s = save(r.p); r.p.setStateInformation(s.getData(), (int) s.getSize()); } break; case 13: if (rng() % 2) r.p.randomizePattern(); else if (rng() % 5) r.p.loadFactoryPreset((int) (rng() % 12)); else r.p.loadInit(); break;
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
            r.p.sequencer().toggleRest((int) (rng() % 32)); r.p.sequencer().setNote((int) (rng() % 32), 40 + (int) (rng() % 40)); r.p.transposer().setInterval((int) (rng() % 8), (int) (rng() % 25) - 12); (void) save(r.p); (void) r.p.adder(); (void) r.p.isInit(); if (rng() % 20 == 0) r.p.loadFactoryPreset((int) (rng() % 12)); (void) r.p.isPresetModified();
        }
        stop = true; audio.join(); r.h.playing = false; r.block(64); CHECK(r.nothingLeftOn(), "nothing left on");
    }
    std::printf("plugin_test: %lld checks, %d failed\n%s\n", checks, failures, failures ? "FAILED" : "PASS");
    return failures ? 1 : 0;
}
