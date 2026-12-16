#include "PresetManager.h"
#include "PluginProcessor.h"

namespace tessera
{

juce::StringArray presetCategories()
{
    return { "Init", "Bass", "Lead", "Pad", "Pluck", "Keys", "Arp", "Sequence", "FX", "Atmosphere", "Chord", "Drum", "Vocal" };
}

//==============================================================================
PresetBuilder::PresetBuilder()
{
    for (const auto& s : paramSpecs()) values[(size_t) idx (s.pid)] = s.defaultValue;
    tables = { "Analog Saw", "Basic Shapes", "Harmonic Sweep" };
    for (int i = 0; i < kNumLfos; ++i) shapes[(size_t) i] = i == 1 ? LfoShape::triangle() : LfoShape::sine();
    order = FxRack::defaultOrder();
    for (int i = 0; i < kNumMacros; ++i) macroNames[(size_t) i] = "Macro " + juce::String (i + 1);
}

PresetBuilder& PresetBuilder::set (PID p, float v)
{
    const auto& s = spec (p);
    const float mx = s.kind == ParamKind::Choice ? (float) (s.choices->size() - 1) : s.maxValue;
    values[(size_t) idx (p)] = juce::jlimit (s.kind == ParamKind::Choice ? 0.0f : s.minValue, mx, v);
    return *this;
}

PresetBuilder& PresetBuilder::wavetable (int osc, const juce::String& name)
{
    jassert (FactoryTables::indexOf (name) >= 0);   // unknown factory table name
    tables[(size_t) juce::jlimit (0, kNumOscs - 1, osc)] = name;
    return *this;
}

PresetBuilder& PresetBuilder::route (ModSource src, PID dest, float amount, bool bipolar, ModSource aux, float curve)
{
    jassert (isModulatable (dest));
    ModSlot s;
    s.source = src; s.dest = idx (dest); s.amount = juce::jlimit (-1.0f, 1.0f, amount); s.bipolar = bipolar; s.aux = aux; s.curve = curve;
    slots.push_back (s);
    return *this;
}

PresetBuilder& PresetBuilder::lfoShape (int lfo, const LfoShape& shape)
{
    shapes[(size_t) juce::jlimit (0, kNumLfos - 1, lfo)] = shape;
    return *this;
}

PresetBuilder& PresetBuilder::fxOrder (std::initializer_list<FxType> first)
{
    FxRack::Order o {};
    int n = 0;
    for (auto t : first) o[(size_t) n++] = (int) t;
    for (int t : FxRack::defaultOrder())
    {
        bool used = false;
        for (int i = 0; i < n; ++i) used |= o[(size_t) i] == t;
        if (! used) o[(size_t) n++] = t;
    }
    order = o;
    return *this;
}

PresetBuilder& PresetBuilder::macroName (int m, const juce::String& n) { macroNames[(size_t) juce::jlimit (0, kNumMacros - 1, m)] = n; return *this; }
PresetBuilder& PresetBuilder::description (const juce::String& t) { desc = t; return *this; }

juce::ValueTree PresetBuilder::build (const juce::String& name, const juce::String& category, const juce::String& author) const
{
    juce::ValueTree root ("TesseraState");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("presetName", name, nullptr);
    root.setProperty ("category", category, nullptr);
    root.setProperty ("author", author, nullptr);
    root.setProperty ("description", desc, nullptr);

    juce::ValueTree p ("PARAMS");
    for (const auto& s : paramSpecs())
    {
        juce::ValueTree c ("PARAM");
        c.setProperty ("id", s.id, nullptr);
        c.setProperty ("value", values[(size_t) idx (s.pid)], nullptr);
        p.appendChild (c, nullptr);
    }
    root.appendChild (p, nullptr);

    ModMatrix m;
    for (size_t i = 0; i < slots.size() && i < (size_t) kNumModSlots; ++i) m.setSlot ((int) i, slots[i]);
    root.appendChild (m.toValueTree(), nullptr);

    juce::ValueTree lfos ("LfoShapes");
    for (int i = 0; i < kNumLfos; ++i)
    {
        auto c = shapes[(size_t) i].toValueTree();
        c.setProperty ("index", i, nullptr);
        lfos.appendChild (c, nullptr);
    }
    root.appendChild (lfos, nullptr);

    juce::ValueTree fx ("FxRack");
    juce::StringArray ord;
    for (int t : order) ord.add (juce::String (t));
    fx.setProperty ("order", ord.joinIntoString (","), nullptr);
    root.appendChild (fx, nullptr);

    juce::ValueTree wt ("Wavetables");
    for (int o = 0; o < kNumOscs; ++o)
    {
        juce::ValueTree t ("Wavetable");
        t.setProperty ("osc", o, nullptr);
        t.setProperty ("name", tables[(size_t) o], nullptr);
        t.setProperty ("factory", tables[(size_t) o], nullptr);
        wt.appendChild (t, nullptr);
    }
    root.appendChild (wt, nullptr);

    juce::ValueTree macros ("Macros");
    for (int i = 0; i < kNumMacros; ++i) macros.setProperty ("m" + juce::String (i + 1), macroNames[(size_t) i], nullptr);
    root.appendChild (macros, nullptr);
    return root;
}

//==============================================================================
PresetManager::PresetManager (TesseraProcessor& p) : processor (p)
{
    loadFavourites();
    rescan();
}

juce::File PresetManager::getUserPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tessera").getChildFile ("Presets");
}

juce::File PresetManager::getUserWavetableFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tessera").getChildFile ("Wavetables");
}

void PresetManager::rescan()
{
    presets.clear();
    const auto& factory = getFactoryPresets();
    for (int i = 0; i < (int) factory.size(); ++i)
    {
        Info info;
        info.name = factory[(size_t) i].name;
        info.category = factory[(size_t) i].category;
        info.author = "Tessera";
        info.isFactory = true;
        info.factoryIndex = i;
        presets.push_back (info);
    }

    const auto folder = getUserPresetFolder();
    if (folder.isDirectory())
    {
        for (const auto& f : folder.findChildFiles (juce::File::findFiles, true, "*" + getPresetExtension()))
        {
            Info info;
            info.file = f;
            info.name = f.getFileNameWithoutExtension();
            info.category = f.getParentDirectory() == folder ? juce::String ("User") : f.getParentDirectory().getFileName();
            info.author = "User";
            presets.push_back (info);
        }
    }

    for (auto& i : presets) i.favourite = favourites.contains (i.key());

    // keep the current index pointing at the current preset
    currentIndex = -1;
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].name == currentName && presets[(size_t) i].category == currentCategory) { currentIndex = i; break; }
    notify();
}

bool PresetManager::load (const Info& info)
{
    juce::ValueTree state;
    if (info.isFactory)
    {
        const auto& f = getFactoryPresets();
        if (info.factoryIndex < 0 || info.factoryIndex >= (int) f.size()) return false;
        PresetBuilder b;
        f[(size_t) info.factoryIndex].build (b);
        state = b.build (f[(size_t) info.factoryIndex].name, f[(size_t) info.factoryIndex].category, "Tessera");
    }
    else
    {
        auto xml = juce::XmlDocument::parse (info.file);
        if (xml == nullptr) return false;
        state = juce::ValueTree::fromXml (*xml);
        if (! state.hasType ("TesseraState")) return false;
        state.setProperty ("presetName", info.name, nullptr);
        if (! state.hasProperty ("category") || state["category"].toString().isEmpty()) state.setProperty ("category", info.category, nullptr);
    }

    processor.setStateTree (state);
    processor.getUndoManager().clearUndoHistory();
    currentName = info.name;
    currentCategory = state["category"].toString().isNotEmpty() ? state["category"].toString() : info.category;
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].key() == info.key()) currentIndex = i;
    abStates = {};
    notify();
    return true;
}

bool PresetManager::loadByIndex (int index)
{
    if (index < 0 || index >= (int) presets.size()) return false;
    return load (presets[(size_t) index]);
}

void PresetManager::loadInit()
{
    processor.setStateTree (TesseraProcessor::createInitState());
    currentIndex = -1;
    currentName = "Init"; currentCategory = "Init"; currentAuthor = {}; currentDescription = {};
    notify();
}

bool PresetManager::save (const juce::String& name, const juce::String& category, const juce::String& author, const juce::String& description)
{
    const auto safeName = juce::File::createLegalFileName (name.trim());
    if (safeName.isEmpty()) return false;
    currentName = name.trim(); currentCategory = category; currentAuthor = author; currentDescription = description;
    auto state = processor.getStateTree();
    state.setProperty ("presetName", currentName, nullptr);
    const auto folder = getUserPresetFolder().getChildFile (juce::File::createLegalFileName (category.isEmpty() ? juce::String ("User") : category));
    folder.createDirectory();
    const auto file = folder.getChildFile (safeName + getPresetExtension());
    auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (file)) return false;
    rescan();
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].file == file) currentIndex = i;
    notify();
    return true;
}

bool PresetManager::deleteUserPreset (const Info& info)
{
    if (info.isFactory || ! info.file.existsAsFile()) return false;
    const bool ok = info.file.moveToTrash() || info.file.deleteFile();
    rescan();
    return ok;
}

bool PresetManager::importPresetFile (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("TesseraState")) return false;
    const auto state = juce::ValueTree::fromXml (*xml);
    const juce::String cat = state["category"].toString().isNotEmpty() ? state["category"].toString() : juce::String ("User");
    const auto folder = getUserPresetFolder().getChildFile (juce::File::createLegalFileName (cat));
    folder.createDirectory();
    const auto dest = folder.getChildFile (file.getFileName());
    if (! file.copyFileTo (dest)) return false;
    rescan();
    for (auto& p : presets)
        if (p.file == dest) return load (p);
    return false;
}

void PresetManager::next()
{
    if (presets.empty()) return;
    loadByIndex ((currentIndex + 1) % (int) presets.size());
}

void PresetManager::previous()
{
    if (presets.empty()) return;
    loadByIndex (currentIndex <= 0 ? (int) presets.size() - 1 : currentIndex - 1);
}

void PresetManager::setCurrentNameFromState (const juce::ValueTree& state)
{
    currentName = state.getProperty ("presetName", "Init").toString();
    currentCategory = state.getProperty ("category", "").toString();
    currentAuthor = state.getProperty ("author", "").toString();
    currentDescription = state.getProperty ("description", "").toString();
    currentIndex = -1;
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].name == currentName) { currentIndex = i; break; }
    notify();
}

void PresetManager::loadFavourites()
{
    const auto f = getUserPresetFolder().getParentDirectory().getChildFile ("favourites.txt");
    favourites.clear();
    if (f.existsAsFile()) favourites.addLines (f.loadFileAsString());
    favourites.removeEmptyStrings();
}

void PresetManager::saveFavourites()
{
    const auto f = getUserPresetFolder().getParentDirectory().getChildFile ("favourites.txt");
    f.getParentDirectory().createDirectory();
    f.replaceWithText (favourites.joinIntoString ("\n"));
}

void PresetManager::toggleFavourite (const Info& info)
{
    if (favourites.contains (info.key())) favourites.removeString (info.key());
    else favourites.add (info.key());
    saveFavourites();
    for (auto& p : presets) p.favourite = favourites.contains (p.key());
    notify();
}

bool PresetManager::isFavourite (const Info& info) const { return favourites.contains (info.key()); }

void PresetManager::storeAB (int slot) { abStates[(size_t) juce::jlimit (0, 1, slot)] = processor.getStateTree(); }

void PresetManager::recallAB (int slot)
{
    const auto& s = abStates[(size_t) juce::jlimit (0, 1, slot)];
    if (s.isValid()) processor.setStateTree (s);
    activeAB = slot;
    notify();
}

void PresetManager::switchAB()
{
    storeAB (activeAB);
    const int other = 1 - activeAB;
    if (! abStates[(size_t) other].isValid()) abStates[(size_t) other] = abStates[(size_t) activeAB];
    recallAB (other);
}

} // namespace tessera
