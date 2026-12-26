// Looks at the plugin's window without a host.
//   panel_check                  the checks (the control list against tests/golden/control-list.txt)
//   panel_check --write-golden   records the control list again: only when a control was ADDED AT THE END on purpose
//   panel_check --snapshot DIR   pictures of the window
#include "../plugin/PluginEditor.h"
#include <cstdio>
#include <set>

static int failures = 0; static long long checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; if (failures < 60) { std::printf("  FAIL (line %d): ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } } while (0)
using Proc = ClockedToneProcessor;

struct Host : juce::AudioPlayHead
{
    bool playing = true; double ppq = 0;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setIsPlaying(playing); i.setPpqPosition(ppq); i.setBpm(120.0); i.setTimeSignature(TimeSignature{4, 4}); return i; }
};
static juce::File scratch() { auto d = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("clockedtone_panel_check"); d.createDirectory(); return d; }
static juce::File presetScratch() { return scratch().getChildFile("Presets"); }
struct Win
{
    Proc p; Host h; std::unique_ptr<ClockedToneEditor> ed;
    explicit Win(bool keepFile = false, juce::Rectangle<int> screen = {0, 0, 2560, 1400})
    {
        const auto f = scratch().getChildFile("window.xml"); if (!keepFile) f.deleteFile(); p.setWindowFile(f); p.setScreenArea(screen); p.setPresetFolder(presetScratch());
        p.setPlayHead(&h); p.setRateAndBufferSizeDetails(48000, 512); p.prepareToPlay(48000, 512); open();
    }
    ~Win() { ed.reset(); p.setPlayHead(nullptr); }
    void open() { ed.reset(); ed.reset(dynamic_cast<ClockedToneEditor*>(p.createEditor())); ed->setVisible(true); }
    void set(const char* id, float real) { auto* r = dynamic_cast<juce::RangedAudioParameter*>(p.apvts.getParameter(id)); r->setValueNotifyingHost(r->convertTo0to1(real)); }
    float get(const char* id) { return p.apvts.getRawParameterValue(id)->load(); }
    void refresh() { for (int i = 0; i < 3; ++i) ed->refreshNow(); }
    void play(double quarters) { juce::AudioBuffer<float> a(0, 100); for (long long n = std::llround(quarters * 24000); n > 0; n -= 100) { juce::MidiBuffer m; p.processBlock(a, m); h.ppq += 100 / 24000.0; } refresh(); }
    void size(int percent) { ed->setSize(juce::roundToInt(ClockedToneEditor::kW * percent / 100.0), juce::roundToInt(ClockedToneEditor::kH * percent / 100.0)); refresh(); }
    juce::Image picture(float scale = 1.0f) { return ed->createComponentSnapshot(ed->getLocalBounds(), true, scale); }
};
static void pump(int ms = 30) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }
template <class T> std::vector<T*> all(juce::Component& c, bool visibleOnly = true)
{
    std::vector<T*> v;
    for (auto* k : c.getChildren()) { if (visibleOnly && !k->isVisible()) continue; if (auto* t = dynamic_cast<T*>(k)) v.push_back(t); else for (auto* x : all<T>(*k, visibleOnly)) v.push_back(x); }
    return v;
}
static juce::TextButton* button(juce::Component& c, const juce::String& words, int nth = 0) { for (auto* b : all<juce::TextButton>(c)) if (b->getButtonText() == words && nth-- == 0) return b; return nullptr; }
static void click(juce::TextButton* b) { CHECK(b != nullptr, "a button is missing"); if (b == nullptr) return; CHECK(b->isEnabled(), "%s is greyed out", b->getButtonText().toRawUTF8()); if (b->getClickingTogglesState()) b->setToggleState(b->getRadioGroupId() != 0 ? true : !b->getToggleState(), juce::dontSendNotification); if (b->onClick) b->onClick(); }
static bool answer(int result) { pump(); auto* m = juce::ModalComponentManager::getInstance(); if (m->getNumModalComponents() == 0) return false; auto* c = m->getModalComponent(0); c->exitModalState(result); pump(); return true; }
static juce::ComboBox* presetBox(juce::Component& c) { for (auto* b : all<juce::ComboBox>(c)) if (b->getName() == "Preset") return b; return nullptr; }
static juce::AlertWindow* dialog() { pump(); return dynamic_cast<juce::AlertWindow*>(juce::ModalComponentManager::getInstance()->getModalComponent(0)); }
// as the desktop does it: the name field first, then the dialog around it
static void pressKey(juce::AlertWindow& a, const juce::KeyPress& k) { if (!a.getTextEditor("name")->keyPressed(k)) static_cast<juce::Component&>(a).keyPressed(k); }
static bool noDialog() { return dialog() == nullptr; }
static bool menuHas(const juce::PopupMenu& m, int id, const juce::String& words, bool enabled = true, bool ticked = false) { for (juce::PopupMenu::MenuItemIterator i(m); i.next();) { auto& t = i.getItem(); if (t.itemID == id) return t.text == words && t.isEnabled == enabled && t.isTicked == ticked; } return false; }
static juce::MouseEvent mouse(juce::Component& c, juce::Point<float> at, juce::Point<float> down, int clicks = 1)
{
    return {juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time(), down, juce::Time(), clicks, at != down};
}
static void drag(juce::Component& c, juce::Point<float> from, float up) { const auto to = from.translated(0, -up); c.mouseDown(mouse(c, from, from)); if (up != 0) c.mouseDrag(mouse(c, to, from)); c.mouseUp(mouse(c, to, from)); }
static void wheel(juce::Component& c, juce::Point<float> at, float dy, bool smooth = false) { juce::MouseWheelDetails w; w.deltaX = 0; w.deltaY = dy; w.isReversed = false; w.isSmooth = smooth; w.isInertial = false; c.mouseWheelMove(mouse(c, at, at), w); }

static juce::String controlList(Proc& p)
{
    juce::String s; int n = 0;
    for (auto* q : p.getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(q); const auto range = r->getNormalisableRange();
        s << ++n << " | " << r->paramID << " | " << r->getName(100) << " | hint " << r->getVersionHint() << " | " << juce::String(range.start, 3) << " .. " << juce::String(range.end, 3) << " | default " << juce::String(r->convertFrom0to1(r->getDefaultValue()), 3);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(q)) s << " | " << c->choices.joinIntoString(", ");
        s << "\n";
    }
    return s;
}

// every picture-worthy state of the window
static void states(Win& w, std::function<void(const char*)> look)
{
    look("start");
    w.set("seq_scale", 1); w.h.ppq = 32; w.play(2.6); look("playing");
    const char* lanes[] = {"PROB", "RATCH", "GATE", "ACCENT", "OCT", "COND"};
    w.p.sequencer().deserialize("57:100:80:x3,60:100:50:x8:a,64:100:g100:o40:c2/3,r,62:100:x2:c8/8,60:100:o100:a,55:100:g5,57:100:0,121:100:c3/7,64:100,65:100:20,r,64:100,62:100:a,61:100,r,60:100,61:100,62:100,r");
    w.set("seq_loop", 14);
    for (auto* l : lanes) { click(button(*w.ed, l)); w.refresh(); look(l); }
    click(button(*w.ed, "PITCH")); click(button(*w.ed, "17-32")); w.refresh(); look("page 17-32");
    w.set("seq_dir", 10); w.set("seq_run_max", 32); w.refresh(); click(button(*w.ed, "CHANCE")); look("chance"); click(button(*w.ed, "DONE")); click(button(*w.ed, "1-16"));
    w.set("seq_dir", 2); w.set("tr_dir", 2); w.set("tr_moves", 1); w.set("tr_every", 64); w.set("tr_divide", 16); w.set("seq_divide", 16); w.set("seq_swing", 66.6f); w.set("seq_seed", 99); w.set("seq_sync", 0); w.set("seq_scale", 13); w.set("seq_xpose", 1); w.p.setKeyTranspose(-24); w.set("seq_div", 7); w.set("seq_octmode", 5);
    for (int i = 0; i < 16; ++i) { w.p.copyPatternSlot(0, i); w.p.setSlotRepeats(i, 16); } w.p.setChain(true); for (int i = 0; i < 8; ++i) w.p.transposer().setInterval(i, i % 2 ? 24 : -24); w.refresh(); look("full");
    w.set("tr_on", 0); w.set("tr_steps", 3); w.set("tr_moves", 2); w.set("tr_clock", 7); w.p.setSeqRecording(true); w.p.selectPatternSlot(15); w.refresh(); w.refresh(); look("off and recording"); w.p.setSeqRecording(false);
}

static void checkLayout(Win& w, const char* state, int percent)
{
    auto& ed = *w.ed; const float s = (float) ed.getWidth() / ClockedToneEditor::kW;
    std::vector<juce::Component*> kids;
    for (auto* c : ed.getChildren())
        if (c->isVisible() && (dynamic_cast<juce::Button*>(c) || dynamic_cast<juce::ComboBox*>(c) || dynamic_cast<juce::Label*>(c) || dynamic_cast<juce::Slider*>(c))) kids.push_back(c);
    const auto name = [](juce::Component* c) { if (auto* b = dynamic_cast<juce::Button*>(c)) return b->getButtonText(); if (auto* l = dynamic_cast<juce::Label*>(c)) return l->getText(); return c->getComponentID() + c->getName(); };
    for (size_t i = 0; i < kids.size(); ++i)
    {
        const auto r = kids[i]->getBounds();
        CHECK(ed.getLocalBounds().contains(r) && !r.isEmpty(), "%s at %d%%: %s is outside the window", state, percent, name(kids[i]).toRawUTF8());
        for (size_t j = i + 1; j < kids.size(); ++j)
        {
            const auto o = r.getIntersection(kids[j]->getBounds());
            const bool knobAndName = (dynamic_cast<juce::Slider*>(kids[i]) && dynamic_cast<juce::Label*>(kids[j]));
            CHECK(o.getWidth() <= 1 || o.getHeight() <= (knobAndName ? 3 : 1), "%s at %d%%: %s and %s overlap", state, percent, name(kids[i]).toRawUTF8(), name(kids[j]).toRawUTF8());
        }
        if (r.getY() > 40 * s)
        {
            bool inFrame = false;
            for (auto& f : ed.frames()) if ((f.units.toFloat() * s).toNearestInt().expanded(1).contains(r)) inFrame = true;
            CHECK(inFrame, "%s at %d%%: %s is not inside one frame", state, percent, name(kids[i]).toRawUTF8());
        }
    }
    auto* look = dynamic_cast<PanelLook*>(&ed.getLookAndFeel());
    for (auto* b : all<juce::TextButton>(ed))
        CHECK(dynamic_cast<SlotButton*>(b) || PdStyle::widthOf(b->getButtonText(), look->getTextButtonFont(*b, b->getHeight())) <= look->buttonTextRoom(*b) + 1.5f, "%s at %d%%: the words of %s do not fit", state, percent, b->getButtonText().toRawUTF8());
    for (auto* l : all<juce::Label>(ed))
    {
        const auto f = look->getLabelFont(*l);
        CHECK(PdStyle::widthOf(l->getText(), f) <= (float) l->getWidth() + 2.0f, "%s at %d%%: '%s' does not fit (%.1f in %d)", state, percent, l->getText().toRawUTF8(), PdStyle::widthOf(l->getText(), f), l->getWidth());
    }
    for (auto* box : all<juce::ComboBox>(ed))
        for (int i = 0; i < box->getNumItems(); ++i)
        {
            const float room = (float) box->getWidth() - 30.0f * s; const auto t = box->getItemText(i);
            CHECK(PdStyle::widthOf(t, PdStyle::fitted(t, room, 11.0f * s, 0.4f * s)) <= room + 1.5f, "%d%%: '%s' does not fit its list", percent, t.toRawUTF8());
        }
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File golden = juce::File(CT_GOLDEN_DIR).getChildFile("control-list.txt");
    if (argc > 1 && juce::String(argv[1]) == "--write-golden") { Proc p; golden.replaceWithText(controlList(p)); return 0; }
    if (argc > 2 && juce::String(argv[1]) == "--snapshot")
    {
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]); dir.createDirectory(); int n = 0;
        auto write = [&](const juce::Image& im, const juce::String& name) { auto f = dir.getChildFile(name + ".png"); f.deleteFile(); juce::FileOutputStream o(f); juce::PNGImageFormat().writeImageToStream(im, o); };
        Win w; states(w, [&](const char* st) { write(w.picture(1.5f), juce::String(++n).paddedLeft('0', 2) + " " + st); });
        {
            presetScratch().deleteRecursively(); Win v; juce::String err; for (auto* x : {"Low tide", "My preset 1", "Glass bells for Sunday am"}) { v.p.loadFactoryPreset(3); v.p.saveUserPreset(x, err); }
            v.refresh(); write(v.picture(1.5f), "preset own"); v.p.loadFactoryPreset(6); v.h.ppq = 32; v.play(1.1); v.set("seq_gate", 0.4f); v.refresh(); write(v.picture(1.5f), "preset factory, changed");
            v.p.loadUserPreset("Low tide"); v.refresh(); v.ed->addToDesktop(0); v.ed->setTopLeftPosition(0, 0); presetBox(*v.ed)->showPopup();
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i) if (auto* c = juce::Desktop::getInstance().getComponent(i)) if (c != v.ed.get()) write(c->createComponentSnapshot(c->getLocalBounds(), true, 1.5f), "preset menu");
            juce::PopupMenu::dismissAllActiveMenus(); pump(300); click(button(*v.ed, "SAVE")); if (auto* a = dialog()) write(a->createComponentSnapshot(a->getLocalBounds(), true, 1.5f), "dialog save"); answer(1); if (auto* a = dialog()) write(a->createComponentSnapshot(a->getLocalBounds(), true, 1.5f), "dialog replace"); answer(0);
            v.set("seq_gate", 0.7f); v.refresh(); click(button(*v.ed, ">")); if (auto* a = dialog()) write(a->createComponentSnapshot(a->getLocalBounds(), true, 1.5f), "dialog load"); answer(0); v.ed->removeFromDesktop(); presetScratch().deleteRecursively();
        }
        Win z; z.h.ppq = 32; z.play(2.6); for (int pc : {60, 90, 150}) { z.size(pc); write(z.picture(), "zoom " + juce::String(pc)); }
        return 0;
    }

    std::printf("the control list is the recorded one\n");
    { Proc p; const auto now = controlList(p), was = golden.loadFileAsString().replace("\r\n", "\n"); CHECK(p.getParameters().size() == 34, "34 controls"); CHECK(now == was, "the control list changed:\n%s", now.toRawUTF8()); }

    std::printf("layout: every state at every size\n");
    for (int pc : WindowSize::kZooms) { Win w; states(w, [&](const char* st) { w.size(pc); checkLayout(w, st, pc); }); }

    std::printf("every control on the window drives its setting, and follows it\n");
    {
        Win w; std::set<juce::String> seen;
        for (auto* s : all<juce::Slider>(*w.ed, false))
        {
            const auto id = s->getComponentID(); if (id.isEmpty()) continue; seen.insert(id);
            auto* r = dynamic_cast<juce::RangedAudioParameter*>(w.p.apvts.getParameter(id)); CHECK(r != nullptr, "%s", id.toRawUTF8());
            const auto rg = r->getNormalisableRange(); s->setValue(rg.end, juce::sendNotificationSync); CHECK(std::abs(r->convertFrom0to1(r->getValue()) - rg.end) < 0.01f, "%s: knob to setting", id.toRawUTF8());
            r->setValueNotifyingHost(0.0f); pump(2); CHECK(std::abs(s->getValue() - rg.start) < 0.01, "%s: setting to knob", id.toRawUTF8());
            for (float v : {0.0f, 0.3f, 1.0f}) { const double real = r->convertFrom0to1(v); const auto t = s->getTextFromValue(real); CHECK(std::abs(s->getValueFromText(t) - real) < 0.02 * (rg.end - rg.start) + 0.51 * rg.interval, "%s: '%s' typed in", id.toRawUTF8(), t.toRawUTF8()); }
        }
        for (auto* b : all<juce::ComboBox>(*w.ed))
        {
            const auto id = b->getComponentID(); if (id.isEmpty()) continue; seen.insert(id);
            for (int i = 0; i < b->getNumItems(); ++i) { b->setSelectedItemIndex(i, juce::sendNotificationSync); CHECK(juce::roundToInt(w.get(id.toRawUTF8())) == i, "%s item %d", id.toRawUTF8(), i); }
            w.set(id.toRawUTF8(), 0); pump(2); CHECK(b->getSelectedItemIndex() == 0, "%s follows", id.toRawUTF8());
        }
        for (auto* b : all<juce::TextButton>(*w.ed))
        {
            const auto id = b->getComponentID(); if (id.isEmpty()) continue;
            if (id.startsWith("tr_moves=")) { seen.insert("tr_moves"); b->setToggleState(true, juce::sendNotificationSync); CHECK(juce::roundToInt(w.get("tr_moves")) == id.getLastCharacter() - '0', "%s", id.toRawUTF8()); continue; }
            seen.insert(id); const bool was = w.get(id.toRawUTF8()) > 0.5f; b->setToggleState(!was, juce::sendNotificationSync); CHECK((w.get(id.toRawUTF8()) > 0.5f) != was, "%s", id.toRawUTF8());
            w.set(id.toRawUTF8(), was); pump(2); CHECK(b->getToggleState() == was, "%s follows", id.toRawUTF8());
        }
        for (auto* q : w.p.getParameters()) CHECK(seen.count(dynamic_cast<juce::RangedAudioParameter*>(q)->paramID), "%s has no control on the window", dynamic_cast<juce::RangedAudioParameter*>(q)->paramID.toRawUTF8());
    }

    std::printf("editing steps with the mouse\n");
    for (int pc : {60, 100, 150})
    {
        Win w; w.size(pc); auto& m = w.ed->melodyRings(); auto& t = w.ed->transposeRing(); auto& q = w.p.sequencer();
        auto step = [&](int i) { SeqStep s[32]; int len, pl; q.snapshot(s, len, pl); return s[i]; };
        for (int i = 0; i < 16; ++i) { const auto c = m.stepCentre(i) + m.getPosition().toFloat(); CHECK(w.ed->getComponentAt(c.toInt()) == &m, "step %d can be reached", i + 1); }
        for (int i = 0; i < 8; ++i) { const auto c = t.stepCentre(i) + t.getPosition().toFloat(); CHECK(w.ed->getComponentAt(c.toInt()) == &t, "transpose step %d can be reached", i + 1); }
        drag(m, m.stepCentre(8), 12); CHECK(step(8).note == 62, "drag up 12 = +2 semitones, got %d", step(8).note);
        drag(m, m.stepCentre(9), 0); CHECK(step(9).rest, "a click makes a rest"); drag(m, m.stepCentre(9), 0); CHECK(!step(9).rest && step(9).note == 64, "and brings the note back");
        wheel(m, m.stepCentre(0), 0.2f); CHECK(step(0).note == 58, "wheel"); for (int i = 0; i < 4; ++i) wheel(m, m.stepCentre(0), 0.021f, true); CHECK(step(0).note == 59, "a trackpad needs a little movement, got %d", step(0).note);
        w.set("seq_scale", 1); w.refresh(); wheel(m, m.stepCentre(1), 0.2f); CHECK(step(1).note == 62, "in scale steps");
        struct { const char* lane; float up; std::function<int(SeqStep)> v; int want, back; } lanes[] = {
            {"PROB", -30, [](SeqStep s) { return (int) s.prob; }, 70, 100}, {"RATCH", 36, [](SeqStep s) { return (int) s.ratchet; }, 4, 1}, {"GATE", 20, [](SeqStep s) { return (int) s.gate; }, 70, 0},
            {"OCT", 40, [](SeqStep s) { return (int) s.octChance; }, 40, 0}, {"COND", 12, [](SeqStep s) { return s.condA * 10 + s.condB; }, 22, 11}};
        for (auto& l : lanes) { click(button(*w.ed, l.lane)); drag(m, m.stepCentre(4), l.up); CHECK(l.v(step(4)) == l.want, "%s drag: %d", l.lane, l.v(step(4))); m.mouseDoubleClick(mouse(m, m.stepCentre(4), m.stepCentre(4), 2)); CHECK(l.v(step(4)) == l.back, "%s double-click", l.lane); }
        click(button(*w.ed, "ACCENT")); drag(m, m.stepCentre(4), 0); CHECK(step(4).accent, "ACCENT click"); click(button(*w.ed, "PITCH"));
        click(button(*w.ed, "17-32")); drag(m, m.stepCentre(19), 0); CHECK(q.length() == 20 && !step(19).rest && step(18).rest, "clicking step 20 extends the pattern"); CHECK(w.ed->frames()[0].title == "MELODY 17-24", "titles follow the page");
        drag(t, t.stepCentre(0), 42); CHECK(w.p.transposer().interval(0) == 7, "transpose drag"); drag(t, t.stepCentre(0), 600); CHECK(w.p.transposer().interval(0) == 24, "limit"); t.mouseDoubleClick(mouse(t, t.stepCentre(0), t.stepCentre(0), 2)); CHECK(w.p.transposer().interval(0) == 0, "double-click = 0"); wheel(t, t.stepCentre(3), -0.2f); CHECK(w.p.transposer().interval(3) == -3, "transpose wheel");
    }

    std::printf("the buttons\n");
    {
        Win w; auto& q = w.p.sequencer(); auto& ed = *w.ed;
        click(button(ed, "DEL")); CHECK(q.length() == 15, "DEL"); click(button(ed, "REST")); CHECK(q.length() == 16, "REST"); click(button(ed, "CLEAR")); CHECK(q.length() == 0, "CLEAR"); click(button(ed, "RANDOM")); CHECK(q.length() == 16, "RANDOM on an empty pattern asks nothing");
        auto before = q.serialize(); click(button(ed, "RANDOM")); CHECK(answer(0), "RANDOM asks"); CHECK(q.serialize() == before, "CANCEL changes nothing"); click(button(ed, "RANDOM")); answer(1); CHECK(q.serialize() != before, "REPLACE");
        click(button(ed, "REC")); CHECK(w.p.isSeqRecording(), "REC"); click(button(ed, "REC")); CHECK(!w.p.isSeqRecording(), "REC off");
        w.refresh(); click(button(ed, "COPY")); click(button(ed, "3")); w.refresh(); CHECK(w.p.patternSlotHasSteps(2) && w.p.getPatternSlot() == 0, "COPY to slot 3"); click(button(ed, "3")); CHECK(w.p.getPatternSlot() == 2, "slot 3"); click(button(ed, "COPY")); click(button(ed, "1")); CHECK(answer(0) && w.p.getPatternSlot() == 2, "COPY over a pattern asks");
        w.refresh(); click(button(ed, "COPY", 1)); click(button(ed, "2", 1)); CHECK(w.p.transposeSlotUsed(1), "transpose COPY"); click(button(ed, "2", 1)); CHECK(w.p.getTransposeSlot() == 1, "transpose slot 2"); click(button(ed, "CLEAR", 1)); CHECK(!w.p.transposeSlotUsed(1), "transpose CLEAR"); click(button(ed, "RANDOM", 1)); CHECK(w.p.transposeSlotUsed(1), "transpose RANDOM");
        click(button(ed, "OFF")); w.refresh(); CHECK(w.p.getChain() && button(ed, "ON") != nullptr, "CHAIN"); click(button(ed, "AT LOOP END")); CHECK(w.p.getSlotAtLoopEnd(), "AT LOOP END"); w.p.setKeyTranspose(5); click(button(ed, "RESET")); CHECK(w.p.getKeyTranspose() == 0, "RESET");
        CHECK(!button(ed, "PLAY")->isEnabled() && !button(ed, "RETRIG")->isEnabled() && !button(ed, "RETRIG", 1)->isEnabled(), "Free-sync buttons are grey in Logic sync"); w.set("seq_sync", 0); w.refresh(); CHECK(button(ed, "PLAY")->isEnabled() && button(ed, "RETRIG")->isEnabled() && button(ed, "RETRIG", 1)->isEnabled(), "and work in Free sync");
        for (auto* b : all<juce::ComboBox>(ed)) if (b->getName() == "Slot plays") { b->setSelectedId(5, juce::sendNotificationSync); CHECK(w.p.getSlotRepeats(w.p.getPatternSlot()) == 5, "slot plays"); }
    }

    std::printf("presets: the menu, < and >, SAVE, replace, delete\n");
    {
        using E = ClockedToneEditor; using K = Proc::PresetKind; presetScratch().deleteRecursively();
        Win w; auto& ed = *w.ed; auto& p = w.p; auto shown = [&] { w.refresh(); return presetBox(ed)->getText(); }; auto choose = [&](int id) { (void) ed.presetMenu(); ed.presetMenuChosen(id); };
        CHECK(shown() == "INIT", "a new one shows INIT"); auto m = ed.presetMenu(); CHECK(m.getNumItems() == 1 + 12 + 1 + 2 + 2, "INIT, 12, 'none yet', DELETE, SHOW and two headings: %d", m.getNumItems());
        CHECK(menuHas(m, E::kMenuInit, "INIT", true, true) && menuHas(m, E::kMenuFactory, "Rack Patch") && menuHas(m, E::kMenuFactory + 11, "Weather") && menuHas(m, E::kMenuDelete, "DELETE (load one of yours first)", false) && menuHas(m, E::kMenuShow, "SHOW MY PRESETS"), "the menu");
        for (int i = 0; i < 12; ++i) { click(button(ed, ">")); CHECK(noDialog(), "> asks nothing"); CHECK(shown() == Proc::factoryPresetName(i), "> %d: %s", i, shown().toRawUTF8()); }
        click(button(ed, ">")); CHECK(shown() == "INIT", "round to INIT"); click(button(ed, "<")); CHECK(shown() == "Weather", "< goes back round"); choose(E::kMenuFactory + 4); CHECK(shown() == "Seven Drift" && noDialog() && menuHas(ed.presetMenu(), E::kMenuFactory + 4, "Seven Drift", true, true), "chosen in the menu");
        // SAVE with the name that is there already: no typing needed
        w.set("seq_gate", 0.9f); CHECK(shown() == "* Seven Drift", "changed: %s", shown().toRawUTF8()); click(button(ed, "SAVE")); auto* d = dialog(); CHECK(d != nullptr && d->getTextEditorContents("name") == "My preset 1", "SAVE suggests a name"); CHECK(answer(1), "SAVE"); CHECK(noDialog() && shown() == "My preset 1" && p.userPresetExists("My preset 1"), "saved: %s", shown().toRawUTF8());
        click(button(ed, "SAVE")); if (auto* a = dialog()) a->getTextEditor("name")->setText("Low tide"); answer(0); CHECK(!p.userPresetExists("Low tide") && shown() == "My preset 1", "CANCEL saves nothing"); click(button(ed, "SAVE")); if (auto* a = dialog()) a->getTextEditor("name")->setText(" Low/ tide "); answer(1); CHECK(p.userPresetExists("Low tide") && shown() == "Low tide", "typed: %s", shown().toRawUTF8());
        // the return and escape keys
        click(button(ed, "SAVE")); if (auto* a = dialog()) { a->getTextEditor("name")->setText("By key"); pressKey(*a, juce::KeyPress(juce::KeyPress::returnKey)); } pump(); CHECK(p.userPresetExists("By key") && shown() == "By key", "return"); click(button(ed, "SAVE")); if (auto* a = dialog()) { a->getTextEditor("name")->setText("Not this"); pressKey(*a, juce::KeyPress(juce::KeyPress::escapeKey)); } pump(); CHECK(noDialog() && !p.userPresetExists("Not this"), "escape");
        // a replacement asks; a built-in name is refused
        w.set("seq_gate", 0.2f); const auto n = p.listUserPresets().size(); click(button(ed, "SAVE")); CHECK(dialog() != nullptr && dialog()->getTextEditorContents("name") == "By key", "suggests the loaded one"); answer(1); CHECK(answer(0) && shown() == "* By key", "REPLACE? CANCEL"); click(button(ed, "SAVE")); answer(1); CHECK(answer(1) && shown() == "By key" && p.listUserPresets().size() == n, "REPLACE");
        for (auto* x : {"Rack Patch", "init", "  "}) { click(button(ed, "SAVE")); if (auto* a = dialog()) a->getTextEditor("name")->setText(x); answer(1); CHECK(!noDialog(), "'%s' is refused", x); answer(1); CHECK(p.listUserPresets().size() == n && noDialog(), "and not saved"); }
        // loading asks when something would be lost
        const auto sound = [&] { return p.sequencer().serialize() + p.transposer().serialize(); }; p.sequencer().toggleRest(0); auto was = sound(); click(button(ed, ">")); CHECK(dialog() != nullptr, "> asks"); answer(0); CHECK(sound() == was && shown() == "* By key", "CANCEL changes nothing"); choose(E::kMenuInit); CHECK(answer(1) && shown() == "INIT" && p.isInit(), "LOAD INIT");
        choose(E::kMenuUser); CHECK(shown() == "By key", "mine, by name: %s", shown().toRawUTF8()); click(button(ed, ">")); CHECK(shown() == "Low tide", "> goes on to the next of mine"); click(button(ed, ">")); click(button(ed, ">")); CHECK(shown() == "INIT", "and round");
        // the pattern lights follow
        choose(E::kMenuFactory + 9); w.refresh(); CHECK(w.p.sequencer().length() == 32 && noDialog(), "Long Story has 32 steps");
        // delete
        choose(E::kMenuUser); m = ed.presetMenu(); CHECK(menuHas(m, E::kMenuDelete, "DELETE \"By key\"") && menuHas(m, E::kMenuUser, "By key", true, true), "DELETE names it"); was = sound(); choose(E::kMenuDelete); CHECK(answer(0) && p.userPresetExists("By key"), "CANCEL keeps it"); choose(E::kMenuDelete); CHECK(answer(1) && !p.userPresetExists("By key") && sound() == was && shown().isEmpty() && noDialog(), "deleted, and it plays on");
        choose(E::kMenuFactory); CHECK(answer(1), "what was deleted counts as not saved"); CHECK(shown() == "Rack Patch", "loaded");
        // a file that has gone since the menu was opened
        (void) ed.presetMenu(); presetScratch().deleteRecursively(); was = sound(); ed.presetMenuChosen(E::kMenuUser); CHECK(!noDialog(), "says so"); answer(1); CHECK(sound() == was && shown() == "Rack Patch", "and changes nothing");
        // with an old project (no preset in it)
        w.set("seq_gate", 0.77f); juce::MemoryBlock b; p.getStateInformation(b); auto x = juce::AudioProcessor::getXmlFromBinary(b.getData(), (int) b.getSize()); for (auto* id : {"presetKind", "presetName", "presetData"}) x->removeAttribute(id); juce::AudioProcessor::copyXmlToBinary(*x, b); p.setStateInformation(b.getData(), (int) b.getSize()); CHECK(shown().isEmpty() && p.getPresetKind() == K::None, "an old project shows PRESET"); was = sound(); click(button(ed, ">")); CHECK(answer(0) && sound() == was, "and is not replaced without asking");
        // the menu opens and closes on the window itself, and the window can be closed with it, or a dialog, open
        // (without the keyboard focus, as on a build server, a menu may close itself at once: closed again is what counts)
        auto press = [&](E& e) { auto* b = presetBox(e); b->mouseDown(mouse(*b, {20, 8}, {20, 8})); };
        for (int i = 0; i < 3; ++i) { press(ed); CHECK(presetBox(ed)->isPopupActive(), "a click opens the menu (%d)", i); pump(60); juce::PopupMenu::dismissAllActiveMenus(); pump(300); CHECK(!presetBox(ed)->isPopupActive(), "and it can be opened again"); }
        press(ed); pump(20); w.open(); pump(60); juce::PopupMenu::dismissAllActiveMenus(); pump(100); click(button(*w.ed, "SAVE")); w.open(); answer(1); pump(60); juce::ModalComponentManager::getInstance()->cancelAllModalComponents(); pump(60);
        // every factory name fits its box, with the * too
        for (int pc : WindowSize::kZooms) { Win z; z.size(pc); const float sc = (float) z.ed->getWidth() / E::kW; const float room = 150 * sc - juce::roundToInt(10 * sc) - juce::roundToInt(20 * sc) - 1; for (int i = 0; i < 12; ++i) { const auto t = "* " + Proc::factoryPresetName(i); CHECK(PdStyle::widthOf(t, PdStyle::fitted(t, room, 11 * sc, 0.4f * sc)) <= room + 0.5f, "%d%%: %s", pc, t.toRawUTF8()); } }
        presetScratch().deleteRecursively();
    }

    std::printf("the adder shows what is played\n");
    { Win w; w.set("seq_scale", 1); w.h.ppq = 32; w.play(2.55); CHECK(w.ed->adderView().shown() == "F3 0 0 F3 F3", "step 11 in phrase 9: %s", w.ed->adderView().shown().toRawUTF8()); w.play(4); w.play(4); CHECK(w.ed->adderView().shown() == "F3 +3 0 G#3 G3", "two phrases on: %s", w.ed->adderView().shown().toRawUTF8()); }

    std::printf("the window's size\n");
    {
        Win a(false, {0, 0, 1440, 815}); CHECK(a.ed->getWidth() == 1240, "15-inch Intel laptop (1440 x 900, menu bar and Dock taken off): %d", a.ed->getWidth());
        Win b(false, {0, 0, 1512, 860}); CHECK(b.ed->getWidth() == 1240, "14-inch laptop: %d", b.ed->getWidth()); Win c(false, {0, 0, 1280, 700}); CHECK(c.ed->getHeight() <= 610 && c.ed->getWidth() <= 1260, "a small screen"); Win big; CHECK(big.ed->getWidth() == 1240, "never above 100%% by itself");
        for (auto* z : all<juce::ComboBox>(*big.ed)) if (z->getName() == "Zoom") z->setSelectedId(75, juce::sendNotificationSync);
        CHECK(big.ed->getWidth() == 930, "ZOOM 75"); Win again(true); CHECK(again.ed->getWidth() == 930, "remembered");
    }

    std::printf("a moving step is cheap to draw, and redrawing only that leaves the same picture as drawing everything\n");
    {
        Win w; w.h.ppq = 32; w.set("seq_scale", 1); auto& m = w.ed->melodyRings(); auto& t = w.ed->transposeRing(); auto& a = w.ed->adderView();
        auto draw = [](juce::Component& c, juce::Image& im, const juce::RectangleList<int>* only) { juce::Graphics g(im); if (only) { g.reduceClipRegion(*only); g.setColour(PdStyle::panel()); g.fillAll(); } c.paint(g); };
        auto blank = [](juce::Component& c) { juce::Image im(juce::Image::RGB, c.getWidth(), c.getHeight(), true); juce::Graphics g(im); g.fillAll(PdStyle::panel()); return im; };
        auto differ = [](const juce::Image& x, const juce::Image& y) { int n = 0; for (int j = 0; j < x.getHeight(); ++j) for (int i = 0; i < x.getWidth(); ++i) { const auto p = x.getPixelAt(i, j), q = y.getPixelAt(i, j); if (std::abs(p.getRed() - q.getRed()) + std::abs(p.getGreen() - q.getGreen()) + std::abs(p.getBlue() - q.getBlue()) > 24) ++n; } return n; };
        w.play(0.05); auto im = blank(m), it = blank(t), ia = blank(a); draw(m, im, nullptr); draw(t, it, nullptr); draw(a, ia, nullptr);
        double spent = 0; int moves = 0, bad = 0, before = m.playingStep(), trBefore = w.p.transposer().playingStep();
        for (int i = 0; i < 40; ++i)
        {
            w.play(0.25); const int now = m.playingStep(), trNow = w.p.transposer().playingStep(); juce::RectangleList<int> rm, rt, ra;
            for (int x : {before, now}) { rm.add(m.stepArea(x)); rm.add(m.middleArea(x)); } for (int x : {trBefore, trNow}) rt.add(t.stepArea(x)); rt.add(t.middleArea()); for (int n = 0; n < 5; ++n) ra.add(a.nodeArea(n));
            const auto start = juce::Time::getHighResolutionTicks(); draw(m, im, &rm); if (trNow != trBefore) draw(t, it, &rt); draw(a, ia, &ra); spent += juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start); ++moves;
            auto fm = blank(m), ft = blank(t), fa = blank(a); draw(m, fm, nullptr); draw(t, ft, nullptr); draw(a, fa, nullptr); bad += differ(fm, im) + differ(ft, it) + differ(fa, ia); before = now; trBefore = trNow;
        }
        const double ms = spent * 1000.0 / moves; std::printf("  %.2f ms per step\n", ms); CHECK(ms < 25.0, "%.1f ms", ms); CHECK(bad == 0, "%d pixels differ", bad);
    }
    std::printf("panel_check: %lld checks, %d failed\n%s\n", checks, failures, failures ? "FAILED" : "PASS");
    return failures ? 1 : 0;
}
