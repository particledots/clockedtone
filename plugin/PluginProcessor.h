#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <string>
#include <vector>
#include "../engine/StepSequencer.h"

// Clocked Tone: an AU MIDI effect. The melody sequencer (StepSequencer) asks the transpose sequencer (Transposer) for an interval at
// every step; this class gives them Logic's tempo and position and the controls, sends their notes out, and saves everything.
// The melody's pattern slots, queue and chain are copied from particledots' dotriaconta-tone 0.31.1.
class ClockedToneProcessor : public juce::AudioProcessor
{
  public:
    ClockedToneProcessor();
    ~ClockedToneProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override; // ends a sounding note, then passes everything through
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Clocked Tone"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    StepSequencer& sequencer() { return seq_; }
    Transposer& transposer() { return seq_.transposer(); }
    AdderReadout adder() const { return seq_.adder(); }
    bool isSeqRecording() const { return recording_.load(); }
    void setSeqRecording(bool on) { recording_.store(on); }

    // MIDI XPOSE: semitones set by the last key played while it is on (C3 = 0); kept until another key or RESET; saved.
    int  getKeyTranspose() const { return keyTranspose_.load(); }
    void setKeyTranspose(int semitones) { keyTranspose_.store(juce::jlimit(-127, 127, semitones)); }

    // ---- melody pattern slots (message thread). A slot holds the steps only. ----
    static constexpr int kPatternSlots = 16;
    int  getPatternSlot() const;
    bool patternSlotHasSteps(int slot) const;
    void selectPatternSlot(int slot);                 // plays that slot from now on
    bool copyPatternSlot(int from, int to);
    bool getSlotAtLoopEnd() const { return slotAtLoopEnd_.load(); }
    void setSlotAtLoopEnd(bool on);                   // off drops a queued switch
    void requestPatternSlot(int slot);                // a click on a slot: at once, or queued for the end of the loop
    int  getQueuedPatternSlot() const { return seq_.queuedSlot(); }
    bool getChain() const { return seq_.chainOn(); }
    void setChain(bool on) { seq_.setChain(on); }
    int  getSlotRepeats(int slot) const { return seq_.chainRepeat(slot); }
    void setSlotRepeats(int slot, int passes) { seq_.setChainRepeat(slot, passes); }
    int  randomizePattern();
    void requestStep1() { seq_.requestStep1(); }

    // ---- transpose pattern slots (message thread): 8 slots of 8 intervals, switched at once ----
    static constexpr int kTransposeSlots = 8;
    int  getTransposeSlot() const;
    bool transposeSlotUsed(int slot) const;           // some interval in it is not 0
    void selectTransposeSlot(int slot);
    bool copyTransposeSlot(int from, int to);
    void clearTranspose();
    void randomizeTranspose();                        // -12..+12; with a scale set, only intervals of that scale

    // ---- presets (message thread; PluginPresets.cpp) ----
    // A preset is the melody and transpose patterns that are playing, the MIDI XPOSE amount and every control except PLAY, SYNC and MUTE.
    // Loading one replaces the patterns in the two current slots and nothing else: not the other slots, CHAIN, its counts or AT LOOP END.
    // Pattern and settings change together: no note is played with half of each.
    enum class PresetKind { None, Init, Factory, User };          // None: a project that was opened, or a preset that was deleted
    struct UserPreset { juce::String name; juce::File file; };
    static constexpr int kPresetNameLength = 24;

    /** INIT: the defaults and the starting patterns. */
    void loadInit();
    bool isInit() const;                                          // what is playing now is INIT, however it came about
    static int numFactoryPresets();
    static juce::String factoryPresetName(int index);
    bool loadFactoryPreset(int index);
    std::vector<UserPreset> listUserPresets() const;              // by name; the files in the folder, so a renamed or copied file counts
    bool loadUserPreset(const juce::String& name);                // false: the file is gone or is not a preset; nothing has changed then
    bool userPresetExists(const juce::String& name) const;
    /** Saves what is playing under `name` (cleaned with cleanPresetName), replacing a preset of that name. On failure `error` says why. */
    bool saveUserPreset(const juce::String& name, juce::String& error);
    bool deleteUserPreset(const juce::String& name);              // to the Trash; what is playing stays
    static juce::String cleanPresetName(const juce::String& name); // without what a file name cannot hold, at most kPresetNameLength letters
    static bool isReservedPresetName(const juce::String& name);   // INIT and the factory names
    juce::String suggestPresetName() const;                       // the loaded preset of your own, or the first free "My preset n"
    PresetKind getPresetKind() const;
    juce::String getPresetName() const;
    bool isPresetModified() const;                                // what is playing is no longer the preset that was loaded or saved
    bool hasUnsavedChanges() const;                               // loading another preset would lose something
    juce::File getPresetFolder() const;
    void setPresetFolder(const juce::File& f) { presetFolderOverride_ = f; }  // tests use their own folder
    static const char* initMelody();
    static const char* initTranspose();

    // The window's size is remembered per computer in this file, not in the project (see WindowSize.h)
    juce::File getWindowFile() const;
    void setWindowFile(const juce::File& f) { windowFileOverride_ = f; }      // tests use their own file
    juce::Rectangle<int> getScreenArea() const;
    void setScreenArea(juce::Rectangle<int> r) { screenOverride_ = r; }       // tests pretend to have a given screen

    static constexpr int kStateVersion = 1;

  private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    SeqSettings readSettings() const;
    void run(juce::MidiBuffer& midi, int numSamples, bool bypassed);
    juce::File dataFolder() const;                    // ~/Library/Application Support/particledots/ClockedTone

    // the raw values of the controls, looked up once (the audio thread should not search by name)
    enum P { play, sync, div, gate, mute, loop, dir, ends, prob, seed, scale, root, xpose, swing, accent, octmode, cw0, runMin = cw0 + 6, runMax,
             divide, trOn, trSteps, trDir, trEnds, trMoves, trEvery, trClock, trDivide, trCycle, kNumParams };
    std::array<std::atomic<float>*, kNumParams> raw_ {};
    float value(P p) const { return raw_[(size_t) p]->load(std::memory_order_relaxed); }
    int   whole(P p) const { return juce::roundToInt(value(p)); } // rounded, not cut: a stored whole number can be 59.999996

    // presets
    struct PresetData
    {
        std::array<float, kNumParams> value {};       // 0..1 as the host sees it; PLAY, SYNC and MUTE are not used
        std::string melody, transpose;
        int keys = 0;
    };
    static bool inPreset(int i) { return i != play && i != sync && i != mute; }
    juce::RangedAudioParameter& param(int i) const { return *params_[(size_t) i]; }
    PresetData initData() const;
    PresetData factoryData(int index) const;
    PresetData currentData() const;
    std::unique_ptr<juce::XmlElement> toXml(const PresetData&) const;
    bool fromXml(const juce::XmlElement*, PresetData&) const;
    void applyPreset(const PresetData&);
    bool differs(const PresetData&) const;
    void setCurrentPreset(PresetKind, const juce::String& name, const PresetData&);
    void presetToState(juce::ValueTree& state) const;
    void presetFromState(const juce::ValueTree& state);
    std::array<juce::RangedAudioParameter*, kNumParams> params_ {};
    mutable juce::CriticalSection presetLock_;        // guards the three below; nothing else is locked inside it
    PresetKind presetKind_ = PresetKind::Init;
    juce::String presetName_;
    PresetData presetData_;                           // as it was loaded or saved
    juce::File presetFolderOverride_;

    // While a preset is being loaded the controls change one after the other; the audio thread goes on with frozen_ until the last one and
    // the patterns are in. The message thread holds swapLock_ only to freeze and to put the patterns in (microseconds).
    juce::SpinLock swapLock_;
    bool settingsFrozen_ = false;
    SeqSettings frozen_;

    double sampleRate_ = 48000.0;
    mutable StepSequencer seq_;                       // (mutable: the const slot getters first collect a switch the audio thread has made)
    std::atomic<bool> recording_{false};
    std::atomic<int>  keyTranspose_{0};

    mutable juce::CriticalSection slotLock_;          // guards the slot texts (never taken on the audio thread)
    mutable std::string slots_[kPatternSlots];        // slots_[slotCur_] is stale: seq_ holds that pattern
    mutable int slotCur_ = 0;
    std::atomic<bool> slotAtLoopEnd_{false};
    std::string trSlots_[kTransposeSlots];            // trSlots_[trCur_] is stale: the transposer holds it
    int trCur_ = 0;

    void syncSlotsLocked(std::string* live, bool cancelQueue) const;
    // Every function that changes which slot holds what runs inside a ChainHold: the audio thread then does not advance the chain, and
    // when the outermost one ends the sequencer gets the new slot contents. slotLock_ must be held.
    mutable int holdDepth_ = 0;
    void pushChainBankLocked() const;
    struct ChainHold
    {
        const ClockedToneProcessor& p;
        explicit ChainHold(const ClockedToneProcessor& proc) : p(proc) { if (p.holdDepth_++ == 0) p.seq_.holdChain(true); }
        ~ChainHold() { if (--p.holdDepth_ == 0) { p.pushChainBankLocked(); p.seq_.holdChain(false); } }
    };

    // Room for the worst case a host can produce; an event that did not fit would be a lost note-off, i.e. a stuck note.
    static constexpr int kEventCapacity = 2048;
    SeqEvent events_[kEventCapacity];
    juce::MidiBuffer out_;
    bool keySwallowed_[16][128] = {};                 // transposing keys that were not sent on: their note-offs are not sent either

    juce::File windowFileOverride_;
    juce::Rectangle<int> screenOverride_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClockedToneProcessor)
};
