#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// ---------------------------------------------------------------------------
// Factory + user presets.
//
//  * Factory presets come from an embedded JSON (read-only).
//  * User presets are JSON files in Documents/THROWBACK/Presets/<folder>/.
//  * Favourites live in Documents/THROWBACK/favorites.json.
//  * Every file carries a format name and a version; unknown parameters are
//    ignored and missing ones fall back to the default, so old presets keep
//    loading when new parameters are added.
//  * Applying a preset is message-thread only; the audio thread just sees
//    the parameter values change (the engine smooths gains).
// ---------------------------------------------------------------------------
struct PresetInfo
{
    juce::String name, category, source, intensity, description;
    bool isFactory = true;
    juce::File file;                 // user presets only
    juce::NamedValueSet params;      // id -> value (real units, choices as text)

    juce::String key() const { return (isFactory ? "factory:" : "user:") + category + "/" + name; }
};

class PresetManager
{
public:
    static constexpr int formatVersion = 1;

    PresetManager (juce::AudioProcessorValueTreeState& state, const juce::String& factoryJson);

    // --- library ---
    const juce::Array<PresetInfo>& getFactory() const { return factory; }
    const juce::Array<PresetInfo>& getUser() const   { return user; }
    juce::StringArray getFactoryCategories() const;
    juce::StringArray getUserFolders() const;
    void rescanUser();

    // --- current preset ---
    bool load (const PresetInfo& preset);
    bool loadByKey (const juce::String& key);
    const juce::String& getCurrentName() const { return currentName; }
    const juce::String& getCurrentKey() const  { return currentKey; }
    bool currentIsFactory() const { return currentKey.startsWith ("factory:"); }
    bool isModified() const;
    void loadNext (int direction);

    // --- user preset operations (all return an error text, empty = ok) ---
    juce::String saveAs (const juce::String& name, const juce::String& folder, bool overwrite);
    juce::String saveCurrent();                      // overwrite the current user preset
    juce::String rename (const PresetInfo& preset, const juce::String& newName);
    juce::String remove (const PresetInfo& preset);
    bool userPresetExists (const juce::String& name, const juce::String& folder) const;

    // --- favourites ---
    bool isFavorite (const PresetInfo& p) const { return favorites.contains (p.key()); }
    void toggleFavorite (const PresetInfo& p);

    // --- plugin state ---
    void writeState (juce::ValueTree& tree) const;
    void readState (const juce::ValueTree& tree);

    static juce::File rootFolder();
    static juce::String sanitiseName (const juce::String& s);

    // Applies parameter values from a preset (defaults for anything missing).
    static void applyParams (juce::AudioProcessorValueTreeState& state, const juce::NamedValueSet& params);
    static juce::NamedValueSet captureParams (juce::AudioProcessorValueTreeState& state);

private:
    void parseFactory (const juce::String& json);
    static bool readUserFile (const juce::File& f, const juce::String& folder, PresetInfo& out);
    void loadFavorites();
    void saveFavorites() const;

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<PresetInfo> factory, user;
    juce::StringArray favorites;
    juce::String currentName { "Init" }, currentKey;
    juce::NamedValueSet loadedParams;            // to detect "modified"
};
