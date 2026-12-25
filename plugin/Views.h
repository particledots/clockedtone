#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../engine/StepSequencer.h"
#include "Style.h"

juce::String noteName(int midiNote);  // Logic's naming: MIDI 60 = C3
juce::String intervalName(int semitones);

// A ring of eight step buttons, step 1 at 12 o'clock, clockwise. All sizes in design units, times `scale`.
struct RingShape
{
    static constexpr float trackR = 112.0f, buttonR = 21.0f, numberR = 80.0f;
    // a step button with its glow and its number; the middle of a ring with its read-out
    static juce::Rectangle<int> area(juce::Point<float> centre, int slot, float s)
    {
        const auto n = at(centre, slot, numberR * s);
        return juce::Rectangle<float>(60.0f * s, 60.0f * s).withCentre(at(centre, slot, trackR * s))
            .getUnion(juce::Rectangle<float>(18.0f * s, 14.0f * s).withCentre(n)).getSmallestIntegerContainer();
    }
    static juce::Rectangle<int> middle(juce::Point<float> centre, float s)
    {
        return juce::Rectangle<float>(120.0f * s, 86.0f * s).withCentre(centre.translated(0.0f, 6.0f * s)).getSmallestIntegerContainer();
    }
    static juce::Point<float> at(juce::Point<float> centre, int slot, float radius)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) slot / 8.0f;
        return {centre.x + radius * std::sin(a), centre.y - radius * std::cos(a)};
    }
};

// The melody: two rings of eight steps (a page of 16; page 2 = steps 17-32) with seven lanes. Editing is the same as in
// dotriaconta-tone:
//   PITCH:  click = note/rest (past the end extends the pattern), drag up/down or wheel = pitch (in scale steps when a scale is set)
//   PROB:   drag or wheel = chance, double-click = 100 %          RATCH: drag or wheel = 1-8 repeats, double-click = 1
//   GATE:   drag or wheel = the step's own gate, double-click = follow the GATE knob
//   ACCENT: click = on/off      OCT: drag or wheel = chance of an octave jump, double-click = 0
//   COND:   drag or wheel = "pass a of every b", double-click = ALL
class MelodyRings : public juce::Component
{
  public:
    enum class Lane { Pitch, Prob, Ratchet, Gate, Accent, Oct, Cond };
    explicit MelodyRings(StepSequencer& s) : seq_(s) {}
    void refresh();
    void setLane(Lane l) { if (l != lane_) { lane_ = l; repaint(); } }
    void setPage(int p);
    int  page() const { return page_; }
    int  playingStep() const { return playing_ < len_ ? playing_ : -1; }
    void setScale(int scale, int root) { scale_ = scale; root_ = root; }
    void setGlobalGate(float g) { if (g != globalGate_) { globalGate_ = g; if (lane_ == Lane::Gate) repaint(); } }
    void setLoopLength(int n) { if (n != loopLen_) { loopLen_ = n; repaint(); } } // 0 = the whole pattern; steps beyond it are dimmed
    juce::Point<float> stepCentre(int step) const; // in this component; the step must be on the shown page
    juce::Rectangle<int> stepArea(int step) const;   // what has to be redrawn when that step changes (empty when it is on the other page)
    juce::Rectangle<int> middleArea(int step) const; // the middle of the ring it is on
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

  private:
    float scaleFactor() const { return (float) getWidth() / 672.0f; }
    juce::Point<float> ringCentre(int ring) const;
    int stepAt(juce::Point<float>) const;
    void setHover(int step) { if (step != hover_) { hover_ = step; repaint(); } }
    juce::String describe(const SeqStep&, float& fill, bool& bright, bool& dimBar) const;
    void paintReadout(juce::Graphics&, int ring);
    int effectiveGate(const SeqStep&) const;
    int laneValue(const SeqStep&) const;
    void setLaneValue(int index, int value);
    static const char* laneName(Lane);

    StepSequencer& seq_;
    SeqStep steps_[StepSequencer::kMaxSteps];
    int len_ = 0, playing_ = -1, page_ = 0, hover_ = -1;
    int dragIdx_ = -1, dragStartY_ = 0, dragStartValue_ = 0;
    bool dragged_ = false;
    Lane lane_ = Lane::Pitch;
    int scale_ = -1, root_ = 0, loopLen_ = 0;
    float globalGate_ = 0.5f;
    float wheel_ = 0.0f;
};

// The transpose sequencer's ring: drag up/down or wheel = semitones (-24..+24), double-click = 0.
class TransposeRing : public juce::Component
{
  public:
    explicit TransposeRing(Transposer& t) : tr_(t) {}
    void refresh(int steps, bool on);
    juce::Point<float> stepCentre(int step) const;
    juce::Rectangle<int> stepArea(int step) const;
    juce::Rectangle<int> middleArea() const;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

  private:
    float scaleFactor() const { return (float) getWidth() / 336.0f; }
    juce::Point<float> ringCentre() const { return {168.0f * scaleFactor(), 156.0f * scaleFactor()}; }
    int stepAt(juce::Point<float>) const;
    void setHover(int step) { if (step != hover_) { hover_ = step; repaint(); } }
    Transposer& tr_;
    int value_[Transposer::kSteps] {};
    int playing_ = -1, used_ = Transposer::kSteps, hover_ = -1;
    bool on_ = true;
    int dragIdx_ = -1, dragStartY_ = 0, dragStartValue_ = 0;
    float wheel_ = 0.0f;
};

// The adder: melody + transpose + keys = sum, snapped to the scale = the note sent to Logic. Display only (its buttons and lists
// belong to the editor and lie on top).
class AdderView : public juce::Component
{
  public:
    AdderView() { setInterceptsMouseClicks(false, false); }
    void refresh(const AdderReadout&, int keys, bool keysOn, bool transposeOn, bool scaleOn);
    void paint(juce::Graphics&) override;
    juce::Rectangle<int> nodeArea(int node) const; // 0 melody, 1 transpose, 2 keys, 3 sum, 4 out
    juce::String shown() const { return text_[0] + " " + text_[1] + " " + text_[2] + " " + text_[3] + " " + text_[4]; } // for the checks

  private:
    juce::String text_[5] {"-", "-", "0", "-", "-"};
    bool sounding_ = false, keysOn_ = false, transposeOn_ = true, scaleOn_ = false;
};
