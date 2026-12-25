// The controls' drawing, copied from particledots' dotriaconta-tone 0.31.1 (the "gold sections" look, see Style.h).
#include "PanelLook.h"

using namespace PdStyle;

PanelLook::PanelLook()
{
    setColour(juce::Slider::textBoxTextColourId, muted());
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxHighlightColourId, lampFill());
    setColour(juce::Label::textColourId, text());
    setColour(juce::TextEditor::backgroundColourId, panel());
    setColour(juce::TextEditor::textColourId, text());
    setColour(juce::TextEditor::highlightColourId, lampFill());
    setColour(juce::TextEditor::outlineColourId, gold());
    setColour(juce::TextEditor::focusedOutlineColourId, gold());
    setColour(juce::CaretComponent::caretColourId, text());
    setColour(juce::TextButton::textColourOffId, text());
    setColour(juce::TextButton::textColourOnId, text());
    setColour(juce::ComboBox::backgroundColourId, panel());
    setColour(juce::ComboBox::textColourId, text());
    setColour(juce::ComboBox::outlineColourId, gold());
    setColour(juce::ComboBox::arrowColourId, gold());
    setColour(juce::PopupMenu::backgroundColourId, menu());
    setColour(juce::PopupMenu::textColourId, text());
    setColour(juce::PopupMenu::highlightedBackgroundColourId, lampFill());
    setColour(juce::PopupMenu::highlightedTextColourId, text());
    setColour(juce::PopupMenu::headerTextColourId, goldText()); // v0.9: the STARTER / USER headings in the preset list
    setColour(juce::AlertWindow::backgroundColourId, menu());
    setColour(juce::AlertWindow::textColourId, text());
    setColour(juce::AlertWindow::outlineColourId, gold());
}

juce::Font PanelLook::getTextButtonFont(juce::TextButton& b, int)
{
    return fitted(b.getButtonText(), buttonTextRoom(b), 10.5f * scale, 1.0f * scale);
}

// the width a button has for its words (a switch gives some of it to its lamp)
float PanelLook::buttonTextRoom(const juce::Button& b) const
{
    const bool lamped = (bool) b.getProperties().getWithDefault("lamp", false);
    const int seg = b.getProperties().getWithDefault("seg", 0);
    const float pad = seg != 0 ? 6.0f : 8.0f;
    const bool showsLamp = seg != 0 ? b.getToggleState() : lamped;
    return (float) b.getWidth() - (pad + (showsLamp ? 11.0f : 0.0f)) * scale;
}

juce::Font PanelLook::getComboBoxFont(juce::ComboBox& c)
{
    return fitted(c.getText(), (float) c.getWidth() - 30.0f * scale, 11.0f * scale, 0.4f * scale);
}

void PanelLook::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, (float) width, (float) height).reduced(0.7f);
    const float a = box.isEnabled() ? 1.0f : dimAlpha;
    g.setColour(gold().withAlpha(a));
    g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 0.8f * juce::jmax(1.0f, scale));
    juce::Path chevron;
    const float cx = (float) width - 12.0f * scale, cy = (float) height * 0.5f;
    chevron.startNewSubPath(cx - 4.0f * scale, cy - 2.0f * scale);
    chevron.lineTo(cx, cy + 2.5f * scale);
    chevron.lineTo(cx + 4.0f * scale, cy - 2.0f * scale);
    g.strokePath(chevron, juce::PathStrokeType(juce::jmax(0.9f, 1.0f * scale)));
}

void PanelLook::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    const int left = juce::roundToInt(10.0f * scale), right = juce::roundToInt(20.0f * scale);
    label.setBorderSize(juce::BorderSize<int>(0));
    label.setBounds(left, 0, box.getWidth() - left - right, box.getHeight());
    label.setFont(getComboBoxFont(box));
}

void PanelLook::drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label& label)
{
    g.setColour(muted());
    g.setFont(fitted(box.getTextWhenNothingSelected(), (float) label.getWidth(), 11.0f * scale, 0.4f * scale));
    g.drawText(box.getTextWhenNothingSelected(), label.getBounds(), juce::Justification::centredLeft); // (JUCE's own draws at the box's edge)
}

// Three kinds of label: a list's chosen text, a knob's value box, and everything else (names and captions), which
// carry their size and letter spacing as properties and shrink a little when the words would not fit.
juce::Font PanelLook::getLabelFont(juce::Label& l)
{
    const float room = (float) l.getBorderSize().subtractedFrom(l.getLocalBounds()).getWidth();
    if (dynamic_cast<juce::ComboBox*>(l.getParentComponent()) != nullptr)
        return fitted(l.getText(), room, 11.0f * scale, 0.4f * scale);
    const float size = l.getProperties().getWithDefault("fontHeight", 12.0f);
    const float spacing = (float) l.getProperties().getWithDefault("spacing", 0.0f) * scale;
    const bool medium = l.getProperties().getWithDefault("bold", false);
    if (dynamic_cast<juce::Slider*>(l.getParentComponent()) != nullptr) return fitted(l.getText(), room, size, spacing, medium);
    return fitted(l.getText(), room, size, spacing, medium);
}

// Action buttons are gold pills. Switches carry a lamp (blue when on; red for REC). The LANE and view choices are
// joined into one pill each, the chosen one marked by its lamp.
void PanelLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const bool lamped = (bool) b.getProperties().getWithDefault("lamp", false);
    const bool red = (bool) b.getProperties().getWithDefault("red", false);
    const int seg = b.getProperties().getWithDefault("seg", 0); // 1 first, 2 middle, 3 last of a joined pill
    const bool lit = lamped && seg == 0 && b.getToggleState();
    const float a = b.isEnabled() ? 1.0f : dimAlpha;
    auto r = b.getLocalBounds().toFloat().reduced(0.7f);
    const float radius = r.getHeight() * 0.5f, line = juce::jmax(1.0f, scale);
    if (seg == 1) r = r.withRight(r.getRight() + r.getHeight());       // the open sides run out of the button and are clipped
    if (seg == 2) r = r.withLeft(r.getX() - r.getHeight()).withRight(r.getRight() + r.getHeight());
    if (seg == 3) r = r.withLeft(r.getX() - r.getHeight());

    if (lit) { g.setColour((red ? recFill() : lampFill()).withMultipliedAlpha(a)); g.fillRoundedRectangle(r, radius); }
    else if (b.isEnabled() && (over || down)) { g.setColour(gold().withAlpha(down ? 0.22f : 0.10f)); g.fillRoundedRectangle(r, radius); }
    g.setColour((lit ? (red ? rec() : lamp()) : gold()).withMultipliedAlpha(a));
    g.drawRoundedRectangle(r, radius, (lit ? 1.2f : 0.8f) * line);
    if (seg == 2 || seg == 3) g.fillRect(0.0f, 1.0f, 0.8f * line, (float) b.getHeight() - 2.0f);
}

void PanelLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool lamped = (bool) b.getProperties().getWithDefault("lamp", false);
    const bool red = (bool) b.getProperties().getWithDefault("red", false);
    const int seg = b.getProperties().getWithDefault("seg", 0);
    const bool on = b.getToggleState();
    const float a = b.isEnabled() ? 1.0f : dimAlpha;
    const auto f = getTextButtonFont(b, b.getHeight());
    const float w = widthOf(b.getButtonText(), f);
    const bool showsLamp = seg != 0 ? on : lamped;
    const float lampW = showsLamp ? 11.0f * scale : 0.0f;
    const float x = ((float) b.getWidth() - w - lampW) * 0.5f, cy = (float) b.getHeight() * 0.5f;
    if (showsLamp) drawLamp(g, x + 3.0f * scale, cy, on, 2.6f * scale, (red ? rec() : lamp()).withMultipliedAlpha(a));
    textAt(g, b.getButtonText(), f, x + lampW, cy + 3.8f * scale,
           (seg != 0 && !on ? muted() : text()).withMultipliedAlpha(a), juce::Justification::centredLeft);
    // the page buttons: a small lamp when the playing step is on that (hidden) page
    if ((bool) b.getProperties().getWithDefault("dot", false))
        drawLamp(g, (float) b.getWidth() - 10.0f * scale, 6.0f * scale, true, 2.1f * scale);
}

// A black skirt with a cream cap and a dark pointer inside a thin gold range arc; a gold tick at 12 o'clock on the
// knobs that work both ways from the middle.
void PanelLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    // v0.25: when the cell is taller than the dial is wide, the dial sits directly under its value (top of the cell) instead of floating in the middle
    const auto bounds = juce::Rectangle<int>(x, y, w, juce::jmin(h, w)).toFloat().reduced(4.0f);
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float u = radius / 27.0f, k = radius / 31.0f;
    const bool bipolar = (bool) s.getProperties().getWithDefault("bipolar", false);
    const float a = s.isEnabled() ? 1.0f : dimAlpha;

    juce::Path range;
    range.addCentredArc(c.x, c.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour(gold().withAlpha(a));
    g.strokePath(range, juce::PathStrokeType(juce::jmax(0.8f, 0.9f * u)));
    for (float end : {startAngle, endAngle})
        g.fillEllipse(c.x + radius * std::sin(end) - 1.6f * u, c.y - radius * std::cos(end) - 1.6f * u, 3.2f * u, 3.2f * u);
    if (bipolar) g.fillRect(c.x - 0.8f * u, c.y - radius - 2.5f * u, 1.6f * u, 5.0f * u);

    auto disc = [&](float rad, juce::Colour fill, juce::Colour line, float lw)
    {
        g.setColour(fill.withAlpha(a));
        g.fillEllipse(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
        g.setColour(line.withAlpha(a));
        g.drawEllipse(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, lw);
    };
    disc(24.0f * k, skirt(), skirtLine(), 1.2f * k);
    disc(18.0f * k, cap(), capLine(), 0.8f);

    const float angle = startAngle + pos * (endAngle - startAngle);
    const float sx = std::sin(angle), sy = -std::cos(angle);
    juce::Path p;
    p.startNewSubPath(c.x + 6.0f * k * sx, c.y + 6.0f * k * sy);
    p.lineTo(c.x + 16.0f * k * sx, c.y + 16.0f * k * sy);
    g.setColour(pointer().withAlpha(a));
    g.strokePath(p, juce::PathStrokeType(2.4f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// Blue = the slot that is playing, cream dot = it holds a pattern, dashed blue outline = waiting for the end of the loop.
void SlotButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced(0.7f);
    const float s = (float) getHeight() / 28.0f, corner = 7.0f * s;
    const bool on = getToggleState();
    if (on) { g.setColour(lampFill()); g.fillRoundedRectangle(r, corner); }
    else if (over || down) { g.setColour(gold().withAlpha(down ? 0.22f : 0.10f)); g.fillRoundedRectangle(r, corner); }
    g.setColour(on ? lamp() : gold());
    g.drawRoundedRectangle(r, corner, (on ? 1.3f : 0.8f) * juce::jmax(1.0f, s));
    if (queued) // v0.13: waiting for the end of the loop
    {
        juce::Path p, dashed;
        p.addRoundedRectangle(r.reduced(0.8f), corner);
        const float dashes[] = {3.5f * s, 2.5f * s};
        juce::PathStrokeType(1.8f * juce::jmax(1.0f, s)).createDashedStroke(dashed, p, dashes, 2);
        g.setColour(lamp());
        g.fillPath(dashed);
    }
    g.setColour(PdStyle::text()); // (Button has its own "text")
    g.setFont(font(10.5f * s));
    g.drawText(getButtonText(), getLocalBounds().translated(0, juce::roundToInt(-2.0f * s)), juce::Justification::centred);
    if (filled) // a small dot under the number: this slot holds a pattern
    {
        const float d = 2.1f * s;
        g.setColour(PdStyle::text()); // (Button has its own "text")
        g.fillEllipse((float) getWidth() * 0.5f - d, (float) getHeight() - 7.5f * s, d * 2.0f, d * 2.0f);
    }
}

void ChancePanel::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(r.translated(0.0f, 4.0f * scale), 10.0f * scale); // a soft shadow: this panel floats above the rows
    g.setColour(menu());
    g.fillRoundedRectangle(r, 10.0f * scale);
    g.setColour(gold());
    g.drawRoundedRectangle(r.reduced(0.6f), 10.0f * scale, 1.1f * juce::jmax(1.0f, scale));
    textAt(g, "CHANCE MIX", font(10.5f * scale, 1.8f * scale), 14.0f * scale, 19.0f * scale, goldText(), juce::Justification::centredLeft);
    g.setColour(muted());
    g.setFont(font(9.5f * scale));
    g.drawFittedText("How likely each order is to come next (0 = never), and how many steps it plays before the next is picked",
                     juce::Rectangle<int>(int(116 * scale), int(3 * scale), getWidth() - int(192 * scale), int(28 * scale)),
                     juce::Justification::centredLeft, 2, 0.9f);
    g.setColour(gold().withAlpha(0.5f));
    g.fillRect(dividerBounds);
}
