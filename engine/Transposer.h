// Transposer: the second sequencer of Clocked Tone. Up to 8 steps, each an interval in semitones that is added to the melody.
// JUCE-free. The melody sequencer (StepSequencer) asks it for the interval once for every melody step, at that step's own time,
// so a change is always heard from a melody step on and never bends a note that is already sounding.
//
// It counts "ticks"; a tick is one move to the next step of its order. Three ways to tick:
//   Phrase:  a pass through the melody loop begins (the same "pass" the COND lane counts)
//   Steps:   every N melody steps (rests count)
//   Clock:   its own clock, a note length or a number of bars at the host's tempo
// `divide` slows down whichever is chosen (3 = every third phrase, and so on).
//
// When playback starts the tick count is worked out from the position, so starting anywhere in a song gives the step that
// playing up to there would have given. From then on it counts. When the host jumps back while playing (a cycle), `runOn`
// decides: keep counting, or work the count out from the position again.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>

struct TransposerSettings
{
    enum Moves { Phrase, Steps, Clock };
    bool on = false;           // off: adds nothing, but keeps counting. (Off is the engine's default; the plugin's switch starts on.)
    int  steps = 8;            // 1..8
    int  order = 0;            // see orderName()
    bool endsTwice = false;    // Pendulum only
    int  moves = Phrase;
    int  everySteps = 16;      // 1..64
    int  clock = 6;            // see clockName()
    int  divide = 1;           // 1..16
    bool runOn = true;
};

class Transposer
{
  public:
    static constexpr int kSteps = 8;
    static constexpr int kMaxInterval = 24;
    static constexpr int kNumOrders = 9;
    static constexpr int kNumClocks = 10;
    static const char* orderName(int order);
    static int melodyDirection(int order);                                   // the same order's number in StepSequencer
    static const char* clockName(int clock);
    static double clockQuarterNotes(int clock, double quartersPerBar);

    // ---- any thread ----
    int  interval(int index) const { return index < 0 || index >= kSteps ? 0 : step_[index].load(std::memory_order_relaxed); }
    void setInterval(int index, int semitones);
    std::string serialize() const;                                           // "0,5,3,-2,0,7,3,-5"
    void deserialize(const std::string& text);                               // missing or unreadable entries are 0
    int  playingStep() const { return display_.load(std::memory_order_relaxed); } // -1 = not running
    void requestStep1() { step1Pending_.store(true, std::memory_order_relaxed); }

    // ---- audio thread, called by StepSequencer::process ----
    void stop();                                                             // the melody is not running
    void start(uint64_t key);                                                // playback starts: the next step sets the count from the position
    void patternRestarted(double expectedPpq, double newPpq);                // the melody's own timeline went back to 0 (Free sync)
    void hostJumped(double expectedPpq, double newPpq, bool runOn, uint64_t key);
    struct StepInfo
    {
        double ppq;             // when the melody step starts
        long long counter;      // melody step counter (since its pattern started)
        long long passPeriod;   // melody steps in one phrase
        double quartersPerBar;
        bool free;              // Free sync (STEP 1 requests are obeyed)
        uint64_t seedKey;       // != 0: SEED is set, the random orders use this
        uint32_t orderSeed;
    };
    int  nextStep(const TransposerSettings&, const StepInfo&);               // returns the interval for this melody step
    void blockEnd(const TransposerSettings&, double ppq, double quartersPerBar); // moves the light when its own clock ticks between melody steps

  private:
    int stepFor(const TransposerSettings&, long long tick) const;
    std::atomic<int> step_[kSteps] {};
    std::atomic<int> display_{-1};
    std::atomic<bool> step1Pending_{false};

    bool running_ = false, needInit_ = true;
    long long tick_ = 0;        // ticks so far (after `divide`)
    long long phrases_ = 0;     // phrases since the last tick
    long long stepsSeen_ = 0;   // melody steps since the last tick
    double clockOffset_ = 0.0;  // own clock time = host position + this
    double clockLen_ = 0.0;     // length of one tick when lastClock_ was taken
    long long lastClock_ = 0;
    double lastStepPpq_ = -1e9; // where the last melody step started
    double skipUntil_ = -1e9;   // a melody step before this repeats the one just played across a cycle jump: not counted twice
    uint64_t key_ = 1, lastSeedKey_ = 0;
    uint32_t lastOrderSeed_ = 0;
};
