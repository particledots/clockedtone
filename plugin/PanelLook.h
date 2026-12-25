#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"

// The "gold sections" look (see Style.h). Pure JUCE drawing; the only assets are the fonts.
class PanelLook : public juce::LookAndFeel_V4
{
  public:
    PanelLook();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                          float startAngle, float endAngle, juce::Slider&) override;
    juce::Font getLabelFont(juce::Label&) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override { return PdStyle::font(13.0f); }
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    float buttonTextRoom(const juce::Button&) const;
    void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                      int buttonW, int buttonH, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    void drawComboBoxTextWhenNothingSelected(juce::Graphics&, juce::ComboBox&, juce::Label&) override;
    float scale = 1.0f; // window size / default size, set by the editor's resized()

  private:
    juce::SharedResourcePointer<PdStyle::Faces> faces_; // keeps the fonts loaded while a window is open
};

/** A pattern-slot button. The lit one is the slot that plays; a small dot under the number means the slot holds a pattern. */
class SlotButton : public juce::TextButton
{
  public:
    SlotButton() = default;
    void paintButton(juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;
    bool filled = false;
    bool queued = false; // waiting for the end of the loop (outlined)
};

/** The pop-over with the controls of the "Chance mix" direction. It only draws its background; the knobs are children. */
class ChancePanel : public juce::Component
{
  public:
    void paint(juce::Graphics&) override;
    juce::Rectangle<int> dividerBounds; // thin line between the weights and the run lengths
    float scale = 1.0f;
};
