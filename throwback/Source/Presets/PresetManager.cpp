#include "PresetManager.h"
#include "DSP/Params.h"

namespace
{
    // Parameters a preset never changes (performance controls).
    bool isPerformanceParam (const juce::String& id) { return id == ParamIDs::freeze; }

    juce::var paramToVar (juce::RangedAudioParameter* p)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p)) return c->getCurrentChoiceName();
        if (auto* b = dynamic_cast<juce::AudioParameterBool*> (p))   return b->get();
        if (auto* i = dynamic_cast<juce::AudioParameterInt*> (p))    return i->get();
        if (auto* f = dynamic_cast<juce::AudioParameterFloat*> (p))  return (double) f->get();
        return {};
    }

    // Converts a stored value (any type) to the parameter's normalised value; validates.
    float varToNormalised (juce::RangedAudioParameter* p, const juce::var& v)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            int idx = v.isString() ? c->choices.indexOf (v.toString().trim().toUpperCase()) : (int) v;
            if (idx < 0) idx = c->getIndex();
            idx = juce::jlimit (0, c->choices.size() - 1, idx);
            return c->convertTo0to1 ((float) idx);
        }
        if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
            return ((bool) v || v.toString().equalsIgnoreCase ("true")) ? 1.0f : 0.0f;
        const auto& range = p->getNormalisableRange();
        const float value = juce::jlimit (range.start, range.end, (float) (double) v);
        return p->convertTo0to1 (value);
    }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, const juce::String& factoryJson)
    : apvts (state)
{
    parseFactory (factoryJson);
    rootFolder().getChildFile ("Presets").createDirectory();
    rescanUser();
    loadFavorites();
}

juce::File PresetManager::rootFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("THROWBACK");
}

juce::String PresetManager::sanitiseName (const juce::String& s)
{
    auto r = s.trim().removeCharacters ("\\/:*?\"<>|");
    return r.substring (0, 60);
}

void PresetManager::parseFactory (const juce::String& json)
{
    const auto root = juce::JSON::parse (json);
    const auto* list = root.getProperty ("presets", {}).getArray();
    if (list == nullptr) return;
    for (const auto& v : *list)
    {
        PresetInfo p;
        p.isFactory = true;
        p.name = v.getProperty ("name", {}).toString();
        p.category = v.getProperty ("category", "Factory").toString();
        p.source = v.getProperty ("source", {}).toString();
        p.intensity = v.getProperty ("intensity", {}).toString();
        p.description = v.getProperty ("description", {}).toString();
        if (auto* obj = v.getProperty ("params", {}).getDynamicObject())
            p.params = obj->getProperties();
        if (p.name.isNotEmpty()) factory.add (p);
    }
}

juce::StringArray PresetManager::getFactoryCategories() const
{
    juce::StringArray c;
    for (auto& p : factory) c.addIfNotAlreadyThere (p.category);
    return c;
}

juce::StringArray PresetManager::getUserFolders() const
{
    juce::StringArray c;
    for (auto& f : rootFolder().getChildFile ("Presets").findChildFiles (juce::File::findDirectories, false))
        c.add (f.getFileName());
    for (auto& p : user) c.addIfNotAlreadyThere (p.category);
    c.sortNatural();
    return c;
}

bool PresetManager::readUserFile (const juce::File& f, const juce::String& folder, PresetInfo& out)
{
    const auto json = juce::JSON::parse (f.loadFileAsString());
    if (! json.isObject() || json.getProperty ("format", {}).toString() != "throwback-preset")
        return false;                                       // corrupt or foreign file: skip it
    out.isFactory = false;
    out.file = f;
    out.name = json.getProperty ("name", f.getFileNameWithoutExtension()).toString();
    out.category = folder;
    out.description = json.getProperty ("description", {}).toString();
    if (auto* obj = json.getProperty ("params", {}).getDynamicObject())
        out.params = obj->getProperties();
    return true;
}

void PresetManager::rescanUser()
{
    user.clear();
    const auto base = rootFolder().getChildFile ("Presets");
    for (auto& f : base.findChildFiles (juce::File::findFiles, true, "*.tbpreset"))
    {
        PresetInfo p;
        const auto folder = f.getParentDirectory() == base ? juce::String ("User") : f.getParentDirectory().getFileName();
        if (readUserFile (f, folder, p)) user.add (p);
    }
    std::sort (user.begin(), user.end(), [] (const PresetInfo& a, const PresetInfo& b)
               { return a.category == b.category ? a.name.compareNatural (b.name) < 0 : a.category.compareNatural (b.category) < 0; });
}

void PresetManager::applyParams (juce::AudioProcessorValueTreeState& state, const juce::NamedValueSet& params)
{
    for (const auto& id : allParamIDs())
    {
        if (isPerformanceParam (id)) continue;
        auto* p = state.getParameter (id);
        if (p == nullptr) continue;
        const auto* v = params.getVarPointer (juce::Identifier (id));
        const float norm = v != nullptr ? varToNormalised (p, *v) : p->getDefaultValue();
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
    }
}

juce::NamedValueSet PresetManager::captureParams (juce::AudioProcessorValueTreeState& state)
{
    juce::NamedValueSet s;
    for (const auto& id : allParamIDs())
        if (! isPerformanceParam (id))
            if (auto* p = state.getParameter (id))
                s.set (juce::Identifier (id), paramToVar (p));
    return s;
}

bool PresetManager::load (const PresetInfo& preset)
{
    applyParams (apvts, preset.params);
    currentName = preset.name;
    currentKey = preset.key();
    loadedParams = captureParams (apvts);
    return true;
}

bool PresetManager::loadByKey (const juce::String& key)
{
    for (auto* list : { &factory, &user })
        for (auto& p : *list)
            if (p.key() == key) return load (p);
    return false;
}

bool PresetManager::isModified() const
{
    if (currentKey.isEmpty()) return false;
    const auto now = captureParams (apvts);
    for (const auto& nv : now)
    {
        const auto* old = loadedParams.getVarPointer (nv.name);
        if (old == nullptr) return true;
        if (nv.value.isDouble() || old->isDouble())
        {
            if (std::abs ((double) nv.value - (double) *old) > 1.0e-4) return true;
        }
        else if (nv.value.toString() != old->toString()) return true;
    }
    return false;
}

void PresetManager::loadNext (int direction)
{
    juce::Array<PresetInfo> all (factory);
    all.addArray (user);
    if (all.isEmpty()) return;
    int idx = -1;
    for (int i = 0; i < all.size(); ++i) if (all[i].key() == currentKey) { idx = i; break; }
    idx = (idx + direction + all.size()) % all.size();
    load (all.getReference (idx));
}

bool PresetManager::userPresetExists (const juce::String& name, const juce::String& folder) const
{
    return rootFolder().getChildFile ("Presets").getChildFile (sanitiseName (folder.isEmpty() ? "User" : folder))
                       .getChildFile (sanitiseName (name) + ".tbpreset").existsAsFile();
}

juce::String PresetManager::saveAs (const juce::String& rawName, const juce::String& rawFolder, bool overwrite)
{
    const auto name = sanitiseName (rawName);
    const auto folder = sanitiseName (rawFolder.isEmpty() ? juce::String ("User") : rawFolder);
    if (name.isEmpty()) return "Escribe un nombre";

    const auto dir = rootFolder().getChildFile ("Presets").getChildFile (folder);
    if (! dir.createDirectory()) return "No se pudo crear la carpeta";
    const auto file = dir.getChildFile (name + ".tbpreset");
    if (file.existsAsFile() && ! overwrite) return "Ya existe";

    auto* obj = new juce::DynamicObject();
    obj->setProperty ("format", "throwback-preset");
    obj->setProperty ("version", formatVersion);
    obj->setProperty ("name", name);
    auto* params = new juce::DynamicObject();
    for (const auto& nv : captureParams (apvts)) params->setProperty (nv.name, nv.value);
    obj->setProperty ("params", juce::var (params));

    // write to a temp file first, so a crash never leaves a half-written preset
    const auto tmp = file.getSiblingFile (file.getFileName() + ".tmp");
    if (! tmp.replaceWithText (juce::JSON::toString (juce::var (obj)))) return "No se pudo guardar";
    if (! tmp.moveFileTo (file)) { tmp.deleteFile(); return "No se pudo guardar"; }

    rescanUser();
    currentName = name;
    currentKey = "user:" + folder + "/" + name;
    loadedParams = captureParams (apvts);
    return {};
}

juce::String PresetManager::saveCurrent()
{
    if (currentIsFactory() || currentKey.isEmpty()) return "Los presets de fábrica no se pueden sobrescribir";
    const auto rest = currentKey.fromFirstOccurrenceOf (":", false, false);
    return saveAs (rest.fromLastOccurrenceOf ("/", false, false), rest.upToLastOccurrenceOf ("/", false, false), true);
}

juce::String PresetManager::rename (const PresetInfo& preset, const juce::String& rawName)
{
    if (preset.isFactory) return "Los presets de fábrica no se pueden renombrar";
    const auto name = sanitiseName (rawName);
    if (name.isEmpty()) return "Escribe un nombre";
    const auto target = preset.file.getSiblingFile (name + ".tbpreset");
    if (target.existsAsFile()) return "Ya existe";

    auto json = juce::JSON::parse (preset.file.loadFileAsString());
    if (auto* o = json.getDynamicObject()) o->setProperty ("name", name);
    if (! target.replaceWithText (juce::JSON::toString (json))) return "No se pudo renombrar";
    preset.file.deleteFile();

    const bool wasCurrent = currentKey == preset.key();
    favorites.removeString (preset.key());
    rescanUser();
    if (wasCurrent) { currentName = name; currentKey = "user:" + preset.category + "/" + name; }
    saveFavorites();
    return {};
}

juce::String PresetManager::remove (const PresetInfo& preset)
{
    if (preset.isFactory) return "Los presets de fábrica no se pueden borrar";
    if (! preset.file.moveToTrash() && ! preset.file.deleteFile()) return "No se pudo borrar";
    favorites.removeString (preset.key());
    saveFavorites();
    if (currentKey == preset.key()) currentKey = {};
    rescanUser();
    return {};
}

void PresetManager::toggleFavorite (const PresetInfo& p)
{
    if (favorites.contains (p.key())) favorites.removeString (p.key());
    else favorites.add (p.key());
    saveFavorites();
}

void PresetManager::loadFavorites()
{
    const auto json = juce::JSON::parse (rootFolder().getChildFile ("favorites.json").loadFileAsString());
    if (auto* arr = json.getProperty ("favorites", {}).getArray())
        for (auto& v : *arr) favorites.addIfNotAlreadyThere (v.toString());
}

void PresetManager::saveFavorites() const
{
    auto* obj = new juce::DynamicObject();
    juce::Array<juce::var> arr;
    for (auto& f : favorites) arr.add (f);
    obj->setProperty ("version", formatVersion);
    obj->setProperty ("favorites", arr);
    rootFolder().createDirectory();
    rootFolder().getChildFile ("favorites.json").replaceWithText (juce::JSON::toString (juce::var (obj)));
}

void PresetManager::writeState (juce::ValueTree& tree) const
{
    tree.setProperty ("presetName", currentName, nullptr);
    tree.setProperty ("presetKey", currentKey, nullptr);
}

void PresetManager::readState (const juce::ValueTree& tree)
{
    currentName = tree.getProperty ("presetName", "Init").toString();
    currentKey = tree.getProperty ("presetKey", {}).toString();
    // the parameter values come from the project itself, so whatever was
    // loaded counts as the reference for "modified"
    loadedParams = captureParams (apvts);
}
