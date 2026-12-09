#include "PresetBrowser.h"
#include "Theme.h"

PresetBrowser::PresetBrowser (PresetManager& pm) : presets (pm)
{
    search.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Buscar por nombre\xe2\x80\xa6"), Theme::navySoft);
    search.setFont (Theme::serifItalic (18.0f));
    search.setIndents (8, 4);
    search.onTextChange = [this] { refresh(); };
    addAndMakeVisible (search);

    closeButton.setButtonText ("CLOSE");
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    list.setModel (this);
    list.setRowHeight (34);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setOutlineThickness (0);
    addAndMakeVisible (list);
    list.addMouseListener (this, true);   // for the hover description
    refresh();
}

const PresetInfo& PresetBrowser::info (const Item& i) const
{
    return i.factory ? presets.getFactory().getReference (i.index) : presets.getUser().getReference (i.index);
}

void PresetBrowser::refresh()
{
    categories = section == Section::User ? presets.getUserFolders()
               : section == Section::Factory ? presets.getFactoryCategories() : juce::StringArray();
    if (! categories.contains (category)) category = {};

    items.clear();
    const auto q = search.getText().trim().toLowerCase();
    auto consider = [&] (bool factory, int idx)
    {
        const auto& p = factory ? presets.getFactory().getReference (idx) : presets.getUser().getReference (idx);
        if (section == Section::Favorites && ! presets.isFavorite (p)) return;
        if (category.isNotEmpty() && p.category != category) return;
        if (q.isNotEmpty() && ! p.name.toLowerCase().contains (q)) return;
        items.add ({ factory, idx });
    };
    if (section != Section::User)
        for (int i = 0; i < presets.getFactory().size(); ++i) consider (true, i);
    if (section != Section::Factory)
        for (int i = 0; i < presets.getUser().size(); ++i) consider (false, i);

    list.updateContent();
    list.repaint();
    resized();
    repaint();
}

void PresetBrowser::resized()
{
    search.setBounds (220, 26, 420, 32);
    closeButton.setBounds (getWidth() - 110, 26, 86, 30);
    list.setBounds (250, 80, getWidth() - 276, getHeight() - 124);

    sectionBoxes.clear();
    for (int i = 0; i < 3; ++i) sectionBoxes.add ({ 26, 80 + i * 34, 200, 28 });
    categoryBoxes.clear();
    for (int i = 0; i < categories.size(); ++i) categoryBoxes.add ({ 26, 210 + i * 26, 210, 24 });
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (Theme::cream.withAlpha (0.98f));
    g.setColour (Theme::brass);
    g.fillRect (0, 0, getWidth(), 1);

    g.setColour (Theme::navy);
    g.setFont (Theme::script (50.0f));
    g.drawText ("Presets", 26, 8, 200, 60, juce::Justification::centredLeft, false);

    const char* names[] = { "FACTORY", "USER", "FAVORITES" };
    int counts[] = { presets.getFactory().size(), presets.getUser().size(), 0 };
    for (auto& p : presets.getFactory()) if (presets.isFavorite (p)) ++counts[2];
    for (auto& p : presets.getUser()) if (presets.isFavorite (p)) ++counts[2];
    for (int i = 0; i < 3; ++i)
    {
        const bool on = (int) section == i;
        auto r = sectionBoxes[i].toFloat();
        if (on) { g.setColour (Theme::navy); g.fillRoundedRectangle (r, 4.0f); }
        g.setColour (on ? Theme::cream : Theme::navy);
        g.setFont (Theme::serifBold (12.0f, 0.2f));
        g.drawText (names[i], r.reduced (10, 0), juce::Justification::centredLeft, false);
        g.setFont (Theme::serifItalic (15.0f));
        g.drawText (juce::String (counts[i]), r.reduced (10, 0), juce::Justification::centredRight, false);
    }

    if (! categories.isEmpty())
    {
        g.setColour (Theme::navySoft);
        g.setFont (Theme::serifBold (11.0f, 0.24f));
        g.drawText (section == Section::User ? "CARPETAS" : juce::String::fromUTF8 ("CATEGOR\xc3\x8d" "AS"), 26, 188, 200, 16,
                    juce::Justification::centredLeft, false);
        for (int i = 0; i < categories.size(); ++i)
        {
            const bool on = categories[i] == category;
            g.setColour (on ? Theme::navy : Theme::navySoft);
            g.setFont (on ? Theme::serifBold (15.0f) : Theme::serif (16.0f));
            g.drawText (categories[i], categoryBoxes[i].reduced (10, 0), juce::Justification::centredLeft, true);
        }
    }

    g.setColour (Theme::rule);
    g.fillRect (238, 80, 1, getHeight() - 124);

    // footer: what the hovered preset does
    g.setColour (Theme::navySoft);
    g.setFont (Theme::serifItalic (16.0f));
    const auto footer = hoverText.isNotEmpty() ? hoverText
                      : (section == Section::User ? juce::String::fromUTF8 ("Clic derecho en un preset: renombrar o borrar.") : juce::String());
    g.drawText (footer, 250, getHeight() - 38, getWidth() - 276, 24, juce::Justification::centredLeft, true);
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    if (! juce::isPositiveAndBelow (row, items.size())) return;
    const auto& p = info (items[row]);
    const bool current = p.key() == presets.getCurrentKey();
    if (current) { g.setColour (Theme::brass.withAlpha (0.22f)); g.fillRect (0, 0, width, height); }

    // star
    juce::Path star;
    star.addStar ({ 15.0f, (float) height * 0.5f }, 5, 3.2f, 7.5f, 0.0f);
    if (presets.isFavorite (p)) { g.setColour (Theme::brass); g.fillPath (star); }
    g.setColour (juce::Colour (0xffb08a46));
    g.strokePath (star, juce::PathStrokeType (1.0f));

    g.setColour (Theme::navy);
    g.setFont (Theme::serifBold (17.0f));
    g.drawText (p.name, 34, 0, width - 200, height, juce::Justification::centredLeft, true);
    g.setColour (Theme::navySoft);
    g.setFont (Theme::serifItalic (14.0f));
    g.drawText (p.isFactory ? p.intensity + juce::String::fromUTF8 ("  \xc2\xb7  ") + p.category : p.category,
                width - 300, 0, 290, height, juce::Justification::centredRight, true);
    g.setColour (Theme::navy.withAlpha (0.1f));
    g.fillRect (0, height - 1, width, 1);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, items.size())) return;
    const auto& p = info (items[row]);

    if (e.x < 30)                                   // star
    {
        presets.toggleFavorite (p);
        if (section == Section::Favorites) refresh();
        list.repaintRow (row); repaint();
        return;
    }
    if (e.mods.isPopupMenu() && ! p.isFactory) { showUserMenu (p); return; }

    presets.load (p);
    if (onPresetLoaded) onPresetLoaded();
}

void PresetBrowser::showUserMenu (const PresetInfo& p)
{
    juce::PopupMenu m;
    m.addItem (1, "RENAME");
    m.addItem (2, "DELETE");
    const auto preset = p;   // copy: the list may change
    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (getTopLevelComponent()), [this, preset] (int r)
    {
        if (r == 1)
            askForText (this, "Rename", juce::String::fromUTF8 ("Nuevo nombre del preset"), preset.name, [this, preset] (juce::String n)
            {
                const auto err = presets.rename (preset, n);
                if (err.isNotEmpty()) juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Rename").withMessage (err).withButton ("OK"), nullptr);
                refresh();
            });
        else if (r == 2)
            confirm (this, "Delete", juce::String::fromUTF8 ("\xc2\xbf") + "Borrar \"" + preset.name + "\"? Se mueve a la papelera.", "DELETE", [this, preset]
            {
                presets.remove (preset);
                refresh();
            });
    });
}

void PresetBrowser::mouseUp (const juce::MouseEvent& e)
{
    if (e.eventComponent != this) return;
    for (int i = 0; i < sectionBoxes.size(); ++i)
        if (sectionBoxes[i].contains (e.getPosition()))
        {
            section = (Section) i; category = {};
            if (section == Section::User) presets.rescanUser();
            refresh();
            return;
        }
    for (int i = 0; i < categoryBoxes.size() && i < categories.size(); ++i)
        if (categoryBoxes[i].contains (e.getPosition()))
        {
            category = category == categories[i] ? juce::String() : categories[i];
            refresh();
            return;
        }
}

void PresetBrowser::mouseMove (const juce::MouseEvent& e)
{
    juce::String t;
    const auto pos = e.getEventRelativeTo (&list).getPosition();
    if (list.getLocalBounds().contains (pos))
    {
        const int row = list.getRowContainingPosition (pos.x, pos.y);
        if (juce::isPositiveAndBelow (row, items.size()))
        {
            const auto& p = info (items[row]);
            t = p.description.isNotEmpty() ? p.description + (p.source.isNotEmpty() ? "  (" + p.source + ")" : juce::String()) : p.name;
        }
    }
    if (t != hoverText) { hoverText = t; repaint (250, getHeight() - 40, getWidth() - 250, 30); }
}

// ---------------------------------------------------------------------------
void PresetBrowser::askForText (juce::Component* parent, const juce::String& title, const juce::String& message,
                                const juce::String& initial, std::function<void (juce::String)> done,
                                const juce::String& secondLabel, const juce::String& secondInitial,
                                std::function<void (juce::String, juce::String)> done2)
{
    auto* w = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon, parent);
    w->addTextEditor ("name", initial, "Nombre");
    if (secondLabel.isNotEmpty()) w->addTextEditor ("second", secondInitial, secondLabel);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done, done2, secondLabel] (int r)
    {
        if (r == 1)
        {
            const auto a = w->getTextEditorContents ("name");
            if (done2 != nullptr) done2 (a, secondLabel.isNotEmpty() ? w->getTextEditorContents ("second") : juce::String());
            else if (done != nullptr) done (a);
        }
    }), true);
}

void PresetBrowser::confirm (juce::Component* parent, const juce::String& title, const juce::String& message,
                             const juce::String& okText, std::function<void()> onOk)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withTitle (title).withMessage (message)
                                      .withButton (okText).withButton ("CANCEL")
                                      .withAssociatedComponent (parent),
                                  [onOk] (int r) { if (r == 1 && onOk) onOk(); });
}
