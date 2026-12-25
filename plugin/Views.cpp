#include "Views.h"

using namespace PdStyle;

juce::String noteName(int n)
{
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const int octave = (int) std::floor(n / 12.0);
    return juce::String(names[n - octave * 12]) + juce::String(octave - 2);
}

juce::String intervalName(int v) { return (v > 0 ? "+" : "") + juce::String(v); }

namespace
{
// hides the ring's line where a button goes (before the button's own dimming, or the line would show through a dimmed one)
void clearStep(juce::Graphics& g, juce::Point<float> c, float s)
{
    g.setColour(panel());
    g.fillEllipse(juce::Rectangle<float>(RingShape::buttonR * 2.0f * s, RingShape::buttonR * 2.0f * s).withCentre(c));
}

// one step button: `fill` 0..1 is the lane's value (used in every lane but the pitch), text in the middle, number beside it
struct StepLook { bool playing = false, inUse = true, quiet = false, bright = true, pointed = false; float fill = -1.0f; bool dimBar = false; };

void drawStep(juce::Graphics& g, juce::Point<float> c, juce::Point<float> numberAt, int number, const juce::String& words, const StepLook& k, float s)
{
    const float r = RingShape::buttonR * s, line = juce::jmax(1.0f, s);
    const juce::Rectangle<float> box(c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    if (k.playing)
    {
        g.setColour(lamp().withAlpha(0.13f)); g.fillEllipse(box.expanded(7.0f * s));
        g.setColour(lamp().withAlpha(0.16f)); g.fillEllipse(box.expanded(3.5f * s));
    }
    if (!k.inUse)
    {
        juce::Path p, dotted;
        p.addEllipse(box.reduced(0.5f));
        const float dashes[] = {2.0f * s, 3.0f * s};
        juce::PathStrokeType(0.8f * line).createDashedStroke(dotted, p, dashes, 2);
        g.setColour(faint());
        g.fillPath(dotted);
    }
    else
    {
        g.setColour(k.playing && k.fill < 0.0f ? lampFill() : cell());
        g.fillEllipse(box);
        if (k.fill > 0.0f)
        {
            juce::Path clip; clip.addEllipse(box);
            juce::Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(clip);
            const float h = box.getHeight() * juce::jmin(1.0f, k.fill);
            g.setColour(k.playing ? lamp().withAlpha(0.55f) : gold().withAlpha(k.dimBar ? 0.22f : 0.45f));
            g.fillRect(box.getX(), box.getBottom() - h, box.getWidth(), h);
        }
        g.setColour(k.playing ? lamp() : gold().withAlpha(k.quiet ? 0.6f : 1.0f));
        g.drawEllipse(box.reduced(0.5f), (k.playing ? 2.0f : 0.9f) * line);
        textAt(g, words, fitted(words, r * 1.7f, 13.5f * s, 0.0f, true), c.x, c.y + 4.8f * s, k.quiet || !k.bright ? muted() : text());
    }
    if (k.pointed)
    {
        g.setColour(text());
        g.drawEllipse(box.reduced(2.5f * s), 1.3f * line);
    }
    textAt(g, juce::String(number), font(9.5f * s), numberAt.x, numberAt.y + 3.4f * s, k.playing ? lamp() : k.inUse ? muted() : faint());
}

void drawTrack(juce::Graphics& g, juce::Point<float> c, float s)
{
    const float r = RingShape::trackR * s;
    g.setColour(gold().withAlpha(0.55f));
    g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f * juce::jmax(1.0f, s));
}

void drawCentre(juce::Graphics& g, juce::Point<float> c, float s, const juce::String& top, const juce::String& mid, const juce::String& big, juce::Colour col, const juce::String& small = {})
{
    const float room = 96.0f * s;
    textAt(g, top, fitted(top, room, 10.0f * s, 1.2f * s), c.x, c.y - 22.0f * s, muted());
    textAt(g, mid, fitted(mid, room, 10.0f * s, 1.2f * s), c.x, c.y - 6.0f * s, goldText());
    textAt(g, big, fitted(big, room, 28.0f * s, 0.0f, true, 0.5f), c.x, c.y + 26.0f * s, col);
    if (small.isNotEmpty()) textAt(g, small, fitted(small, room, 8.5f * s, 0.8f * s), c.x, c.y + 42.0f * s, muted());
}
} // namespace

// ---- melody -----------------------------------------------------------------------------------------------------------
juce::Point<float> MelodyRings::ringCentre(int ring) const
{
    const float s = scaleFactor();
    return {(ring == 0 ? 165.0f : 507.0f) * s, 156.0f * s};
}

juce::Point<float> MelodyRings::stepCentre(int step) const
{
    const int i = step - page_ * 16;
    return RingShape::at(ringCentre(i / 8), i % 8, RingShape::trackR * scaleFactor());
}

int MelodyRings::stepAt(juce::Point<float> p) const
{
    for (int i = 0; i < 16; ++i)
        if (p.getDistanceFrom(stepCentre(page_ * 16 + i)) <= RingShape::buttonR * 1.25f * scaleFactor()) return page_ * 16 + i;
    return -1;
}

void MelodyRings::refresh()
{
    SeqStep fresh[StepSequencer::kMaxSteps];
    int len = 0, playing = -1;
    seq_.snapshot(fresh, len, playing);
    bool changed = len != len_ || playing != playing_;
    for (int i = 0; i < StepSequencer::kMaxSteps && !changed; ++i)
    {
        const auto& a = fresh[i]; const auto& b = steps_[i];
        changed = a.note != b.note || a.rest != b.rest || a.prob != b.prob || a.ratchet != b.ratchet || a.gate != b.gate || a.accent != b.accent
                  || a.octChance != b.octChance || a.condA != b.condA || a.condB != b.condB;
    }
    if (!changed) return;
    std::copy(std::begin(fresh), std::end(fresh), std::begin(steps_));
    len_ = len; playing_ = playing;
    repaint();
}

void MelodyRings::setPage(int p)
{
    p = juce::jlimit(0, 1, p);
    if (p == page_) return;
    page_ = p; hover_ = -1; dragIdx_ = -1;
    repaint();
}

const char* MelodyRings::laneName(Lane l)
{
    switch (l)
    {
        case Lane::Pitch: return "PITCH";   case Lane::Prob: return "PROB";     case Lane::Ratchet: return "RATCH";
        case Lane::Gate: return "GATE";     case Lane::Accent: return "ACCENT"; case Lane::Oct: return "OCT";
        case Lane::Cond: return "COND";
    }
    return "";
}

int MelodyRings::effectiveGate(const SeqStep& st) const
{
    return st.gate > 0 ? (int) st.gate : juce::jlimit(5, 100, juce::roundToInt(globalGate_ * 100.0f));
}

int MelodyRings::laneValue(const SeqStep& st) const
{
    switch (lane_)
    {
        case Lane::Pitch:   return st.note;
        case Lane::Prob:    return st.prob;
        case Lane::Ratchet: return st.ratchet;
        case Lane::Gate:    return effectiveGate(st);
        case Lane::Oct:     return st.octChance;
        case Lane::Cond:    return StepSequencer::conditionToIndex(st.condA, st.condB);
        case Lane::Accent:  return st.accent ? 1 : 0;
    }
    return 0;
}

void MelodyRings::setLaneValue(int i, int v)
{
    switch (lane_)
    {
        case Lane::Prob:    seq_.setProb(i, juce::jlimit(0, 100, v)); break;
        case Lane::Ratchet: seq_.setRatchet(i, juce::jlimit(1, StepSequencer::kMaxRatchet, v)); break;
        case Lane::Gate:    seq_.setStepGate(i, juce::jlimit(5, 100, v)); break;
        case Lane::Oct:     seq_.setOctChance(i, juce::jlimit(0, 100, v)); break;
        case Lane::Cond:
        {
            int a = 1, b = 1;
            StepSequencer::conditionFromIndex(juce::jlimit(0, StepSequencer::kNumConditions - 1, v), a, b);
            seq_.setCondition(i, a, b);
            break;
        }
        case Lane::Pitch: case Lane::Accent: break;
    }
}

juce::String MelodyRings::describe(const SeqStep& st, float& fill, bool& bright, bool& dimBar) const
{
    fill = 0.0f; bright = true; dimBar = false;
    switch (lane_)
    {
        case Lane::Pitch:   fill = -1.0f; return noteName(st.note);
        case Lane::Prob:    fill = st.prob / 100.0f; return juce::String(st.prob) + "%";
        case Lane::Ratchet: fill = (st.ratchet - 1) / 7.0f; bright = st.ratchet > 1; return "x" + juce::String(st.ratchet);
        case Lane::Gate:    fill = effectiveGate(st) / 100.0f; bright = st.gate > 0; dimBar = st.gate == 0; return juce::String(effectiveGate(st)) + "%";
        case Lane::Accent:  fill = st.accent ? 1.0f : 0.0f; bright = st.accent; return st.accent ? "ACC" : "off";
        case Lane::Oct:     fill = st.octChance / 100.0f; bright = st.octChance > 0; return juce::String(st.octChance) + "%";
        case Lane::Cond:    bright = st.condB > 1; return st.condB > 1 ? juce::String(st.condA) + ":" + juce::String(st.condB) : juce::String("ALL");
    }
    return {};
}

void MelodyRings::paint(juce::Graphics& g)
{
    const float s = scaleFactor();
    const int loop = loopLen_ <= 0 ? len_ : juce::jmin(loopLen_, len_);
    const int pointed = dragIdx_ >= 0 ? dragIdx_ : hover_;
    for (int ring = 0; ring < 2; ++ring)
    {
        const auto c = ringCentre(ring);
        drawTrack(g, c, s);
        for (int slot = 0; slot < 8; ++slot)
        {
            const int i = page_ * 16 + ring * 8 + slot;
            StepLook k;
            k.inUse = i < len_;
            k.playing = k.inUse && i == playing_;
            k.pointed = i == pointed;
            juce::String words;
            if (k.inUse)
            {
                words = describe(steps_[i], k.fill, k.bright, k.dimBar);
                if (steps_[i].rest) { words = juce::String::fromUTF8("\xe2\x80\x93"); k.quiet = true; k.fill = -1.0f; }
            }
            const bool outside = k.inUse && i >= loop; // beyond STEPS: dimmed, still editable
            clearStep(g, RingShape::at(c, slot, RingShape::trackR * s), s);
            if (outside) g.beginTransparencyLayer(0.4f);
            drawStep(g, RingShape::at(c, slot, RingShape::trackR * s), RingShape::at(c, slot, RingShape::numberR * s), i + 1, words, k, s);
            if (outside) g.endTransparencyLayer();
        }
        paintReadout(g, ring);
    }
}

// The middle of a ring describes the step under the mouse if that is on it, else the playing step if that is on it, else it names the lane.
void MelodyRings::paintReadout(juce::Graphics& g, int ring)
{
    const float s = scaleFactor();
    const auto c = ringCentre(ring);
    const int pointed = dragIdx_ >= 0 ? dragIdx_ : hover_;
    auto here = [&](int step) { return step >= 0 && step / 8 == page_ * 2 + ring; };
    const int shown = here(pointed) ? pointed : (playing_ < len_ && here(playing_)) ? playing_ : -1;
    if (shown < 0) { textAt(g, laneName(lane_), font(13.0f * s, 1.0f * s, true), c.x, c.y + 5.0f * s, goldText()); return; }
    float fill = 0.0f; bool bright = true, dimBar = false;
    juce::String words = shown >= len_ ? "EMPTY" : steps_[shown].rest ? "REST" : describe(steps_[shown], fill, bright, dimBar);
    const bool plain = shown < len_ && !steps_[shown].rest;
    drawCentre(g, c, s, "STEP " + juce::String(shown + 1), laneName(lane_), words, plain && bright ? text() : muted(),
               plain && lane_ == Lane::Gate && steps_[shown].gate == 0 ? "FOLLOWS KNOB" : "");
}

void MelodyRings::mouseDown(const juce::MouseEvent& e)
{
    dragIdx_ = stepAt(e.position);
    dragged_ = false;
    dragStartY_ = e.y;
    dragStartValue_ = dragIdx_ >= 0 && dragIdx_ < len_ ? laneValue(steps_[dragIdx_]) : 60;
    hover_ = dragIdx_;
    repaint();
}

void MelodyRings::mouseMove(const juce::MouseEvent& e) { setHover(stepAt(e.position)); }
void MelodyRings::mouseExit(const juce::MouseEvent&) { if (dragIdx_ < 0) setHover(-1); }

void MelodyRings::mouseDrag(const juce::MouseEvent& e)
{
    if (dragIdx_ < 0 || dragIdx_ >= len_ || steps_[dragIdx_].rest || lane_ == Lane::Accent) return;
    const int dy = dragStartY_ - e.y;
    if (std::abs(dy) > 4) dragged_ = true;
    if (!dragged_) return;
    switch (lane_)
    {
        case Lane::Pitch: // with a scale set, the stored note snaps to a scale tone while dragging
            seq_.setNote(dragIdx_, StepSequencer::quantizeNote(juce::jlimit(0, 127, dragStartValue_ + dy / 6), root_, scale_));
            break;
        case Lane::Prob: case Lane::Gate: case Lane::Oct: setLaneValue(dragIdx_, dragStartValue_ + dy); break; // 1 pixel = 1 %
        case Lane::Ratchet: setLaneValue(dragIdx_, dragStartValue_ + dy / 12); break;
        case Lane::Cond:    setLaneValue(dragIdx_, dragStartValue_ + dy / 6); break;
        case Lane::Accent:  break;
    }
    refresh();
}

void MelodyRings::mouseUp(const juce::MouseEvent& e)
{
    if (!dragged_ && dragIdx_ >= 0 && stepAt(e.position) == dragIdx_)
    {
        if (lane_ == Lane::Pitch) seq_.toggleRest(dragIdx_);
        else if (lane_ == Lane::Accent) seq_.toggleAccent(dragIdx_); // in the other lanes a plain click does nothing
        refresh();
    }
    dragIdx_ = -1;
    hover_ = stepAt(e.position);
    repaint();
}

void MelodyRings::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int i = stepAt(e.position);
    if (i < 0 || i >= len_) return;
    switch (lane_)
    {
        case Lane::Prob:    seq_.setProb(i, 100); break;
        case Lane::Ratchet: seq_.setRatchet(i, 1); break;
        case Lane::Gate:    seq_.setStepGate(i, 0); break;
        case Lane::Oct:     seq_.setOctChance(i, 0); break;
        case Lane::Cond:    seq_.setCondition(i, 1, 1); break;
        case Lane::Pitch: case Lane::Accent: return;
    }
    refresh();
}

// A wheel notch, or enough of a trackpad's many small movements to make one: -1, 0 or +1
static int notch(const juce::MouseWheelDetails& w, float& sum)
{
    if (!w.isSmooth) return w.deltaY > 0.0f ? 1 : w.deltaY < 0.0f ? -1 : 0;
    if (w.isInertial) return 0;
    sum += w.deltaY;
    if (std::abs(sum) < 0.08f) return 0;
    const int up = sum > 0.0f ? 1 : -1;
    sum = 0.0f;
    return up;
}

void MelodyRings::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = stepAt(e.position);
    if (i < 0 || i >= len_ || steps_[i].rest) return;
    const int up = notch(w, wheel_);
    if (up == 0) return;
    switch (lane_)
    {
        case Lane::Pitch:   seq_.setNote(i, StepSequencer::scaleStep(steps_[i].note, up, root_, scale_)); break; // one scale step per notch
        case Lane::Prob: case Lane::Gate: case Lane::Oct: setLaneValue(i, laneValue(steps_[i]) + 5 * up); break;
        case Lane::Ratchet: case Lane::Cond: setLaneValue(i, laneValue(steps_[i]) + up); break;
        case Lane::Accent:  return;
    }
    refresh();
}

// ---- transpose --------------------------------------------------------------------------------------------------------
juce::Point<float> TransposeRing::stepCentre(int step) const { return RingShape::at(ringCentre(), step, RingShape::trackR * scaleFactor()); }

int TransposeRing::stepAt(juce::Point<float> p) const
{
    for (int i = 0; i < Transposer::kSteps; ++i)
        if (p.getDistanceFrom(stepCentre(i)) <= RingShape::buttonR * 1.25f * scaleFactor()) return i;
    return -1;
}

void TransposeRing::refresh(int steps, bool on)
{
    const int playing = tr_.playingStep();
    bool changed = playing != playing_ || steps != used_ || on != on_;
    for (int i = 0; i < Transposer::kSteps; ++i)
    {
        const int v = tr_.interval(i);
        if (v != value_[i]) { value_[i] = v; changed = true; }
    }
    playing_ = playing; used_ = steps; on_ = on;
    if (changed) repaint();
}

void TransposeRing::paint(juce::Graphics& g)
{
    const float s = scaleFactor();
    const auto c = ringCentre();
    const int pointed = dragIdx_ >= 0 ? dragIdx_ : hover_;
    if (!on_) g.beginTransparencyLayer(0.45f); // switched off: it adds nothing, but still moves and can be edited
    drawTrack(g, c, s);
    for (int i = 0; i < Transposer::kSteps; ++i)
    {
        StepLook k;
        k.playing = i == playing_;
        k.pointed = i == pointed;
        const bool outside = i >= used_;
        clearStep(g, stepCentre(i), s);
        if (outside) g.beginTransparencyLayer(0.4f);
        drawStep(g, stepCentre(i), RingShape::at(c, i, RingShape::numberR * s), i + 1, intervalName(value_[i]), k, s);
        if (outside) g.endTransparencyLayer();
    }
    const int shown = pointed >= 0 ? pointed : playing_;
    if (shown < 0) textAt(g, "SEMITONES", font(13.0f * s, 1.0f * s, true), c.x, c.y + 5.0f * s, goldText());
    else drawCentre(g, c, s, "STEP " + juce::String(shown + 1), "SEMITONES", intervalName(value_[shown]), text());
    if (!on_) g.endTransparencyLayer();
}

void TransposeRing::mouseDown(const juce::MouseEvent& e)
{
    dragIdx_ = stepAt(e.position);
    dragStartY_ = e.y;
    dragStartValue_ = dragIdx_ >= 0 ? tr_.interval(dragIdx_) : 0;
    hover_ = dragIdx_;
    repaint();
}
void TransposeRing::mouseDrag(const juce::MouseEvent& e)
{
    if (dragIdx_ < 0) return;
    tr_.setInterval(dragIdx_, dragStartValue_ + (dragStartY_ - e.y) / 6); // 6 pixels per semitone, like the melody's pitch
    refresh(used_, on_);
}
void TransposeRing::mouseUp(const juce::MouseEvent& e) { dragIdx_ = -1; hover_ = stepAt(e.position); repaint(); }
void TransposeRing::mouseMove(const juce::MouseEvent& e) { setHover(stepAt(e.position)); }
void TransposeRing::mouseExit(const juce::MouseEvent&) { if (dragIdx_ < 0) setHover(-1); }
void TransposeRing::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int i = stepAt(e.position);
    if (i >= 0) { tr_.setInterval(i, 0); dragIdx_ = -1; refresh(used_, on_); }
}
void TransposeRing::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = stepAt(e.position), up = i >= 0 ? notch(w, wheel_) : 0;
    if (up != 0) { tr_.setInterval(i, tr_.interval(i) + up); refresh(used_, on_); }
}

// ---- adder ------------------------------------------------------------------------------------------------------------
void AdderView::refresh(const AdderReadout& a, int keys, bool keysOn, bool transposeOn, bool scaleOn)
{
    const juce::String none = juce::String::fromUTF8("\xe2\x80\x93");
    const juce::String t[5] = {a.valid ? noteName(a.melody) : none, a.valid ? intervalName(a.transpose) : none, intervalName(keys),
                               a.valid ? noteName(a.sum) : none, a.valid ? noteName(a.out) : none};
    bool changed = a.sounding != sounding_ || keysOn != keysOn_ || transposeOn != transposeOn_ || scaleOn != scaleOn_;
    for (int i = 0; i < 5; ++i) if (t[i] != text_[i]) { text_[i] = t[i]; changed = true; }
    sounding_ = a.sounding; keysOn_ = keysOn; transposeOn_ = transposeOn; scaleOn_ = scaleOn;
    if (changed) repaint();
}

void AdderView::paint(juce::Graphics& g)
{
    const float s = (float) getWidth() / 180.0f, line = juce::jmax(1.0f, s), x = 90.0f * s;
    auto wire = [&](float from, float to) { g.setColour(gold()); g.fillRect(x - 0.45f * line, from * s, 0.9f * line, (to - from) * s); };
    // (y counted from the top of the adder's frame, which is 54 units down the window)
    wire(83, 88); wire(104, 109); wire(169, 174); wire(190, 195); wire(255, 262); wire(294, 300); wire(316, 321); wire(381, 398); wire(480, 498);
    auto sign = [&](float y, const char* t) {
        g.setColour(gold());
        g.drawEllipse(x - 8.0f * s, (y - 8.0f) * s, 16.0f * s, 16.0f * s, 0.9f * line);
        textAt(g, t, font(12.0f * s), x, (y + 4.2f) * s, goldText());
    };
    sign(96, "+"); sign(182, "+"); sign(308, "=");
    auto node = [&](float y, float r, const char* label, const juce::String& words, bool lit, bool dim) {
        const float R = r * s, cy = y * s;
        g.setColour(lit ? lampFill() : cell());
        g.fillEllipse(x - R, cy - R, R * 2.0f, R * 2.0f);
        g.setColour(lit ? lamp() : gold().withAlpha(dim ? 0.5f : 1.0f));
        g.drawEllipse(x - R + 0.5f, cy - R + 0.5f, R * 2.0f - 1.0f, R * 2.0f - 1.0f, (lit ? 2.0f : 0.9f) * line);
        textAt(g, words, fitted(words, R * 1.7f, 15.0f * s, 0.0f, true), x, cy + 5.5f * s, dim ? muted() : text());
        textAt(g, label, font(9.5f * s, 1.2f * s), x, cy - R - 7.0f * s, goldText());
    };
    node(62, 21, "MELODY", text_[0], false, false);
    node(148, 21, "TRANSPOSE", text_[1], false, !transposeOn_);
    node(234, 21, "KEYS", text_[2], false, !keysOn_);
    node(360, 21, "SUM", text_[3], false, false);
    textAt(g, "SNAP TO SCALE", font(9.5f * s, 1.2f * s), x, 413.0f * s, scaleOn_ ? goldText() : muted());
    node(542, 25, "OUT", text_[4], sounding_, false);
    textAt(g, "TO LOGIC", font(9.5f * s, 1.2f * s), x, 589.0f * s, muted());
}
