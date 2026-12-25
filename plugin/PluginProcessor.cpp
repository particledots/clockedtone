#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "WindowSize.h"
#include <random>

namespace
{
using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

// The control list is fixed from build 1 on: nothing may be renamed, reordered, re-ranged or removed. Logic knows a control by its
// place, and JUCE orders them by version hint first: a control added later goes at the end with a higher hint than every one before it.
constexpr int kHint = 1;
void num(Layout& l, const char* id, const char* name, float lo, float hi, float def)
{
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, kHint}, name, juce::NormalisableRange<float>(lo, hi), def));
}
void count(Layout& l, const char* id, const char* name, int lo, int hi, int def)
{
    l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id, kHint}, name, lo, hi, def));
}
void onOff(Layout& l, const char* id, const char* name, bool def)
{
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id, kHint}, name, def));
}
void list(Layout& l, const char* id, const char* name, const juce::StringArray& choices, int def)
{
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id, kHint}, name, choices, def));
}

// in the order of ClockedToneProcessor::P and of the layout
const char* const kIds[] = {"seq_play", "seq_sync", "seq_div", "seq_gate", "seq_mute", "seq_loop", "seq_dir", "seq_pendrep", "seq_prob", "seq_seed",
                            "seq_scale", "seq_root", "seq_xpose", "seq_swing", "seq_accent", "seq_octmode",
                            "seq_cw_fwd", "seq_cw_back", "seq_cw_pend", "seq_cw_ping", "seq_cw_rand", "seq_cw_drunk", "seq_run_min", "seq_run_max",
                            "seq_divide", "tr_on", "tr_steps", "tr_dir", "tr_ends", "tr_moves", "tr_every", "tr_clock", "tr_divide", "tr_cycle"};
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout ClockedToneProcessor::createLayout()
{
    Layout l;
    juce::StringArray divisions, directions, scales{"Off"}, roots{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, octModes, orders, clocks;
    for (int i = 0; i < StepSequencer::kNumDivisions; ++i) divisions.add(StepSequencer::divisionName(i));
    for (int i = 0; i < StepSequencer::kNumDirections; ++i) directions.add(StepSequencer::directionName(i));
    for (int i = 0; i < StepSequencer::kNumScales; ++i) scales.add(StepSequencer::scaleName(i));
    for (int i = 0; i < StepSequencer::kNumOctModes; ++i) octModes.add(StepSequencer::octModeName(i));
    for (int i = 0; i < Transposer::kNumOrders; ++i) orders.add(Transposer::orderName(i));
    for (int i = 0; i < Transposer::kNumClocks; ++i) clocks.add(Transposer::clockName(i));

    // the melody (ids, ranges and choices as in dotriaconta-tone)
    onOff(l, "seq_play", "Melody Play", false);
    list (l, "seq_sync", "Melody Sync", {"Free", "Logic"}, 1);
    list (l, "seq_div", "Melody Step Length", divisions, 2);
    num  (l, "seq_gate", "Melody Gate", 0.05f, 1.f, 0.5f);
    onOff(l, "seq_mute", "Melody Mute", false);
    count(l, "seq_loop", "Melody Steps", 0, StepSequencer::kMaxSteps, 0); // 0 = ALL
    list (l, "seq_dir", "Melody Direction", directions, 0);
    onOff(l, "seq_pendrep", "Melody Ends x2", false);
    num  (l, "seq_prob", "Melody Probability", 0.f, 1.f, 1.f);
    count(l, "seq_seed", "Seed", 0, 99, 0); // 0 = RANDOM
    list (l, "seq_scale", "Scale", scales, 0);
    list (l, "seq_root", "Scale Root", roots, 0);
    onOff(l, "seq_xpose", "MIDI Transpose", false);
    num  (l, "seq_swing", "Melody Swing", 50.f, 75.f, 50.f);
    num  (l, "seq_accent", "Melody Accent", 0.f, 1.f, 0.3f);
    list (l, "seq_octmode", "Melody Octave Jump", octModes, 0);
    count(l, "seq_cw_fwd", "Chance Weight Forward", 0, 100, 100);
    count(l, "seq_cw_back", "Chance Weight Backward", 0, 100, 60);
    count(l, "seq_cw_pend", "Chance Weight Pendulum", 0, 100, 40);
    count(l, "seq_cw_ping", "Chance Weight Ping-pong", 0, 100, 0);
    count(l, "seq_cw_rand", "Chance Weight Random", 0, 100, 20);
    count(l, "seq_cw_drunk", "Chance Weight Drunk", 0, 100, 0);
    count(l, "seq_run_min", "Chance Shortest Run", 1, StepSequencer::kMaxSteps, 4);
    count(l, "seq_run_max", "Chance Longest Run", 1, StepSequencer::kMaxSteps, 16);
    count(l, "seq_divide", "Melody Divide", 1, 16, 1);
    // the transpose sequencer
    onOff(l, "tr_on", "Transpose On", true);
    count(l, "tr_steps", "Transpose Steps", 1, Transposer::kSteps, Transposer::kSteps);
    list (l, "tr_dir", "Transpose Direction", orders, 0);
    onOff(l, "tr_ends", "Transpose Ends x2", false);
    list (l, "tr_moves", "Transpose Moves On", {"Each phrase", "Every N steps", "Own clock"}, 0);
    count(l, "tr_every", "Transpose Every N", 1, 64, 16);
    list (l, "tr_clock", "Transpose Clock", clocks, 6);
    count(l, "tr_divide", "Transpose Divide", 1, 16, 1);
    list (l, "tr_cycle", "Transpose Logic Cycle", {"Run on", "Restart"}, 0);
    return l;
}

const char* ClockedToneProcessor::initMelody()
{
    return "57:100,60:100,64:100,r,62:100,60:100,55:100,57:100,60:100,64:100,65:100,r,64:100,62:100,60:100,r";
}
const char* ClockedToneProcessor::initTranspose() { return "0,5,3,-2,0,7,3,-5"; }

ClockedToneProcessor::ClockedToneProcessor()
    : AudioProcessor(BusesProperties()), // a MIDI effect: no audio buses
      apvts(*this, nullptr, "ClockedTone", createLayout())
{
    static_assert(sizeof(kIds) / sizeof(kIds[0]) == kNumParams);
    for (size_t i = 0; i < (size_t) kNumParams; ++i) { raw_[i] = apvts.getRawParameterValue(kIds[i]); jassert(raw_[i] != nullptr); }
    seq_.deserialize(initMelody());
    transposer().deserialize(initTranspose());
}

bool ClockedToneProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet().isDisabled() && layouts.getMainInputChannelSet().isDisabled();
}

void ClockedToneProcessor::prepareToPlay(double sampleRate, int)
{
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    out_.ensureSize(16384);
    seq_.resetTransport(); // (a note that is sounding is ended by the next block)
}

juce::AudioProcessorEditor* ClockedToneProcessor::createEditor() { return new ClockedToneEditor(*this); }

SeqSettings ClockedToneProcessor::readSettings() const
{
    SeqSettings s;
    s.play       = value(play) > 0.5f;
    s.followHost = whole(sync) == 1;
    s.division   = whole(div);
    s.gate       = value(gate);
    s.mute       = value(mute) > 0.5f;
    s.recording  = recording_.load();
    s.loopLen    = whole(loop);
    s.direction  = whole(dir);
    s.pendRepeat = value(ends) > 0.5f;
    s.prob       = value(prob);
    s.seed       = whole(seed);
    s.scale      = whole(scale) - 1; // item 0 = Off
    s.root       = whole(root);
    s.transpose  = value(xpose) > 0.5f ? keyTranspose_.load() : 0;
    s.swing      = value(swing);
    s.accent     = value(accent);
    s.octMode    = whole(octmode);
    for (int i = 0; i < ChanceSettings::kNumModes; ++i) s.chance.weight[i] = whole((P) (cw0 + i));
    s.chance.runMin = whole(runMin);
    s.chance.runMax = whole(runMax);
    s.divide = whole(divide);
    auto& t = s.transposer;
    t.on = value(trOn) > 0.5f;
    t.steps = whole(trSteps);
    t.order = whole(trDir);
    t.endsTwice = value(trEnds) > 0.5f;
    t.moves = whole(trMoves);
    t.everySteps = whole(trEvery);
    t.clock = whole(trClock);
    t.divide = whole(trDivide);
    t.runOn = whole(trCycle) == 0;
    return s;
}

void ClockedToneProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    run(midi, buffer.getNumSamples(), false);
}

void ClockedToneProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    run(midi, buffer.getNumSamples(), true);
}

void ClockedToneProcessor::run(juce::MidiBuffer& midi, int numSamples, bool bypassed)
{
    SeqHostInfo host;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            host.hostPlaying = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) host.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) { host.ppq = *ppq; host.havePpq = true; }
            if (auto sig = pos->getTimeSignature())
                if (sig->numerator > 0 && sig->denominator > 0) host.quartersPerBar = 4.0 * sig->numerator / sig->denominator;
        }
    SeqSettings s = readSettings();
    if (bypassed) { s.play = false; s.followHost = false; } // not running: a sounding note is ended, nothing new starts
    const int numEvents = seq_.process(sampleRate_, numSamples, host, s, events_, kEventCapacity);

    const bool keysTranspose = !bypassed && value(xpose) > 0.5f && !s.recording;
    out_.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int at = juce::jlimit(0, juce::jmax(0, numSamples - 1), meta.samplePosition);
        if (m.isNoteOn())
        {
            bool& swallowed = keySwallowed_[m.getChannel() - 1][m.getNoteNumber()];
            if (keysTranspose)
            {
                keyTranspose_.store(juce::jlimit(-127, 127, m.getNoteNumber() - 60)); // C3 = 0
                swallowed = seq_.isRunning();                                         // the key only sounds when the pattern is not running
                if (swallowed) continue;
            }
            swallowed = false;
            out_.addEvent(m, at);
            if (s.recording && !bypassed) seq_.recordNote(m.getNoteNumber(), juce::jmax(1, (int) m.getVelocity()));
        }
        else if (m.isNoteOff())
        {
            bool& swallowed = keySwallowed_[m.getChannel() - 1][m.getNoteNumber()];
            if (!swallowed) out_.addEvent(m, at); // a key that was not sent on has no note-off to send: it could cut off a pattern note
            swallowed = false;
        }
        else out_.addEvent(m, at);
    }
    for (int i = 0; i < numEvents; ++i)
    {
        const auto& e = events_[i];
        const int at = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.offset);
        const int note = juce::jlimit(0, 127, e.note);
        out_.addEvent(e.on ? juce::MidiMessage::noteOn(1, note, (juce::uint8) juce::jlimit(1, 127, e.vel)) : juce::MidiMessage::noteOff(1, note), at);
    }
    midi.swapWith(out_);
}

// ---- saving ----------------------------------------------------------------------------------------------------------
void ClockedToneProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("stateVersion", kStateVersion, nullptr);
    state.setProperty("transpose", keyTranspose_.load(), nullptr);
    state.setProperty("slotLoopEnd", slotAtLoopEnd_.load() ? 1 : 0, nullptr);
    state.setProperty("chainOn", seq_.chainOn() ? 1 : 0, nullptr);
    juce::String reps;
    for (int i = 0; i < kPatternSlots; ++i) reps += (i ? "," : "") + juce::String(seq_.chainRepeat(i));
    state.setProperty("chainRep", reps, nullptr);
    {
        // the playing slot is "sequence", the others that hold anything are pat<n>; the same for the transpose slots
        const juce::ScopedLock sl(slotLock_);
        std::string live;
        syncSlotsLocked(&live, false);
        slots_[slotCur_] = live;
        state.setProperty("sequence", juce::String(live), nullptr);
        state.setProperty("patCur", slotCur_, nullptr);
        for (int i = 0; i < kPatternSlots; ++i)
        {
            const juce::Identifier id("pat" + juce::String(i));
            if (i != slotCur_ && !slots_[i].empty()) state.setProperty(id, juce::String(slots_[i]), nullptr);
            else state.removeProperty(id, nullptr);
        }
        state.setProperty("trSequence", juce::String(seq_.transposer().serialize()), nullptr);
        state.setProperty("trCur", trCur_, nullptr);
        for (int i = 0; i < kTransposeSlots; ++i)
        {
            const juce::Identifier id("tr" + juce::String(i));
            if (i != trCur_ && !trSlots_[i].empty()) state.setProperty(id, juce::String(trSlots_[i]), nullptr);
            else state.removeProperty(id, nullptr);
        }
    }
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void ClockedToneProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    const auto state = juce::ValueTree::fromXml(*xml);
    apvts.replaceState(state.createCopy()); // (a control missing from the saved state comes back at its default)
    auto text = [&](const juce::Identifier& id) { return state.getProperty(id).toString().toStdString(); };
    {
        const juce::ScopedLock sl(slotLock_);
        const ChainHold hold(*this);
        std::string discarded; int slot = 0;
        seq_.takeSwitch(nullptr, discarded, slot, true); // whatever was queued belongs to the old project
        slotAtLoopEnd_.store((int) state.getProperty("slotLoopEnd", 0) != 0);
        seq_.deserialize(text("sequence"));
        slotCur_ = juce::jlimit(0, kPatternSlots - 1, (int) state.getProperty("patCur", 0));
        for (int i = 0; i < kPatternSlots; ++i) slots_[i] = i == slotCur_ ? std::string() : text(juce::Identifier("pat" + juce::String(i)));
        seq_.setChain((int) state.getProperty("chainOn", 0) != 0);
        const auto reps = juce::StringArray::fromTokens(state.getProperty("chainRep").toString(), ",", "");
        for (int i = 0; i < kPatternSlots; ++i) seq_.setChainRepeat(i, juce::jmax(1, reps[i].getIntValue()));
        transposer().deserialize(text("trSequence"));
        trCur_ = juce::jlimit(0, kTransposeSlots - 1, (int) state.getProperty("trCur", 0));
        for (int i = 0; i < kTransposeSlots; ++i) trSlots_[i] = i == trCur_ ? std::string() : text(juce::Identifier("tr" + juce::String(i)));
    }
    setKeyTranspose((int) state.getProperty("transpose", 0));
    seq_.resetTransport();
    if (auto* p = apvts.getParameter("seq_play")) p->setValueNotifyingHost(0.f); // never start by itself because a project was opened
}

// ---- melody pattern slots (copied from dotriaconta-tone) ---------------------------------------------------------------
void ClockedToneProcessor::syncSlotsLocked(std::string* live, bool cancelQueue) const
{
    // The slot list can only be out of date when the audio thread has swapped patterns (a queued switch, or the chain, which
    // can have moved on several times); asking costs nothing unless it has. The sequencer's own copy of the slots is then the truth.
    if (live == nullptr && !cancelQueue && !seq_.switchPending()) return;
    std::string texts[kPatternSlots]; int newSlot = slotCur_;
    if (seq_.takeSwitchAll(live, texts, newSlot, cancelQueue))
    {
        for (int i = 0; i < kPatternSlots; ++i) slots_[i] = texts[i]; // (the live slot's entry is empty: seq_ holds that pattern)
        slotCur_ = juce::jlimit(0, kPatternSlots - 1, newSlot);       // and the slot the sequencer is on is the live one now
    }
}

void ClockedToneProcessor::pushChainBankLocked() const
{
    // A queued switch (AT LOOP END) can land at any moment, even while a ChainHold is on (the hold only stops the chain). So collect first,
    // and let the sequencer refuse the bank if another swap landed in between; then collect again and retry.
    for (int attempt = 0; attempt < 16; ++attempt)
    {
        syncSlotsLocked(nullptr, false);
        if (seq_.setChainBank(slots_, slotCur_)) return;
    }
    jassertfalse; // (cannot happen: at most one queued switch can be waiting, and it lands once)
}

int ClockedToneProcessor::getPatternSlot() const
{
    const juce::ScopedLock sl(slotLock_);
    syncSlotsLocked(nullptr, false);
    return slotCur_;
}

bool ClockedToneProcessor::patternSlotHasSteps(int slot) const
{
    if (slot < 0 || slot >= kPatternSlots) return false;
    const juce::ScopedLock sl(slotLock_);
    syncSlotsLocked(nullptr, false);
    return slot == slotCur_ ? seq_.length() > 0 : !slots_[slot].empty();
}

void ClockedToneProcessor::selectPatternSlot(int slot)
{
    slot = juce::jlimit(0, kPatternSlots - 1, slot);
    const juce::ScopedLock sl(slotLock_);
    const ChainHold hold(*this);
    std::string live;
    syncSlotsLocked(&live, true); // a switch that was queued is dropped: this click decides
    if (slot == slotCur_) return;
    slots_[slotCur_] = live;
    slotCur_ = slot;
    seq_.deserialize(slots_[slot]); // swaps the steps under the sequencer's own lock; the audio thread just plays the new ones
    seq_.restart();
}

bool ClockedToneProcessor::copyPatternSlot(int from, int to)
{
    if (from < 0 || from >= kPatternSlots || to < 0 || to >= kPatternSlots || from == to) return false;
    const juce::ScopedLock sl(slotLock_);
    const ChainHold hold(*this);
    std::string live;
    syncSlotsLocked(&live, false);
    const std::string text = from == slotCur_ ? live : slots_[from]; // the current slot's truth is the live pattern
    if (seq_.replaceQueued(to, text)) // copying into the slot that is waiting for the loop end: the waiting copy is the new one
    {
        slots_[to] = text;
        return true;
    }
    syncSlotsLocked(nullptr, false); // (the queued switch to `to` may have been carried out a moment ago)
    if (to == slotCur_)
    {
        seq_.deserialize(text); // same swap as selecting a slot: the audio thread just plays the new steps
        seq_.restart();
    }
    else
        slots_[to] = text;
    return true;
}

void ClockedToneProcessor::setSlotAtLoopEnd(bool on)
{
    const juce::ScopedLock sl(slotLock_);
    slotAtLoopEnd_.store(on);
    if (!on) syncSlotsLocked(nullptr, true); // back to "at once": nothing stays waiting
}

void ClockedToneProcessor::requestPatternSlot(int slot)
{
    slot = juce::jlimit(0, kPatternSlots - 1, slot);
    const juce::ScopedLock sl(slotLock_);
    const ChainHold hold(*this); // (nests with the one in selectPatternSlot)
    syncSlotsLocked(nullptr, false);
    if (!slotAtLoopEnd_.load()) { selectPatternSlot(slot); return; }
    if (slot == slotCur_) { syncSlotsLocked(nullptr, true); return; } // the playing slot was clicked: cancel what was waiting
    if (!seq_.isRunning()) { selectPatternSlot(slot); return; }       // nothing is playing, so there is no loop end to wait for
    if (!seq_.queueSwitch(slots_[slot], slot))
    {
        syncSlotsLocked(nullptr, false);                              // an earlier swap had not been collected: collect it and look again
        if (slot == slotCur_) return;
        seq_.queueSwitch(slots_[slot], slot);
    }
}

int ClockedToneProcessor::randomizePattern()
{
    const int steps = whole(loop) > 0 ? whole(loop) : (seq_.length() > 0 ? seq_.length() : 16);
    std::random_device rd;
    seq_.randomize(steps, 60, 84, 25, whole(scale) - 1, whole(root), ((uint64_t) rd() << 32) ^ (uint64_t) rd());
    return steps;
}

// ---- transpose pattern slots --------------------------------------------------------------------------------------------
int ClockedToneProcessor::getTransposeSlot() const
{
    const juce::ScopedLock sl(slotLock_);
    return trCur_;
}

bool ClockedToneProcessor::transposeSlotUsed(int slot) const
{
    if (slot < 0 || slot >= kTransposeSlots) return false;
    const juce::ScopedLock sl(slotLock_);
    const std::string t = slot == trCur_ ? seq_.transposer().serialize() : trSlots_[slot];
    return t.find_first_of("123456789") != std::string::npos;
}

void ClockedToneProcessor::selectTransposeSlot(int slot)
{
    slot = juce::jlimit(0, kTransposeSlots - 1, slot);
    const juce::ScopedLock sl(slotLock_);
    if (slot == trCur_) return;
    trSlots_[trCur_] = transposer().serialize();
    trCur_ = slot;
    transposer().deserialize(trSlots_[slot]);
}

bool ClockedToneProcessor::copyTransposeSlot(int from, int to)
{
    if (from < 0 || from >= kTransposeSlots || to < 0 || to >= kTransposeSlots || from == to) return false;
    const juce::ScopedLock sl(slotLock_);
    const std::string t = from == trCur_ ? transposer().serialize() : trSlots_[from];
    if (to == trCur_) transposer().deserialize(t); else trSlots_[to] = t;
    return true;
}

void ClockedToneProcessor::clearTranspose()
{
    for (int i = 0; i < Transposer::kSteps; ++i) transposer().setInterval(i, 0);
}

void ClockedToneProcessor::randomizeTranspose()
{
    std::vector<int> pool;
    for (int v = -12; v <= 12; ++v)
        if (StepSequencer::inScale(60 + v, 0, whole(scale) - 1)) pool.push_back(v);
    std::random_device rd;
    for (int i = 0; i < Transposer::kSteps; ++i) transposer().setInterval(i, pool[(size_t) rd() % pool.size()]);
}

// ---- INIT -------------------------------------------------------------------------------------------------------------------
void ClockedToneProcessor::loadInit()
{
    for (int i = 0; i < kNumParams; ++i)
        if (i != play && i != sync && i != mute)
            if (auto* p = apvts.getParameter(kIds[i]))
                if (p->getValue() != p->getDefaultValue()) p->setValueNotifyingHost(p->getDefaultValue());
    setKeyTranspose(0);
    const juce::ScopedLock sl(slotLock_);
    const ChainHold hold(*this);
    std::string live;
    syncSlotsLocked(&live, true);
    if (live != initMelody()) { seq_.deserialize(initMelody()); seq_.restart(); }
    transposer().deserialize(initTranspose());
}

bool ClockedToneProcessor::isInit() const
{
    for (int i = 0; i < kNumParams; ++i)
        if (i != play && i != sync && i != mute)
            if (auto* p = apvts.getParameter(kIds[i]))
                if (std::abs(p->getValue() - p->getDefaultValue()) > 1e-5f) return false;
    return keyTranspose_.load() == 0 && seq_.serialize() == initMelody() && seq_.transposer().serialize() == initTranspose();
}

// ---- the window's size ------------------------------------------------------------------------------------------------------
juce::File ClockedToneProcessor::getWindowFile() const
{
    if (windowFileOverride_ != juce::File()) return windowFileOverride_;
    auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    base = base.getChildFile("Application Support"); // JUCE gives ~/Library on the Mac
#endif
    return base.getChildFile("particledots").getChildFile("ClockedTone").getChildFile("window.xml");
}

juce::Rectangle<int> ClockedToneProcessor::getScreenArea() const
{
    return screenOverride_.isEmpty() ? WindowSize::screenInUse() : screenOverride_;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClockedToneProcessor(); }
