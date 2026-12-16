#include "TopBar.h"

namespace gv::ui
{
void PresetNameButton::paintButton (juce::Graphics& g, bool hi, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xff0a0f24).brighter (down ? 0.15f : hi ? 0.06f : 0.0f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (hi ? col::cyan.withAlpha (0.7f) : col::cardEdge);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    g.setFont (font (15.0f, true));
    g.setColour (col::text);
    auto label = name + (dirty ? " *" : "");
    g.drawText (label, r.reduced (14.0f, 0.0f).withTrimmedRight (16.0f), juce::Justification::centred, true);
    juce::Path arrow;
    const float ax = r.getRight() - 14.0f, ay = r.getCentreY();
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (col::cyan);
    g.fillPath (arrow);
}

TopBar::TopBar (GhostVoiceProcessor& p) : proc (p)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &prevButton, &nextButton, &nameButton, &slotA, &slotB,
                                                                       &storeButton, &undoButton, &redoButton, &helpButton })
        addAndMakeVisible (c);

    nameButton.setTooltip ("Click to browse presets, save your own, or open the preset folder.");
    nameButton.onClick = [this] { showPresetMenu(); };
    prevButton.onClick = [this] { proc.presets.loadPrevious(); refresh(); };
    nextButton.onClick = [this] { proc.presets.loadNext(); refresh(); };

    slotA.setTooltip ("A/B compare. Click to recall sound A (stores the current sound if A is empty). Press and hold to store the current sound into A.");
    slotB.setTooltip ("A/B compare. Click to recall sound B (stores the current sound if B is empty). Press and hold to store the current sound into B. Also used as the endpoints of Morph.");
    slotA.onRecall = [this] { recallSlot (0); };
    slotB.onRecall = [this] { recallSlot (1); };
    slotA.onStore  = [this] { storeSlot (0); };
    slotB.onStore  = [this] { storeSlot (1); };
    storeButton.setTooltip ("Store the current sound into the active A/B slot.");
    storeButton.onClick = [this] { storeSlot (proc.getActiveSlot()); };

    undoButton.onClick = [this] { proc.undoManager.undo(); };
    redoButton.onClick = [this] { proc.undoManager.redo(); };
    helpButton.setClickingTogglesState (true);
    helpButton.onClick = [this] { if (onHelpToggled) onHelpToggled (helpButton.getToggleState()); };
    refresh();
}

TopBar::~TopBar()
{
    if (alert != nullptr) alert->exitModalState (0);
}

void TopBar::recallSlot (int slot)
{
    if (proc.hasSnapshot (slot)) proc.recallSnapshot (slot);
    else proc.storeSnapshot (slot);
    proc.setActiveSlot (slot);
    refresh();
}
void TopBar::storeSlot (int slot)
{
    proc.storeSnapshot (slot);
    proc.setActiveSlot (slot);
    refresh();
}

void TopBar::refresh()
{
    const auto name = proc.presets.getCurrentPresetName();
    const bool dirty = proc.presets.isCurrentPresetDirty();
    if (name != nameButton.name || dirty != nameButton.dirty)
    {
        nameButton.name = name; nameButton.dirty = dirty; nameButton.repaint();
    }
    const int active = proc.getActiveSlot();
    slotA.active = active == 0; slotB.active = active == 1;
    slotA.stored = proc.hasSnapshot (0); slotB.stored = proc.hasSnapshot (1);
    slotA.repaint(); slotB.repaint();
    undoButton.setEnabled (proc.undoManager.canUndo());
    redoButton.setEnabled (proc.undoManager.canRedo());
    lastSlot = active;
}

void TopBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawLogo (g, juce::Rectangle<float> (18.0f, 8.0f, 34.0f, 38.0f));
    g.setColour (col::text);
    g.setFont (font (21.0f, true));
    g.drawText ("GHOST VOICE", 62, 6, 170, 28, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (font (11.0f));
    g.drawText (juce::String ("vocal shifter  v") + JucePlugin_VersionString, 63, 30, 170, 16, juce::Justification::centredLeft);
    g.setColour (col::cardEdge.withAlpha (0.6f));
    g.drawLine (16.0f, r.getBottom() - 0.5f, r.getRight() - 16.0f, r.getBottom() - 0.5f, 1.0f);
}

void TopBar::resized()
{
    const int y = 11, h = 34;
    prevButton.setBounds (250, y, 34, h);
    nameButton.setBounds (290, y, 280, h);
    nextButton.setBounds (576, y, 34, h);
    slotA.setBounds (640, y, 38, h);
    slotB.setBounds (682, y, 38, h);
    storeButton.setBounds (724, y, 52, h);
    helpButton.setBounds (getWidth() - 16 - 34, y, 34, h);
    undoButton.setBounds (getWidth() - 16 - 34 - 8 - 34 - 8 - 34 , y, 34, h);
    redoButton.setBounds (getWidth() - 16 - 34 - 8 - 34, y, 34, h);
}

void TopBar::showPresetMenu()
{
    auto& pm = proc.presets;
    juce::PopupMenu menu;
    const auto current = pm.getCurrentPresetName();
    auto users = pm.getUserPresets();
    for (auto& cat : pm.getCategories())
    {
        juce::PopupMenu sub;
        if (cat == "User")
        {
            for (int i = 0; i < users.size(); ++i)
                sub.addItem (2000 + i, users[i].getFileNameWithoutExtension(), true, users[i].getFileNameWithoutExtension() == current);
            if (users.isEmpty()) sub.addItem (-1, "(no user presets yet)", false, false);
        }
        else
        {
            for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
                if (pm.getFactoryCategory (i) == cat)
                    sub.addItem (1000 + i, pm.getFactoryName (i), true, pm.getFactoryName (i) == current);
        }
        menu.addSubMenu (cat, sub);
    }
    menu.addSeparator();
    menu.addItem (1, "Save As...");
    juce::PopupMenu del;
    for (int i = 0; i < users.size(); ++i) del.addItem (3000 + i, users[i].getFileNameWithoutExtension());
    menu.addSubMenu ("Delete", del, ! users.isEmpty());
    menu.addItem (2, "Open Preset Folder");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton).withMinimumWidth (nameButton.getWidth()),
                        [this, safe = juce::Component::SafePointer<TopBar> (this), users] (int id)
    {
        if (safe == nullptr || id == 0) return;
        if (id >= 3000) { confirmDelete (users[id - 3000]); return; }
        if (id >= 2000) proc.presets.loadUserPreset (users[id - 2000]);
        else if (id >= 1000) proc.presets.loadFactoryPreset (id - 1000);
        else if (id == 1) promptSave();
        else if (id == 2)
        {
            auto f = PresetManager::getUserPresetFolder();
            f.createDirectory();
            f.revealToUser();
        }
        refresh();
    });
}

void TopBar::promptSave()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name for your preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentPresetName().upToFirstOccurrenceOf (" *", false, false), {});
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    alert = w;
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<TopBar> (this), w] (int result)
    {
        if (safe == nullptr || result != 1) return;
        auto name = w->getTextEditorContents ("name").trim();
        if (name.isEmpty()) return;
        if (! proc.presets.saveUserPreset (name))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Ghost Voice",
                                                    "The preset could not be saved. Check that the preset folder is writable.");
        refresh();
    }), true);
}

void TopBar::confirmDelete (juce::File f)
{
    auto opts = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                    .withTitle ("Delete preset")
                    .withMessage ("Delete the preset \"" + f.getFileNameWithoutExtension() + "\"?")
                    .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this);
    juce::AlertWindow::showAsync (opts, [this, safe = juce::Component::SafePointer<TopBar> (this), f] (int r)
    {
        if (safe != nullptr && r == 1) { proc.presets.deleteUserPreset (f); refresh(); }
    });
}
} // namespace gv::ui
