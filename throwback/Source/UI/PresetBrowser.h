#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Presets/PresetManager.h"

// Library overlay: Factory / User / Favourites, categories, search,
// favourites (star), rename and delete for user presets.
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (PresetManager&);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    std::function<void()> onClose;
    std::function<void()> onPresetLoaded;

    // Shared dialogs (also used by the SAVE button)
    static void askForText (juce::Component* parent, const juce::String& title, const juce::String& message,
                            const juce::String& initial, std::function<void (juce::String)> done,
                            const juce::String& secondLabel = {}, const juce::String& secondInitial = {},
                            std::function<void (juce::String, juce::String)> done2 = nullptr);
    static void confirm (juce::Component* parent, const juce::String& title, const juce::String& message,
                         const juce::String& okText, std::function<void()> onOk);

private:
    enum class Section { Factory, User, Favorites };
    struct Item { bool factory; int index; };

    int getNumRows() override { return items.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    const PresetInfo& info (const Item& i) const;
    void showUserMenu (const PresetInfo& p);

    PresetManager& presets;
    Section section = Section::Factory;
    juce::String category;          // empty = all
    juce::Array<Item> items;
    juce::StringArray categories;
    juce::Array<juce::Rectangle<int>> sectionBoxes, categoryBoxes;
    juce::TextEditor search;
    juce::TextButton closeButton;
    juce::ListBox list;
    juce::String hoverText;
};
