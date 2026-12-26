#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <vector>
#include "PanelLook.h"
#include "PluginProcessor.h"
#include "Views.h"
#include "WindowSize.h"

class ClockedToneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
  public:
    static constexpr int kW = 1240, kH = 694; // the window at 100 %; everything below is laid out in these units

    explicit ClockedToneEditor(ClockedToneProcessor&);
    ~ClockedToneEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    // for tests/panel_check.cpp
    struct Frame { juce::String title; juce::Rectangle<int> units; };
    const std::vector<Frame>& frames() const { return frames_; }
    void refreshNow() { timerCallback(); }
    MelodyRings& melodyRings() { return rings_; }
    TransposeRing& transposeRing() { return trRing_; }
    AdderView& adderView() { return adder_; }
    ChancePanel& chancePanel() { return chancePanel_; }
    juce::PopupMenu presetMenu() const;
    void presetMenuChosen(int id);
    static constexpr int kMenuInit = 1, kMenuFactory = 100, kMenuDelete = 900, kMenuShow = 901, kMenuUser = 1000;

  private:
    using APVTS = juce::AudioProcessorValueTreeState;
    enum class Kind { Int, Percent, Steps, Seed, Swing, Divide, Every };
    struct Knob
    {
        juce::Slider slider;
        juce::Label name;
        std::unique_ptr<APVTS::SliderAttachment> attach;
    };

    void timerCallback() override;
    juce::Rectangle<int> at(float x, float y, float w, float h) const; // design units to pixels; neighbours that touch still touch
    Knob& addKnob(const char* id, const char* label, Kind);
    void placeKnob(Knob&, float cx, float top);
    void addLabel(juce::Label&, const char* text, bool rowCaption, juce::Justification = juce::Justification::centredRight);
    void addList(juce::ComboBox&, const char* id);
    void addSwitch(juce::TextButton&, const char* id);           // a button with a lamp, attached to an on/off control when id is given
    void joinPill(std::initializer_list<juce::TextButton*>, int radioGroup);
    void ask(const juce::String& title, const juce::String& text, const juce::String& yes, std::function<void()> action, std::function<void()> cancelled = {});
    float value(const char* id) const { return proc_.apvts.getRawParameterValue(id)->load(); }

    void applyZoom(double zoom);
    void showZoomInMenu();
    void showPage(int page);
    void showChance(bool show);
    void layoutChance();
    void refreshSlots();
    void refreshChain();
    void refreshTransposeSlots();
    void refreshPreset();
    void stepPreset(int direction);
    void loadPreset(int menuId);                                 // asks first when that would lose something
    void savePreset();
    void savePresetAs(const juce::String& name);
    void deletePreset();
    void say(const juce::String& title, const juce::String& text);
    void setCopyMode(bool on);
    void setTransposeCopyMode(bool on);
    void slotClicked(int slot);
    void transposeSlotClicked(int slot);
    void paintBackdrop(juce::Graphics&);

    ClockedToneProcessor& proc_;
    PanelLook look_;
    WindowSize::Corner corner_;

    // the fixed artwork (title, frames, arrows), kept as an image so that the live parts repaint cheaply
    struct Backdrop : public juce::Component
    {
        explicit Backdrop(ClockedToneEditor& e) : editor(e) { setOpaque(true); setBufferedToImage(true); setInterceptsMouseClicks(false, false); }
        void paint(juce::Graphics& g) override { editor.paintBackdrop(g); }
        ClockedToneEditor& editor;
    };
    Backdrop backdrop_{*this};
    std::vector<Frame> frames_;
    std::vector<juce::Rectangle<float>> dividers_;

    MelodyRings rings_;
    TransposeRing trRing_;
    AdderView adder_;

    // header
    juce::TextButton presetPrev_{"<"}, presetNext_{">"}, presetSave_{"SAVE"};
    // a drop-down that shows the preset's name and opens the menu made for that moment (your own presets can come and go as files)
    struct PresetBox : public juce::ComboBox
    {
        explicit PresetBox(ClockedToneEditor& e) : editor(e) {}
        void showPopup() override;
        ClockedToneEditor& editor;
    };
    PresetBox presetBox_{*this};
    juce::ComboBox zoomBox_;

    // melody
    juce::TextButton lane_[7], page_[2];
    juce::TextButton rec_{"REC"}, rest_{"REST"}, del_{"DEL"}, clear_{"CLEAR"}, random_{"RANDOM"};
    juce::TextButton play_{"PLAY"}, mute_{"MUTE"}, retrig_{"RETRIG"}, ends_{"ENDS x2"}, chance_{"CHANCE"};
    juce::ComboBox sync_, div_, dir_, oct_;
    SlotButton slot_[ClockedToneProcessor::kPatternSlots];
    juce::TextButton copy_{"COPY"}, chain_{"OFF"}, loopEnd_{"AT LOOP END"};
    juce::ComboBox repeat_;
    juce::Label laneL_, showL_, editL_, playL_, syncL_, stepL_, dirL_, octL_, patL_, chainL_, repeatL_, chainOrder_;

    // adder
    juce::TextButton xpose_{"MIDI XPOSE"}, xposeReset_{"RESET"};
    juce::ComboBox scale_, root_;
    juce::Label rootL_;

    // transpose
    juce::TextButton moves_[3], trOn_{"ON"}, trRetrig_{"RETRIG"}, trEnds_{"ENDS x2"}, trCopy_{"COPY"}, trClear_{"CLEAR"}, trRandom_{"RANDOM"};
    juce::ComboBox clock_, cycle_, trDir_;
    SlotButton trSlot_[ClockedToneProcessor::kTransposeSlots];
    juce::Label clockL_, cycleL_;
    std::unique_ptr<juce::ParameterAttachment> movesAtt_;

    ChancePanel chancePanel_;
    juce::TextButton chanceDone_{"DONE"};

    std::vector<std::unique_ptr<Knob>> knobs_;
    std::vector<Knob*> melodyKnobs_, trKnobs_, chanceKnobs_;
    std::vector<std::unique_ptr<APVTS::ComboBoxAttachment>> listAtt_;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> switchAtt_;
    mutable std::vector<ClockedToneProcessor::UserPreset> menuPresets_; // your presets as the menu last listed them
    int ticks_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClockedToneEditor)
};
