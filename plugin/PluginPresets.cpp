// Clocked Tone's presets: INIT, the factory presets and the user's own (small readable files on this computer).
#include "PluginProcessor.h"
#include "FactoryPresets.h"

namespace
{
const char* const kExtension = ".clockedtone";
const char* const kTag = "clockedTonePreset";

// patterns are compared as text: write them the one way the plugin writes them
std::string tidyMelody(const std::string& text)
{
    auto s = std::make_unique<StepSequencer>();
    s->deserialize(text);
    return s->serialize();
}
std::string tidyTranspose(const std::string& text)
{
    Transposer t;
    t.deserialize(text);
    return t.serialize();
}
// an accented letter can be stored in two ways, and a Mac disk may hand back the other one
juce::String oneSpelling(const juce::String& s)
{
#if JUCE_MAC
    return s.convertToPrecomposedUnicode();
#else
    return s;
#endif
}
juce::String nameOf(const juce::File& f) { return oneSpelling(f.getFileName().dropLastCharacters(juce::String(kExtension).length())); }
} // namespace

// ---- what is in a preset ------------------------------------------------------------------------------------------------------
ClockedToneProcessor::PresetData ClockedToneProcessor::initData() const
{
    PresetData d;
    for (int i = 0; i < kNumParams; ++i) d.value[(size_t) i] = param(i).getDefaultValue();
    d.melody = initMelody();
    d.transpose = initTranspose();
    return d;
}

ClockedToneProcessor::PresetData ClockedToneProcessor::factoryData(int index) const
{
    const auto& f = FactoryPresets::kAll[index];
    auto d = initData();
    for (const auto& item : juce::StringArray::fromTokens(f.settings, ";", ""))
    {
        const auto id = item.upToFirstOccurrenceOf("=", false, false).trim(), words = item.fromFirstOccurrenceOf("=", false, false).trim();
        bool known = false;
        for (int i = 0; i < kNumParams; ++i)
            if (inPreset(i) && param(i).paramID == id) { d.value[(size_t) i] = param(i).getValueForText(words); known = true; }
        jassert(known); juce::ignoreUnused(known);
    }
    d.melody = f.melody;
    d.transpose = f.transpose;
    return d;
}

ClockedToneProcessor::PresetData ClockedToneProcessor::currentData() const
{
    PresetData d;
    for (int i = 0; i < kNumParams; ++i) d.value[(size_t) i] = param(i).getValue();
    d.melody = seq_.serialize();
    d.transpose = seq_.transposer().serialize();
    d.keys = keyTranspose_.load();
    return d;
}

bool ClockedToneProcessor::differs(const PresetData& d) const
{
    for (int i = 0; i < kNumParams; ++i)
        if (inPreset(i) && std::abs(param(i).getValue() - d.value[(size_t) i]) > 1e-4f) return true; // (less than any knob can move)
    return keyTranspose_.load() != d.keys || seq_.serialize() != d.melody || seq_.transposer().serialize() != d.transpose;
}

std::unique_ptr<juce::XmlElement> ClockedToneProcessor::toXml(const PresetData& d) const
{
    auto xml = std::make_unique<juce::XmlElement>(kTag);
    xml->setAttribute("version", 1);
    xml->setAttribute("melody", juce::String(d.melody));
    xml->setAttribute("transpose", juce::String(d.transpose));
    xml->setAttribute("keys", d.keys);
    for (int i = 0; i < kNumParams; ++i)
        if (inPreset(i))
        {
            auto* c = xml->createNewChildElement("control");
            c->setAttribute("id", param(i).paramID);
            c->setAttribute("value", (double) param(i).convertFrom0to1(d.value[(size_t) i]));
        }
    return xml;
}

// A control the file does not name is at its default; one this version does not know, or PLAY, SYNC or MUTE, is ignored.
bool ClockedToneProcessor::fromXml(const juce::XmlElement* xml, PresetData& d) const
{
    if (xml == nullptr || !xml->hasTagName(kTag) || !xml->hasAttribute("melody") || !xml->hasAttribute("transpose")) return false;
    d = initData();
    d.melody = tidyMelody(xml->getStringAttribute("melody").toStdString());
    d.transpose = tidyTranspose(xml->getStringAttribute("transpose").toStdString());
    d.keys = juce::jlimit(-127, 127, xml->getIntAttribute("keys", 0));
    for (auto* c : xml->getChildWithTagNameIterator("control"))
        for (int i = 0; i < kNumParams; ++i)
            if (inPreset(i) && param(i).paramID == c->getStringAttribute("id"))
            {
                const auto& range = param(i).getNormalisableRange();
                const auto v = (float) c->getDoubleAttribute("value", param(i).convertFrom0to1(param(i).getDefaultValue()));
                if (std::isfinite(v)) d.value[(size_t) i] = param(i).convertTo0to1(juce::jlimit(range.start, range.end, v));
            }
    return true;
}

// ---- loading ------------------------------------------------------------------------------------------------------------------
void ClockedToneProcessor::applyPreset(const PresetData& d)
{
    {
        const juce::SpinLock::ScopedLockType l(swapLock_);
        frozen_ = readSettings();
        settingsFrozen_ = true;
    }
    for (int i = 0; i < kNumParams; ++i)
        if (inPreset(i) && param(i).getValue() != d.value[(size_t) i]) param(i).setValueNotifyingHost(d.value[(size_t) i]);

    const juce::ScopedLock sl(slotLock_);
    const ChainHold hold(*this);
    std::string live;
    syncSlotsLocked(&live, true); // a pattern that was waiting for the loop end is dropped: this choice decides
    const juce::SpinLock::ScopedLockType l(swapLock_);
    if (live != d.melody) { seq_.deserialize(d.melody); seq_.restart(); }
    transposer().deserialize(d.transpose);
    setKeyTranspose(d.keys);
    settingsFrozen_ = false;
}

void ClockedToneProcessor::loadInit()
{
    const auto d = initData();
    applyPreset(d);
    setCurrentPreset(PresetKind::Init, {}, d);
}

bool ClockedToneProcessor::isInit() const { return !differs(initData()); }

int ClockedToneProcessor::numFactoryPresets() { return FactoryPresets::kCount; }

juce::String ClockedToneProcessor::factoryPresetName(int i)
{
    return i >= 0 && i < FactoryPresets::kCount ? juce::String(FactoryPresets::kAll[i].name) : juce::String();
}

bool ClockedToneProcessor::loadFactoryPreset(int i)
{
    if (i < 0 || i >= FactoryPresets::kCount) return false;
    const auto d = factoryData(i);
    applyPreset(d);
    setCurrentPreset(PresetKind::Factory, factoryPresetName(i), d);
    return true;
}

// ---- the user's own presets -----------------------------------------------------------------------------------------------------
juce::File ClockedToneProcessor::getPresetFolder() const
{
    return presetFolderOverride_ != juce::File() ? presetFolderOverride_ : dataFolder().getChildFile("Presets");
}

std::vector<ClockedToneProcessor::UserPreset> ClockedToneProcessor::listUserPresets() const
{
    std::vector<UserPreset> v;
    for (const auto& f : getPresetFolder().findChildFiles(juce::File::findFiles | juce::File::ignoreHiddenFiles, false, "*" + juce::String(kExtension)))
        v.push_back({nameOf(f), f});
    std::sort(v.begin(), v.end(), [](const UserPreset& a, const UserPreset& b) { return a.name.compareNatural(b.name) < 0; });
    return v;
}

bool ClockedToneProcessor::userPresetExists(const juce::String& name) const
{
    for (auto& p : listUserPresets()) if (p.name.equalsIgnoreCase(name)) return true;
    return false;
}

bool ClockedToneProcessor::loadUserPreset(const juce::String& name)
{
    for (auto& p : listUserPresets())
        if (p.name.equalsIgnoreCase(name))
        {
            PresetData d;
            if (p.file.getSize() > 1000000 || !fromXml(juce::parseXML(p.file).get(), d)) return false;
            applyPreset(d);
            setCurrentPreset(PresetKind::User, p.name, d);
            return true;
        }
    return false;
}

juce::String ClockedToneProcessor::cleanPresetName(const juce::String& name)
{
    juce::String s;
    const auto whole = oneSpelling(name);
    for (auto t = whole.getCharPointer(); !t.isEmpty(); ++t)
        if (*t >= 32 && *t != 127 && !juce::String("/\\:*?\"<>|").containsChar(*t)) s += *t;
    s = s.trim().trimCharactersAtStart(". ").substring(0, kPresetNameLength).trimEnd(); // (a leading dot would hide the file)
    return s;
}

bool ClockedToneProcessor::isReservedPresetName(const juce::String& name)
{
    if (name.equalsIgnoreCase("INIT")) return true;
    for (int i = 0; i < FactoryPresets::kCount; ++i) if (name.equalsIgnoreCase(FactoryPresets::kAll[i].name)) return true;
    return false;
}

juce::String ClockedToneProcessor::suggestPresetName() const
{
    if (getPresetKind() == PresetKind::User) return getPresetName();
    for (int n = 1;; ++n)
    {
        const auto name = "My preset " + juce::String(n);
        if (!userPresetExists(name)) return name;
    }
}

bool ClockedToneProcessor::saveUserPreset(const juce::String& wanted, juce::String& error)
{
    auto name = cleanPresetName(wanted);
    if (name.isEmpty()) { error = "Please type a name."; return false; }
    if (isReservedPresetName(name)) { error = "\"" + name + "\" is a built-in preset. Please choose another name."; return false; }
    const auto folder = getPresetFolder();
    if (const auto r = folder.createDirectory(); r.failed()) { error = "The preset folder could not be made:\n" + folder.getFullPathName(); return false; }
    auto file = folder.getChildFile(name + kExtension);
    for (auto& p : listUserPresets()) if (p.name.equalsIgnoreCase(name)) { file = p.file; name = p.name; break; } // replaced: it keeps its file

    // written to a temporary file first, so a preset that is being replaced is never left half written; then read back
    const auto d = currentData();
    PresetData back;
    if (!toXml(d)->writeTo(file) || !fromXml(juce::parseXML(file).get(), back) || back.melody != d.melody || back.transpose != d.transpose)
    {
        error = "The preset could not be written to:\n" + folder.getFullPathName();
        return false;
    }
    setCurrentPreset(PresetKind::User, name, d);
    return true;
}

bool ClockedToneProcessor::deleteUserPreset(const juce::String& name)
{
    for (auto& p : listUserPresets())
        if (p.name.equalsIgnoreCase(name))
        {
            if (!p.file.moveToTrash() || p.file.exists())
            {
                // no Trash to be had here: put it in a folder beside the presets instead, where the menu does not look
                const auto deleted = getPresetFolder().getChildFile("Deleted");
                if (deleted.createDirectory().failed() || !p.file.moveFileTo(deleted.getNonexistentChildFile(p.name, kExtension))) return false;
            }
            const juce::ScopedLock sl(presetLock_);
            if (presetKind_ == PresetKind::User && presetName_.equalsIgnoreCase(p.name)) { presetKind_ = PresetKind::None; presetName_ = {}; }
            return true;
        }
    return false;
}

// ---- which preset is it -----------------------------------------------------------------------------------------------------------
void ClockedToneProcessor::setCurrentPreset(PresetKind kind, const juce::String& name, const PresetData& d)
{
    const juce::ScopedLock sl(presetLock_);
    presetKind_ = kind;
    presetName_ = name;
    presetData_ = d;
}

ClockedToneProcessor::PresetKind ClockedToneProcessor::getPresetKind() const { const juce::ScopedLock sl(presetLock_); return presetKind_; }
juce::String ClockedToneProcessor::getPresetName() const { const juce::ScopedLock sl(presetLock_); return presetName_; }

bool ClockedToneProcessor::isPresetModified() const
{
    PresetData d;
    {
        const juce::ScopedLock sl(presetLock_);
        if (presetKind_ == PresetKind::None) return false;
        d = presetData_;
    }
    return differs(d);
}

bool ClockedToneProcessor::hasUnsavedChanges() const
{
    return getPresetKind() == PresetKind::None ? !isInit() : isPresetModified();
}

// The project remembers the preset's name and what it was, so the name and the * are right after it is opened, on a computer without the
// preset's file too. The project's own patterns and settings are saved as always. Build 1 has none of this and ignores it.
void ClockedToneProcessor::presetToState(juce::ValueTree& state) const
{
    const juce::ScopedLock sl(presetLock_);
    for (auto* id : {"presetKind", "presetName", "presetData"}) state.removeProperty(id, nullptr);
    if (presetKind_ == PresetKind::None) return;
    state.setProperty("presetKind", (int) presetKind_, nullptr);
    if (presetKind_ == PresetKind::Init) return;
    state.setProperty("presetName", presetName_, nullptr);
    state.setProperty("presetData", toXml(presetData_)->toString(juce::XmlElement::TextFormat().singleLine().withoutHeader()), nullptr);
}

void ClockedToneProcessor::presetFromState(const juce::ValueTree& state)
{
    const int kind = (int) state.getProperty("presetKind", 0);
    const auto name = state.getProperty("presetName").toString();
    PresetData d = initData();
    if (kind == (int) PresetKind::Init) setCurrentPreset(PresetKind::Init, {}, d);
    else if ((kind == (int) PresetKind::Factory || kind == (int) PresetKind::User) && name.isNotEmpty()
             && fromXml(juce::parseXML(state.getProperty("presetData").toString()).get(), d)) setCurrentPreset((PresetKind) kind, name, d);
    else setCurrentPreset(PresetKind::None, {}, d);
}
