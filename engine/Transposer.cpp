#include "Transposer.h"
#include "StepSequencer.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
long long floorDiv(long long a, long long b) { return (a - (((a % b) + b) % b)) / b; }
long long mod(long long a, long long b) { return ((a % b) + b) % b; }
// Positions are compared with a little slack (a ten-thousandth of a quarter note, 0.05 ms at 120 bpm): a clock tick and a melody
// step that are meant to coincide must not miss each other by a rounding error.
constexpr double kSlack = 1e-4;
// Jumps are rounded to 1/960 of a quarter note, so small rounding errors of the host cannot add up over many cycles.
double onGrid(double x) { return std::round(x * 960.0) / 960.0; }
constexpr double kSameStep = 0.01; // quarter notes
}

const char* Transposer::orderName(int o)
{
    return StepSequencer::directionName(melodyDirection(o));
}

int Transposer::melodyDirection(int o)
{
    // the melody's orders without Page Jump (with 8 steps it is the same as Forward) and Chance mix
    static const int d[kNumOrders] = {0, 1, 2, 3, 4, 5, 6, 8, 9};
    return d[std::max(0, std::min(kNumOrders - 1, o))];
}

const char* Transposer::clockName(int c)
{
    static const char* n[kNumClocks] = {"1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars"};
    return n[std::max(0, std::min(kNumClocks - 1, c))];
}

double Transposer::clockQuarterNotes(int c, double bar)
{
    if (!(bar > 0.0)) bar = 4.0;
    switch (std::max(0, std::min(kNumClocks - 1, c)))
    {
        case 0: return 0.25;
        case 1: return 1.0 / 3.0;
        case 2: return 0.5;
        case 3: return 2.0 / 3.0;
        case 4: return 1.0;
        case 5: return 2.0;
        case 6: return bar;
        case 7: return bar * 2.0;
        case 8: return bar * 4.0;
        default: return bar * 8.0;
    }
}

void Transposer::setInterval(int i, int v)
{
    if (i < 0 || i >= kSteps) return;
    step_[i].store(std::max(-kMaxInterval, std::min(kMaxInterval, v)), std::memory_order_relaxed);
}

std::string Transposer::serialize() const
{
    std::string s;
    for (int i = 0; i < kSteps; ++i) s += (i ? "," : "") + std::to_string(interval(i));
    return s;
}

void Transposer::deserialize(const std::string& text)
{
    size_t pos = 0;
    for (int i = 0; i < kSteps; ++i)
    {
        int v = 0;
        if (pos < text.size())
        {
            const size_t end = std::min(text.find(',', pos), text.size());
            v = (int) std::max(-1000L, std::min(1000L, std::strtol(text.substr(pos, end - pos).c_str(), nullptr, 10)));
            pos = end + 1;
        }
        setInterval(i, v);
    }
}

void Transposer::stop()
{
    running_ = false;
    step1Pending_.store(false, std::memory_order_relaxed); // a request is for a sequence that is running now
    display_.store(-1, std::memory_order_relaxed);
}

void Transposer::start(uint64_t key)
{
    running_ = true;
    needInit_ = true;
    key_ = key;
    clockOffset_ = 0.0;
    skipUntil_ = -1e9;
    step1Pending_.store(false, std::memory_order_relaxed);
}

void Transposer::patternRestarted(double expected, double now)
{
    clockOffset_ += onGrid(expected - now);
}

void Transposer::hostJumped(double expected, double now, bool runOn, uint64_t key)
{
    if (now < expected && runOn && !needInit_)
    {
        clockOffset_ += onGrid(expected - now);
        // The block before the jump may have reached a hair past the cycle's end and played the step there; the first step after the
        // jump is then the same step again.
        if (expected - lastStepPpq_ < kSameStep) skipUntil_ = now + kSameStep;
    }
    else start(key);
}

int Transposer::stepFor(const TransposerSettings& s, long long tick) const
{
    const int L = std::max(1, std::min(kSteps, s.steps));
    // its own random choices, not the melody's
    const uint64_t key = lastSeedKey_ != 0 ? lastSeedKey_ ^ 0x6a09e667f3bcc909ULL : key_;
    const uint32_t seed = lastSeedKey_ != 0 ? lastOrderSeed_ + 1000u : (uint32_t) (key_ ^ (key_ >> 32));
    return StepSequencer::stepIndexFor(tick, L, melodyDirection(s.order), s.endsTwice, key, seed, nullptr);
}

int Transposer::nextStep(const TransposerSettings& s, const StepInfo& in)
{
    const long long divide = std::max(1, std::min(16, s.divide));
    const long long every = divide * std::max(1, std::min(64, s.everySteps));
    const double len = (double) divide * clockQuarterNotes(s.clock, in.quartersPerBar);
    const long long period = std::max(1LL, in.passPeriod);
    lastSeedKey_ = in.seedKey; lastOrderSeed_ = in.orderSeed;

    const bool repeated = in.ppq < skipUntil_ && !needInit_;
    skipUntil_ = -1e9;
    lastStepPpq_ = in.ppq;

    if (in.free && step1Pending_.exchange(false, std::memory_order_relaxed))
    {
        tick_ = 0; phrases_ = 0; stepsSeen_ = 0;
        clockOffset_ = -in.ppq; clockLen_ = len; lastClock_ = 0; // its own clock starts again from here too
        needInit_ = false;
    }
    else if (needInit_)
    {
        needInit_ = false;
        const long long phrase = floorDiv(in.counter, period);
        const long long clk = (long long) std::floor((in.ppq + clockOffset_ + kSlack) / len);
        phrases_ = mod(phrase, divide);
        stepsSeen_ = mod(in.counter, every);
        clockLen_ = len; lastClock_ = clk;
        tick_ = s.moves == TransposerSettings::Phrase ? floorDiv(phrase, divide)
              : s.moves == TransposerSettings::Steps  ? floorDiv(in.counter, every) : clk;
    }
    else
    {
        // all three counters run, whichever is chosen, so changing over while playing falls in with the music
        bool phraseTick = false, stepsTick = false;
        if (!repeated)
        {
            if (mod(in.counter, period) == 0 && ++phrases_ >= divide) { phrases_ = 0; phraseTick = true; }
            if (++stepsSeen_ >= every) { stepsSeen_ = 0; stepsTick = true; }
        }
        const double t = in.ppq + clockOffset_ + kSlack;
        const long long clk = (long long) std::floor(t / clockLen_);
        const long long clockTicks = std::max(0LL, clk - lastClock_);
        lastClock_ = clk;
        if (len != clockLen_) { clockLen_ = len; lastClock_ = (long long) std::floor(t / len); } // its length was changed: go on from here
        tick_ += s.moves == TransposerSettings::Phrase ? (phraseTick ? 1 : 0)
               : s.moves == TransposerSettings::Steps  ? (stepsTick ? 1 : 0) : clockTicks;
    }
    const int idx = stepFor(s, tick_);
    display_.store(idx, std::memory_order_relaxed);
    return s.on ? interval(idx) : 0;
}

void Transposer::blockEnd(const TransposerSettings& s, double ppq, double quartersPerBar)
{
    if (!running_ || needInit_ || s.moves != TransposerSettings::Clock) return;
    const double len = std::max(1, std::min(16, s.divide)) * clockQuarterNotes(s.clock, quartersPerBar);
    if (len != clockLen_) return;
    const long long clk = (long long) std::floor((ppq + clockOffset_) / len);
    display_.store(stepFor(s, tick_ + std::max(0LL, clk - lastClock_)), std::memory_order_relaxed);
}
