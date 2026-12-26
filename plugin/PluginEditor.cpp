// Clocked Tone's window. The look and most of the melody's controls come from particledots' dotriaconta-tone 0.31.1.
#include "PluginEditor.h"

using namespace PdStyle;

namespace
{
// columns and rows of the panel, in design units
constexpr float kMelodyX = 14, kRingW = 330, kMelodyBX = 356, kMelodyW = 672, kAdderX = 698, kAdderW = 180, kTrX = 890, kTrW = 336;
constexpr float kTop = 54, kRingH = 310;
constexpr float kRow[4] = {373, 446, 519, 592}, kRowH[4] = {64, 64, 64, 92};
constexpr float kBtnH = 24;
}

juce::Rectangle<int> ClockedToneEditor::at(float x, float y, float w, float h) const
{
    const float s = (float) getWidth() / (float) kW;
    return juce::Rectangle<int>::leftTopRightBottom(juce::roundToInt(x * s), juce::roundToInt(y * s), juce::roundToInt((x + w) * s), juce::roundToInt((y + h) * s));
}

ClockedToneEditor::Knob& ClockedToneEditor::addKnob(const char* id, const char* label, Kind kind)
{
    auto k = std::make_unique<Knob>();
    auto& s = k->slider;
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    s.setMouseDragSensitivity(250);
    s.setComponentID(id); // the control this knob drives (tests/panel_check.cpp finds it by this)
    k->attach = std::make_unique<APVTS::SliderAttachment>(proc_.apvts, id, s); // first: it installs its own text functions, replaced below

    const auto number = [](const juce::String& t) { return (double) t.retainCharacters("0123456789.").getFloatValue(); };
    s.valueFromTextFunction = number;
    switch (kind)
    {
        case Kind::Int:     s.textFromValueFunction = [](double v) { return juce::String(juce::roundToInt(v)); }; break;
        case Kind::Percent:
            s.textFromValueFunction = [](double v) { return juce::String(juce::roundToInt(v * 100.0)) + "%"; };
            s.valueFromTextFunction = [number](const juce::String& t) { return number(t) / 100.0; };
            break;
        case Kind::Steps: // 0 = the whole pattern
            s.textFromValueFunction = [](double v) { const int n = juce::roundToInt(v); return n == 0 ? juce::String("ALL") : juce::String(n); };
            break;
        case Kind::Seed: // 0 = different every time
            s.textFromValueFunction = [](double v) { const int n = juce::roundToInt(v); return n == 0 ? juce::String("RANDOM") : juce::String(n); };
            break;
        case Kind::Swing:   s.textFromValueFunction = [](double v) { return juce::String(v, 1).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + "%"; }; break;
        case Kind::Divide:  s.textFromValueFunction = [](double v) { return juce::String::fromUTF8("\xc3\xb7 ") + juce::String(juce::roundToInt(v)); }; break;
        case Kind::Every:   s.textFromValueFunction = [](double v) { const int n = juce::roundToInt(v); return juce::String(n) + (n == 1 ? " STEP" : " STEPS"); }; break;
    }
    s.updateText();
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(proc_.apvts.getParameter(id))) s.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));

    auto& n = k->name;
    n.setText(label, juce::dontSendNotification);
    n.setJustificationType(juce::Justification::centred);
    n.setColour(juce::Label::textColourId, text());
    n.getProperties().set("spacing", 0.8f);
    n.getProperties().set("bold", true);
    n.setBorderSize(juce::BorderSize<int>(0));
    n.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(s);
    addAndMakeVisible(n);
    knobs_.push_back(std::move(k));
    return *knobs_.back();
}

void ClockedToneEditor::addLabel(juce::Label& l, const char* words, bool rowCaption, juce::Justification just)
{
    l.setText(words, juce::dontSendNotification);
    l.setJustificationType(just);
    l.setColour(juce::Label::textColourId, rowCaption ? goldText() : muted());
    l.getProperties().set("spacing", 1.0f);
    l.setBorderSize(juce::BorderSize<int>(0));
    l.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(l);
}

void ClockedToneEditor::addList(juce::ComboBox& box, const char* id)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(proc_.apvts.getParameter(id))) box.addItemList(choice->choices, 1);
    box.setComponentID(id);
    addAndMakeVisible(box);
    listAtt_.push_back(std::make_unique<APVTS::ComboBoxAttachment>(proc_.apvts, id, box));
}

void ClockedToneEditor::addSwitch(juce::TextButton& b, const char* id)
{
    b.setClickingTogglesState(true);
    b.getProperties().set("lamp", true);
    addAndMakeVisible(b);
    if (id == nullptr) return;
    b.setComponentID(id);
    switchAtt_.push_back(std::make_unique<APVTS::ButtonAttachment>(proc_.apvts, id, b));
}

void ClockedToneEditor::joinPill(std::initializer_list<juce::TextButton*> buttons, int group)
{
    int n = 0;
    for (auto* b : buttons)
    {
        ++n;
        b->getProperties().set("seg", n == 1 ? 1 : n == (int) buttons.size() ? 3 : 2);
        b->setClickingTogglesState(true);
        b->setRadioGroupId(group, juce::dontSendNotification);
        addAndMakeVisible(*b);
    }
}

void ClockedToneEditor::ask(const juce::String& title, const juce::String& words, const juce::String& yes, std::function<void()> action, std::function<void()> cancelled)
{
    juce::Component::SafePointer<ClockedToneEditor> self(this);
    juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::NoIcon, title, words, yes, "CANCEL", this),
                                 juce::ModalCallbackFunction::create([self, action, cancelled](int r) {
                                     if (self == nullptr) return;
                                     if (r == 1) action(); else if (cancelled) cancelled();
                                 }));
}

ClockedToneEditor::ClockedToneEditor(ClockedToneProcessor& p)
    : juce::AudioProcessorEditor(&p), proc_(p), rings_(p.sequencer()), trRing_(p.transposer())
{
    setLookAndFeel(&look_);
    setOpaque(true);
    addAndMakeVisible(backdrop_); // first child: everything else is drawn over the fixed artwork
    addAndMakeVisible(rings_);
    addAndMakeVisible(adder_);
    addAndMakeVisible(trRing_);

    // ---- header ----
    for (auto* b : {&presetPrev_, &presetNext_, &presetSave_}) addAndMakeVisible(*b);
    presetPrev_.onClick = [this] { stepPreset(-1); };
    presetNext_.onClick = [this] { stepPreset(1); };
    presetSave_.onClick = [this] { savePreset(); };
    presetBox_.setName("Preset");
    presetBox_.setTextWhenNothingSelected("PRESET");
    addAndMakeVisible(presetBox_);
    zoomBox_.setName("Zoom");
    for (int z : WindowSize::kZooms) zoomBox_.addItem("ZOOM " + juce::String(z) + "%", z);
    zoomBox_.onChange = [this] {
        const int z = zoomBox_.getSelectedId();
        if (z <= 0) return;
        applyZoom(z / 100.0);
        WindowSize::save(proc_.getWindowFile(), z / 100.0);
    };
    addAndMakeVisible(zoomBox_);

    // ---- melody steps ----
    {
        using L = MelodyRings::Lane;
        const char* names[] = {"PITCH", "PROB", "RATCH", "GATE", "ACCENT", "OCT", "COND"};
        const L lanes[] = {L::Pitch, L::Prob, L::Ratchet, L::Gate, L::Accent, L::Oct, L::Cond};
        for (int i = 0; i < 7; ++i)
        {
            lane_[i].setButtonText(names[i]);
            const L lane = lanes[i];
            lane_[i].onClick = [this, i, lane] { if (lane_[i].getToggleState()) rings_.setLane(lane); };
        }
        joinPill({&lane_[0], &lane_[1], &lane_[2], &lane_[3], &lane_[4], &lane_[5], &lane_[6]}, 1001);
        lane_[0].setToggleState(true, juce::dontSendNotification);
        page_[0].setButtonText("1-16"); page_[1].setButtonText("17-32");
        joinPill({&page_[0], &page_[1]}, 1002);
        page_[0].setToggleState(true, juce::dontSendNotification);
        for (int i = 0; i < 2; ++i) page_[i].onClick = [this, i] { if (page_[i].getToggleState()) showPage(i); };
    }
    addLabel(laneL_, "LANE", true); addLabel(showL_, "SHOW", false); addLabel(editL_, "EDIT", true);
    addSwitch(rec_, nullptr);
    rec_.getProperties().set("red", true);
    rec_.onClick = [this] { proc_.setSeqRecording(rec_.getToggleState()); };
    for (auto* b : {&rest_, &del_, &clear_, &random_, &retrig_}) addAndMakeVisible(*b);
    rest_.onClick = [this] { proc_.sequencer().addRest(); rings_.refresh(); };
    del_.onClick = [this] { proc_.sequencer().deleteLast(); rings_.refresh(); };
    clear_.onClick = [this] { proc_.sequencer().clear(); rings_.refresh(); };
    random_.onClick = [this] {
        auto doIt = [this] { proc_.randomizePattern(); rings_.refresh(); refreshSlots(); };
        if (proc_.sequencer().length() == 0) { doIt(); return; }
        ask("REPLACE PATTERN?", "Melody pattern " + juce::String(proc_.getPatternSlot() + 1) + " will be replaced with random notes and rests.", "REPLACE", doIt);
    };

    // ---- melody play and order ----
    addLabel(playL_, "PLAY", true); addLabel(syncL_, "SYNC", false); addLabel(stepL_, "STEP", false); addLabel(dirL_, "DIRECTION", true); addLabel(octL_, "OCT JUMP", false);
    addSwitch(play_, "seq_play"); addSwitch(mute_, "seq_mute"); addSwitch(ends_, "seq_pendrep");
    retrig_.onClick = [this] { proc_.requestStep1(); };
    addList(sync_, "seq_sync"); addList(div_, "seq_div"); addList(dir_, "seq_dir"); addList(oct_, "seq_octmode");
    addSwitch(chance_, nullptr);
    chance_.onClick = [this] { showChance(chance_.getToggleState()); };

    // ---- melody patterns ----
    addLabel(patL_, "PATTERN", true); addLabel(chainL_, "CHAIN", true); addLabel(repeatL_, "SLOT 1 PLAYS", false);
    addLabel(chainOrder_, "", false, juce::Justification::centredLeft);
    chainOrder_.getProperties().set("spacing", 0.3f);
    for (int i = 0; i < ClockedToneProcessor::kPatternSlots; ++i)
    {
        slot_[i].setButtonText(juce::String(i + 1));
        slot_[i].onClick = [this, i] { slotClicked(i); };
        addAndMakeVisible(slot_[i]);
    }
    addAndMakeVisible(copy_);
    copy_.setClickingTogglesState(true);
    copy_.onClick = [this] { setCopyMode(copy_.getToggleState()); };
    addSwitch(chain_, nullptr);
    chain_.onClick = [this] { proc_.setChain(chain_.getToggleState()); refreshChain(); };
    for (int n = 1; n <= StepSequencer::kMaxRepeats; ++n) repeat_.addItem(juce::String(n) + "x", n);
    repeat_.setName("Slot plays");
    repeat_.onChange = [this] { proc_.setSlotRepeats(proc_.getPatternSlot(), repeat_.getSelectedId()); refreshChain(); };
    addAndMakeVisible(repeat_);
    addSwitch(loopEnd_, nullptr);
    loopEnd_.onClick = [this] { proc_.setSlotAtLoopEnd(loopEnd_.getToggleState()); refreshSlots(); };

    melodyKnobs_ = {&addKnob("seq_loop", "STEPS", Kind::Steps),   &addKnob("seq_divide", "DIVIDE", Kind::Divide), &addKnob("seq_gate", "GATE", Kind::Percent),
                    &addKnob("seq_swing", "SWING", Kind::Swing),  &addKnob("seq_prob", "PROB", Kind::Percent),    &addKnob("seq_accent", "ACCENT", Kind::Percent),
                    &addKnob("seq_seed", "SEED", Kind::Seed)};

    // ---- adder ----
    addSwitch(xpose_, "seq_xpose");
    addAndMakeVisible(xposeReset_);
    xposeReset_.onClick = [this] { proc_.setKeyTranspose(0); };
    addList(scale_, "seq_scale"); addList(root_, "seq_root");
    addLabel(rootL_, "ROOT", false);

    // ---- transpose ----
    moves_[0].setButtonText("EACH PHRASE"); moves_[1].setButtonText("EVERY N STEPS"); moves_[2].setButtonText("OWN CLOCK");
    joinPill({&moves_[0], &moves_[1], &moves_[2]}, 1003);
    if (auto* choice = proc_.apvts.getParameter("tr_moves"))
        movesAtt_ = std::make_unique<juce::ParameterAttachment>(*choice, [this](float v) {
            moves_[juce::jlimit(0, 2, juce::roundToInt(v))].setToggleState(true, juce::dontSendNotification);
        });
    for (int i = 0; i < 3; ++i)
    {
        moves_[i].setComponentID("tr_moves=" + juce::String(i));
        moves_[i].onClick = [this, i] { if (moves_[i].getToggleState()) movesAtt_->setValueAsCompleteGesture((float) i); };
    }
    movesAtt_->sendInitialUpdate();
    addLabel(clockL_, "CLOCK", false, juce::Justification::centredLeft); addLabel(cycleL_, "LOGIC CYCLE", false, juce::Justification::centredLeft);
    addList(clock_, "tr_clock"); addList(cycle_, "tr_cycle"); addList(trDir_, "tr_dir");
    addSwitch(trOn_, "tr_on"); addSwitch(trEnds_, "tr_ends");
    for (auto* b : {&trRetrig_, &trCopy_, &trClear_, &trRandom_}) addAndMakeVisible(*b);
    trRetrig_.onClick = [this] { proc_.transposer().requestStep1(); };
    for (int i = 0; i < ClockedToneProcessor::kTransposeSlots; ++i)
    {
        trSlot_[i].setButtonText(juce::String(i + 1));
        trSlot_[i].onClick = [this, i] { transposeSlotClicked(i); };
        addAndMakeVisible(trSlot_[i]);
    }
    trCopy_.setClickingTogglesState(true);
    trCopy_.onClick = [this] { setTransposeCopyMode(trCopy_.getToggleState()); };
    trClear_.onClick = [this] { proc_.clearTranspose(); };
    trRandom_.onClick = [this] {
        auto doIt = [this] { proc_.randomizeTranspose(); };
        const int cur = proc_.getTransposeSlot();
        if (!proc_.transposeSlotUsed(cur)) { doIt(); return; }
        ask("REPLACE PATTERN?", "Transpose pattern " + juce::String(cur + 1) + " will be replaced with random intervals.", "REPLACE", doIt);
    };
    trKnobs_ = {&addKnob("tr_steps", "STEPS", Kind::Int), &addKnob("tr_divide", "DIVIDE", Kind::Divide), &addKnob("tr_every", "EVERY N", Kind::Every)};

    // ---- Chance mix pop-over: the last child, so it floats above the rows; it starts closed ----
    chanceKnobs_ = {&addKnob("seq_cw_fwd", "FWD", Kind::Int),        &addKnob("seq_cw_back", "BACK", Kind::Int),   &addKnob("seq_cw_pend", "PEND", Kind::Int),
                    &addKnob("seq_cw_ping", "PING-PONG", Kind::Int), &addKnob("seq_cw_rand", "RANDOM", Kind::Int), &addKnob("seq_cw_drunk", "DRUNK", Kind::Int),
                    &addKnob("seq_run_min", "SHORTEST", Kind::Int),  &addKnob("seq_run_max", "LONGEST", Kind::Int)};
    addChildComponent(chancePanel_);
    for (auto* k : chanceKnobs_) { chancePanel_.addAndMakeVisible(k->slider); chancePanel_.addAndMakeVisible(k->name); }
    chancePanel_.addAndMakeVisible(chanceDone_);
    chanceDone_.onClick = [this] { showChance(false); };

    // ---- the window's size: this computer's choice, or the first time one that fits the screen ----
    corner_.width = [this] { return getWidth(); };
    corner_.dragged = [this] { WindowSize::save(proc_.getWindowFile(), getWidth() / (double) kW); };
    corner_.setSizeLimits(juce::roundToInt(WindowSize::kMin * kW), juce::roundToInt(WindowSize::kMin * kH),
                          juce::roundToInt(WindowSize::kMax * kW), juce::roundToInt(WindowSize::kMax * kH));
    corner_.setFixedAspectRatio((double) kW / kH);
    setConstrainer(&corner_);
    setResizable(true, true);
    const double remembered = WindowSize::load(proc_.getWindowFile());
    applyZoom(remembered > 0.0 ? remembered : WindowSize::fit(proc_.getScreenArea(), kW, kH));
    timerCallback();
    startTimerHz(30);
}

ClockedToneEditor::~ClockedToneEditor()
{
    stopTimer();
    setResizable(false, false);
    setConstrainer(nullptr); // corner_ goes before the base class does
    setLookAndFeel(nullptr);
}

void ClockedToneEditor::applyZoom(double zoom) { setSize(juce::roundToInt(kW * zoom), juce::roundToInt(kH * zoom)); }

void ClockedToneEditor::showZoomInMenu()
{
    for (int z : WindowSize::kZooms)
        if (std::abs(getWidth() - juce::roundToInt(kW * (z / 100.0))) <= 1) { zoomBox_.setSelectedId(z, juce::dontSendNotification); return; }
    zoomBox_.setSelectedId(0, juce::dontSendNotification); // a dragged size between the menu's steps
    zoomBox_.setText("ZOOM " + juce::String(juce::roundToInt(100.0 * getWidth() / kW)) + "%", juce::dontSendNotification);
}

void ClockedToneEditor::showPage(int page)
{
    rings_.setPage(page);
    page_[page].setToggleState(true, juce::dontSendNotification);
    frames_[0].title = page == 0 ? "MELODY 1-8" : "MELODY 17-24";
    frames_[1].title = page == 0 ? "MELODY 9-16" : "MELODY 25-32";
    backdrop_.repaint();
}

void ClockedToneEditor::showChance(bool show)
{
    if (show) { layoutChance(); chancePanel_.toFront(false); }
    chancePanel_.setVisible(show);
    chance_.setToggleState(show, juce::dontSendNotification);
}

// ---- 30 times a second: follow the sequencers, Logic's automation and projects being opened ------------------------------------
void ClockedToneEditor::timerCallback()
{
    const bool freeSync = value("seq_sync") < 0.5f;
    rings_.setGlobalGate(value("seq_gate"));
    rings_.setLoopLength(juce::roundToInt(value("seq_loop")));
    rings_.setScale(juce::roundToInt(value("seq_scale")) - 1, juce::roundToInt(value("seq_root")));
    rings_.refresh();
    const bool transposeOn = value("tr_on") > 0.5f;
    trRing_.refresh(juce::roundToInt(value("tr_steps")), transposeOn);
    const bool keysOn = value("seq_xpose") > 0.5f;
    adder_.refresh(proc_.adder(), proc_.getKeyTranspose(), keysOn, transposeOn, value("seq_scale") > 0.5f);

    const int playing = rings_.playingStep();
    for (int i = 0; i < 2; ++i) // a small lamp on the page button when the playing step is on the hidden page
    {
        const bool dot = playing >= 0 && playing / 16 == i && rings_.page() != i;
        if ((bool) page_[i].getProperties().getWithDefault("dot", false) != dot) { page_[i].getProperties().set("dot", dot); page_[i].repaint(); }
    }

    if (++ticks_ % 3 != 1) return; // the rest ten times a second
    rec_.setToggleState(proc_.isSeqRecording(), juce::dontSendNotification);
    play_.setEnabled(freeSync); // in Logic sync, Logic's transport is the play button, and the bar decides where step 1 is
    retrig_.setEnabled(freeSync);
    trRetrig_.setEnabled(freeSync);
    cycle_.setEnabled(!freeSync);
    cycleL_.setAlpha(freeSync ? dimAlpha : 1.0f);
    const int dir = juce::roundToInt(value("seq_dir"));
    ends_.setEnabled(dir == 2);
    chance_.setEnabled(dir == 10);
    if (dir != 10 && chancePanel_.isVisible()) showChance(false);
    trEnds_.setEnabled(juce::roundToInt(value("tr_dir")) == 2);
    const int moves = juce::roundToInt(value("tr_moves"));
    clock_.setEnabled(moves == 2);
    clockL_.setAlpha(moves == 2 ? 1.0f : dimAlpha);
    trKnobs_[2]->slider.setEnabled(moves == 1);
    trKnobs_[2]->slider.setColour(juce::Slider::textBoxTextColourId, moves == 1 ? muted() : faint());
    trKnobs_[2]->name.setAlpha(moves == 1 ? 1.0f : dimAlpha);
    root_.setEnabled(value("seq_scale") > 0.5f);
    rootL_.setAlpha(root_.isEnabled() ? 1.0f : dimAlpha);
    if (loopEnd_.getToggleState() != proc_.getSlotAtLoopEnd()) loopEnd_.setToggleState(proc_.getSlotAtLoopEnd(), juce::dontSendNotification);
    refreshSlots();
    refreshChain();
    refreshTransposeSlots();
    refreshPreset();
}

// ---- presets -----------------------------------------------------------------------------------------------------------------------
// The box shows the preset that was loaded or saved last; "* name" in gold means that something has been changed since.
void ClockedToneEditor::refreshPreset()
{
    using K = ClockedToneProcessor::PresetKind;
    const auto kind = proc_.getPresetKind();
    const bool changed = proc_.isPresetModified();
    juce::String shown;
    if (kind == K::Init || (kind == K::None && proc_.isInit())) shown = "INIT";
    else if (kind != K::None) shown = proc_.getPresetName();
    if (changed) shown = "* " + shown;
    if (presetBox_.getText() != shown) presetBox_.setText(shown, juce::dontSendNotification);
    const auto colour = changed ? goldText() : text();
    if (presetBox_.findColour(juce::ComboBox::textColourId) != colour) presetBox_.setColour(juce::ComboBox::textColourId, colour);
}

juce::PopupMenu ClockedToneEditor::presetMenu() const
{
    using K = ClockedToneProcessor::PresetKind;
    const auto kind = proc_.getPresetKind();
    const auto name = proc_.getPresetName();
    menuPresets_ = proc_.listUserPresets();
    juce::PopupMenu m;
    m.addItem(kMenuInit, "INIT", true, kind == K::Init);
    m.addSectionHeader("FACTORY");
    for (int i = 0; i < ClockedToneProcessor::numFactoryPresets(); ++i)
        m.addItem(kMenuFactory + i, ClockedToneProcessor::factoryPresetName(i), true, kind == K::Factory && name == ClockedToneProcessor::factoryPresetName(i));
    m.addSectionHeader("MY PRESETS");
    bool canDelete = false;
    for (size_t i = 0; i < menuPresets_.size(); ++i)
    {
        const bool current = kind == K::User && name.equalsIgnoreCase(menuPresets_[i].name);
        canDelete = canDelete || current;
        m.addItem(kMenuUser + (int) i, menuPresets_[i].name, true, current);
    }
    if (menuPresets_.empty()) m.addItem(-1, "None yet: press SAVE", false, false);
    m.addSeparator();
    m.addItem(kMenuDelete, canDelete ? "DELETE \"" + name + "\"" : juce::String("DELETE (load one of yours first)"), canDelete, false);
    m.addItem(kMenuShow, "SHOW MY PRESETS");
    return m;
}

void ClockedToneEditor::PresetBox::showPopup()
{
    auto menu = editor.presetMenu();
    auto& lf = getLookAndFeel();
    menu.setLookAndFeel(&lf);
    juce::Component::SafePointer<PresetBox> self(this);
    juce::Label place; // (the look only takes the row height from it)
    place.setBounds(getLocalBounds());
    menu.showMenuAsync(lf.getOptionsForComboBoxPopupMenu(*this, place).withInitiallySelectedItem(0), [self](int id) {
        if (self == nullptr) return;
        self->hidePopup();
        if (id > 0) self->editor.presetMenuChosen(id);
    });
}

void ClockedToneEditor::presetMenuChosen(int id)
{
    if (id == kMenuDelete) deletePreset();
    else if (id == kMenuShow)
    {
        const auto folder = proc_.getPresetFolder();
        folder.createDirectory();
        const auto mine = proc_.listUserPresets();
        if (mine.empty()) folder.startAsProcess(); else mine.front().file.revealToUser();
    }
    else loadPreset(id);
}

void ClockedToneEditor::loadPreset(int id)
{
    juce::String name = "INIT";
    if (id >= kMenuUser)
    {
        if (id - kMenuUser >= (int) menuPresets_.size()) return;
        name = menuPresets_[(size_t) (id - kMenuUser)].name;
    }
    else if (id >= kMenuFactory) name = ClockedToneProcessor::factoryPresetName(id - kMenuFactory);

    auto load = [this, id, name] {
        bool ok = true;
        if (id >= kMenuUser) ok = proc_.loadUserPreset(name);
        else if (id >= kMenuFactory) ok = proc_.loadFactoryPreset(id - kMenuFactory);
        else proc_.loadInit();
        if (!ok) say("PRESET", "\"" + name + "\" could not be loaded. Its file may have been moved or changed. Nothing here has changed.");
        rings_.refresh();
        refreshSlots();
        refreshTransposeSlots();
        refreshPreset();
    };
    if (!proc_.hasUnsavedChanges()) { load(); return; }
    ask("LOAD " + name.toUpperCase() + "?",
        "What is playing now has not been saved as a preset. Loading replaces melody pattern " + juce::String(proc_.getPatternSlot() + 1) + ", transpose pattern "
            + juce::String(proc_.getTransposeSlot() + 1) + " and the settings.", "LOAD", load);
}

void ClockedToneEditor::stepPreset(int direction)
{
    using K = ClockedToneProcessor::PresetKind;
    menuPresets_ = proc_.listUserPresets();
    std::vector<int> order{kMenuInit};
    for (int i = 0; i < ClockedToneProcessor::numFactoryPresets(); ++i) order.push_back(kMenuFactory + i);
    for (size_t i = 0; i < menuPresets_.size(); ++i) order.push_back(kMenuUser + (int) i);
    const auto kind = proc_.getPresetKind();
    const auto name = proc_.getPresetName();
    int at = kind == K::Init || (kind == K::None && proc_.isInit()) ? 0 : -1;
    for (int i = 0; kind == K::Factory && i < ClockedToneProcessor::numFactoryPresets(); ++i) if (ClockedToneProcessor::factoryPresetName(i) == name) at = 1 + i;
    for (size_t i = 0; kind == K::User && i < menuPresets_.size(); ++i) if (menuPresets_[i].name.equalsIgnoreCase(name)) at = 1 + ClockedToneProcessor::numFactoryPresets() + (int) i;
    const int n = (int) order.size();
    loadPreset(order[(size_t) (at < 0 ? (direction > 0 ? 0 : n - 1) : (at + direction + n) % n)]);
}

void ClockedToneEditor::savePreset()
{
    auto* w = new juce::AlertWindow("SAVE PRESET", "The melody pattern, the transpose pattern and the settings, as they are now. Name:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", proc_.suggestPresetName());
    if (auto* e = w->getTextEditor("name")) { e->setInputRestrictions(ClockedToneProcessor::kPresetNameLength); e->selectAll(); }
    w->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ClockedToneEditor> self(this);
    juce::Component::SafePointer<juce::AlertWindow> window(w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, window](int r) {
        if (r == 1 && self != nullptr && window != nullptr) self->savePresetAs(window->getTextEditorContents("name"));
    }), true);
}

void ClockedToneEditor::savePresetAs(const juce::String& typed)
{
    const auto name = ClockedToneProcessor::cleanPresetName(typed);
    auto save = [this, name] {
        juce::String error;
        if (!proc_.saveUserPreset(name, error)) say("NOT SAVED", error);
        refreshPreset();
    };
    if (name.isNotEmpty() && proc_.userPresetExists(name) && !ClockedToneProcessor::isReservedPresetName(name))
        ask("REPLACE PRESET?", "You already have a preset called \"" + name + "\". Replace it with what is playing now?", "REPLACE", save);
    else save();
}

void ClockedToneEditor::deletePreset()
{
    if (proc_.getPresetKind() != ClockedToneProcessor::PresetKind::User) return;
    const auto name = proc_.getPresetName();
    ask("DELETE PRESET?", "\"" + name + "\" goes to the Trash. What is playing now does not change.", "DELETE", [this, name] {
        if (!proc_.deleteUserPreset(name)) say("NOT DELETED", "\"" + name + "\" could not be deleted. SHOW MY PRESETS opens its folder.");
        refreshPreset();
    });
}

void ClockedToneEditor::say(const juce::String& title, const juce::String& words)
{
    juce::AlertWindow::showAsync(juce::MessageBoxOptions::makeOptionsOk(juce::MessageBoxIconType::NoIcon, title, words, "OK", this),
                                 juce::ModalCallbackFunction::create([](int) {})); // (never without a callback: it could then wait here)
}

// ---- melody patterns -------------------------------------------------------------------------------------------------------------
void ClockedToneEditor::refreshSlots()
{
    const int cur = proc_.getPatternSlot(), queued = proc_.getQueuedPatternSlot();
    for (int i = 0; i < ClockedToneProcessor::kPatternSlots; ++i)
    {
        const bool filled = proc_.patternSlotHasSteps(i);
        if (slot_[i].filled != filled || slot_[i].queued != (i == queued)) { slot_[i].filled = filled; slot_[i].queued = i == queued; slot_[i].repaint(); }
        if (slot_[i].getToggleState() != (i == cur)) slot_[i].setToggleState(i == cur, juce::dontSendNotification);
    }
    const bool canCopy = proc_.patternSlotHasSteps(cur); // an empty pattern has nothing to copy
    copy_.setEnabled(canCopy);
    if (!canCopy && copy_.getToggleState()) setCopyMode(false);
    patL_.setText(copy_.getToggleState() ? "COPY " + juce::String(cur + 1) + " TO" : queued >= 0 ? "NEXT " + juce::String(queued + 1) : juce::String("PATTERN"),
                  juce::dontSendNotification);
}

void ClockedToneEditor::refreshChain()
{
    const int cur = proc_.getPatternSlot();
    const bool on = proc_.getChain();
    chain_.setToggleState(on, juce::dontSendNotification);
    chain_.setButtonText(on ? "ON" : "OFF");
    repeatL_.setText("SLOT " + juce::String(cur + 1) + " PLAYS", juce::dontSendNotification);
    const int rep = proc_.getSlotRepeats(cur);
    if (!repeat_.isPopupActive() && repeat_.getSelectedId() != rep) repeat_.setSelectedId(rep, juce::dontSendNotification);
    // the order the chain follows: every slot that holds a pattern, with its pass count
    juce::StringArray order;
    for (int i = 0; i < ClockedToneProcessor::kPatternSlots; ++i)
        if (proc_.patternSlotHasSteps(i)) order.add(juce::String(i + 1) + " x" + juce::String(proc_.getSlotRepeats(i)));
    juce::String shown = order.joinIntoString("  >  ");
    if (order.size() > 4) shown = juce::StringArray(order.begin(), 4).joinIntoString("  >  ") + "  > ..."; // (as many as there is room for)
    else if (order.size() > 0) shown += "  > ...";
    chainOrder_.setText(shown, juce::dontSendNotification);
    chainOrder_.setColour(juce::Label::textColourId, on ? text() : muted());
}

void ClockedToneEditor::setCopyMode(bool on)
{
    copy_.setToggleState(on, juce::dontSendNotification);
    copy_.setButtonText(on ? "CANCEL" : "COPY");
    refreshSlots();
}

void ClockedToneEditor::slotClicked(int slot)
{
    const int from = proc_.getPatternSlot();
    if (copy_.getToggleState())
    {
        auto doCopy = [this, from, slot] { proc_.copyPatternSlot(from, slot); setCopyMode(false); };
        if (slot == from) setCopyMode(false);
        else if (!proc_.patternSlotHasSteps(slot)) doCopy();
        else ask("REPLACE PATTERN?", "Melody pattern " + juce::String(slot + 1) + " already holds a pattern. Replace it with a copy of pattern " + juce::String(from + 1) + "?",
                 "REPLACE", doCopy, [this] { setCopyMode(false); });
        return;
    }
    proc_.requestPatternSlot(slot);
    rings_.refresh();
    refreshSlots();
}

// ---- transpose patterns ------------------------------------------------------------------------------------------------------------
void ClockedToneEditor::refreshTransposeSlots()
{
    const int cur = proc_.getTransposeSlot();
    for (int i = 0; i < ClockedToneProcessor::kTransposeSlots; ++i)
    {
        const bool filled = proc_.transposeSlotUsed(i);
        if (trSlot_[i].filled != filled) { trSlot_[i].filled = filled; trSlot_[i].repaint(); }
        if (trSlot_[i].getToggleState() != (i == cur)) trSlot_[i].setToggleState(i == cur, juce::dontSendNotification);
    }
}

void ClockedToneEditor::setTransposeCopyMode(bool on)
{
    trCopy_.setToggleState(on, juce::dontSendNotification);
    trCopy_.setButtonText(on ? "CANCEL" : "COPY");
}

void ClockedToneEditor::transposeSlotClicked(int slot)
{
    const int from = proc_.getTransposeSlot();
    if (trCopy_.getToggleState())
    {
        auto doCopy = [this, from, slot] { proc_.copyTransposeSlot(from, slot); setTransposeCopyMode(false); refreshTransposeSlots(); };
        if (slot == from) setTransposeCopyMode(false);
        else if (!proc_.transposeSlotUsed(slot)) doCopy();
        else ask("REPLACE PATTERN?", "Transpose pattern " + juce::String(slot + 1) + " already holds a pattern. Replace it with a copy of pattern " + juce::String(from + 1) + "?",
                 "REPLACE", doCopy, [this] { setTransposeCopyMode(false); });
        refreshTransposeSlots();
        return;
    }
    proc_.selectTransposeSlot(slot);
    refreshTransposeSlots();
}

// ---- layout --------------------------------------------------------------------------------------------------------------------------
void ClockedToneEditor::placeKnob(Knob& k, float cx, float top)
{
    const float s = look_.scale;
    k.name.setBounds(at(cx - 46, top, 92, 14));
    k.name.getProperties().set("fontHeight", 10.3f * s);
    k.slider.setTextBoxStyle(juce::Slider::TextBoxAbove, false, juce::roundToInt(84 * s), juce::roundToInt(16 * s));
    for (auto* c : k.slider.getChildren())
        if (auto* l = dynamic_cast<juce::Label*>(c)) l->getProperties().set("fontHeight", 11.5f * s);
    k.slider.setBounds(at(cx - 42, top + 13, 84, 70));
}

void ClockedToneEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    look_.scale = s;
    backdrop_.setBounds(getLocalBounds());
    dividers_.clear();

    const juce::String t0 = frames_.empty() ? juce::String("MELODY 1-8") : frames_[0].title, t1 = frames_.empty() ? juce::String("MELODY 9-16") : frames_[1].title;
    auto f = [](float x, float y, float w, float h) { return juce::Rectangle<int>((int) x, (int) y, (int) w, (int) h); };
    frames_ = {{t0, f(kMelodyX, kTop, kRingW, kRingH)}, {t1, f(kMelodyBX, kTop, kRingW, kRingH)},
               {"ADDER", f(kAdderX, kTop, kAdderW, 630)}, {"TRANSPOSE", f(kTrX, kTop, kTrW, kRingH)}};
    const char* left[] = {"MELODY STEPS", "MELODY PLAY & ORDER", "MELODY PATTERNS", "MELODY TIMING & CHANCE"};
    const char* right[] = {"MOVES ON", "TRANSPOSE ORDER", "TRANSPOSE PATTERNS", "TRANSPOSE TIMING"};
    for (int i = 0; i < 4; ++i) { frames_.push_back({left[i], f(kMelodyX, kRow[i], kMelodyW, kRowH[i])}); frames_.push_back({right[i], f(kTrX, kRow[i], kTrW, kRowH[i])}); }

    rings_.setBounds(at(kMelodyX, kTop, kMelodyW, kRingH));
    adder_.setBounds(at(kAdderX, kTop, kAdderW, 630));
    trRing_.setBounds(at(kTrX, kTop, kTrW, kRingH));

    // small helpers: a row's controls are put down from left to right
    float x = 0, y = 0;
    auto put = [&](juce::Component& c, float w, float after = 6) { c.setBounds(at(x, y, w, kBtnH)); x += w + after; };
    auto label = [&](juce::Label& l, float w, float after = 6) { l.getProperties().set("fontHeight", 9.5f * s); l.setBounds(at(x, y, w, kBtnH)); x += w + after; };
    auto row = [&](float rowY, juce::Label& caption) { y = rowY; x = 18; label(caption, 66, 8); };
    auto divide = [&] { dividers_.push_back({x + 2, y + 3, 1, 18}); x += 10; };

    // header
    x = 150; y = 12;
    auto head = [&](juce::Component& c, float w, float after) { c.setBounds(at(x, y, w, 22)); x += w + after; };
    head(presetPrev_, 24, 6); head(presetBox_, 150, 6); head(presetNext_, 24, 8); head(presetSave_, 50, 0);
    zoomBox_.setBounds(at((float) kW - 114, 12, 96, 22));
    showZoomInMenu();

    // melody
    row(kRow[0] + 8, laneL_);
    { const float w[] = {56, 48, 52, 46, 58, 40, 48}; for (int i = 0; i < 7; ++i) put(lane_[i], w[i], 0); }
    x += 20; label(showL_, 36, 6); put(page_[0], 62, 0); put(page_[1], 62, 0);
    row(kRow[0] + 36, editL_);
    put(rec_, 58); put(rest_, 50); put(del_, 46); put(clear_, 56); divide(); put(random_, 70);

    row(kRow[1] + 8, playL_);
    put(play_, 62); put(mute_, 62); put(retrig_, 62); divide(); label(syncL_, 32); put(sync_, 78, 10); label(stepL_, 32); put(div_, 72);
    row(kRow[1] + 36, dirL_);
    put(dir_, 150); put(ends_, 78); put(chance_, 80); divide(); label(octL_, 60); put(oct_, 156);

    row(kRow[2] + 8, patL_);
    for (auto& b : slot_) put(b, 29, 2.5f);
    x += 4; put(copy_, 58);
    row(kRow[2] + 36, chainL_);
    put(chain_, 58, 10); label(repeatL_, 82); put(repeat_, 58, 12);
    chainOrder_.getProperties().set("fontHeight", 11.0f * s);
    chainOrder_.setBounds(at(x, y, 230, kBtnH));
    loopEnd_.setBounds(at(556, y, 108, kBtnH));

    for (size_t i = 0; i < melodyKnobs_.size(); ++i) placeKnob(*melodyKnobs_[i], kMelodyX + kMelodyW / 7.0f * ((float) i + 0.5f), kRow[3] + 6);

    // adder
    y = 320; x = kAdderX + 14; put(xpose_, 100, 4); put(xposeReset_, 48);
    y = 476; x = kAdderX + 14; put(scale_, 152);
    y = 506; x = kAdderX + 42; label(rootL_, 34); put(root_, 54);

    // transpose
    const float tx = kTrX + 14;
    y = kRow[0] + 8; x = tx; put(moves_[0], 104, 0); put(moves_[1], 110, 0); put(moves_[2], 94, 0);
    y = kRow[0] + 36; x = tx + 4; label(clockL_, 40, 4); put(clock_, 82, 14); label(cycleL_, 78, 4); put(cycle_, 82);
    y = kRow[1] + 8; x = tx; put(trDir_, 172, 8); put(trEnds_, 78);
    y = kRow[1] + 36; x = tx; put(trOn_, 56); put(trRetrig_, 66);
    y = kRow[2] + 8; x = tx; for (auto& b : trSlot_) put(b, 28, 2.5f);
    x += 4; put(trCopy_, 58);
    y = kRow[2] + 36; x = tx; put(trClear_, 60); put(trRandom_, 72);
    for (size_t i = 0; i < trKnobs_.size(); ++i) placeKnob(*trKnobs_[i], kTrX + kTrW / 3.0f * ((float) i + 0.5f), kRow[3] + 6);

    layoutChance();
    backdrop_.repaint();
}

void ClockedToneEditor::layoutChance()
{
    const float s = look_.scale;
    const auto b = at(kMelodyX + 16, kRow[2] - 1, 640, 150);
    chancePanel_.scale = s;
    chancePanel_.setBounds(b);
    auto in = [&](float x, float y, float w, float h) { return at(kMelodyX + 16 + x, kRow[2] - 1 + y, w, h) - b.getPosition(); };
    chanceDone_.setBounds(in(574, 5, 54, 22));
    float x = 14;
    for (size_t i = 0; i < chanceKnobs_.size(); ++i)
    {
        if (i == 6) { chancePanel_.dividerBounds = in(x + 9, 36, 1, 104); x += 18; }
        auto* k = chanceKnobs_[i];
        placeKnob(*k, 0, 0);
        k->name.setBounds(in(x, 42, 74, 14));
        k->slider.setBounds(in(x, 55, 74, 70));
        x += 74;
    }
}

void ClockedToneEditor::paint(juce::Graphics& g) { g.fillAll(panel()); }

// Everything that never moves: drawn once into the backdrop's image.
void ClockedToneEditor::paintBackdrop(juce::Graphics& g)
{
    g.fillAll(panel());
    const float s = (float) getWidth() / (float) kW, line = juce::jmax(1.0f, s);

    const auto h = header();
    textAt(g, kTitle, titleFont(h.size * s, h.spacing * s), (h.centre + h.spacing * 0.5f) * s, (h.y + 8.0f) * s, goldText());
    g.setColour(gold());
    for (auto ends : {std::pair<float, float>{h.lineLeft, h.titleLeft - 12.0f}, std::pair<float, float>{h.titleRight + 12.0f, h.lineRight}})
        g.fillRect(juce::Rectangle<float>(ends.first * s, (h.y - 0.4f) * s, (ends.second - ends.first) * s, 0.8f * line));
    auto dot = [&](float x, float y, float r) { g.fillEllipse((x - r) * s, (y - r) * s, 2.0f * r * s, 2.0f * r * s); };
    dot(h.lineLeft, h.y, 1.8f); dot(h.lineRight, h.y, 1.8f);
    textAt(g, "PARTICLEDOTS", font(10.5f * s, 2.2f * s), h.brandLeft * s, (h.y + 4.0f) * s, muted(), juce::Justification::centredLeft);

    for (auto& f : frames_)
        drawFrame(g, juce::Rectangle<float>::leftTopRightBottom((float) f.units.getX() * s, (float) f.units.getY() * s, (float) f.units.getRight() * s, (float) f.units.getBottom() * s), f.title, s);

    // the two melody boxes are one sequencer; melody and transpose feed the adder
    g.setColour(gold());
    for (float y : {201.0f, 219.0f})
    {
        g.fillRect(juce::Rectangle<float>((kMelodyX + kRingW) * s, y * s - 0.45f * line, (kMelodyBX - kMelodyX - kRingW) * s, 0.9f * line));
        dot(kMelodyX + kRingW, y, 2.2f); dot(kMelodyBX, y, 2.2f);
    }
    auto arrow = [&](float from, float to, float y) {
        g.fillRect(juce::Rectangle<float>(juce::jmin(from, to) * s, y * s - 0.45f * line, std::abs(to - from) * s, 0.9f * line));
        const float d = to > from ? 1.0f : -1.0f;
        juce::Path p;
        p.addTriangle(to * s, y * s, (to - 7.0f * d) * s, (y - 3.5f) * s, (to - 7.0f * d) * s, (y + 3.5f) * s);
        g.fillPath(p);
        dot(from, y, 2.2f);
    };
    arrow(kMelodyBX + kRingW, kAdderX + 90 - 23, 116);
    arrow(kTrX, kAdderX + 90 + 23, 202);

    g.setColour(gold().withAlpha(0.6f));
    for (auto& d : dividers_) g.fillRect(juce::Rectangle<float>(d.getX() * s, d.getY() * s, line, d.getHeight() * s));
}
