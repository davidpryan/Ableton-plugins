#include "Dialogs.h"

namespace tessera::ui
{

//==============================================================================
void ModalHost::show (std::unique_ptr<juce::Component> c)
{
    card = std::move (c);
    addAndMakeVisible (*card);
    setVisible (true);
    toFront (true);
    resized();
    grabKeyboardFocus();
}

void ModalHost::close()
{
    juce::Component::SafePointer<ModalHost> self (this);
    juce::MessageManager::callAsync ([self]
    {
        if (self == nullptr) return;
        self->card.reset();
        self->setVisible (false);
    });
}

//==============================================================================
FormulaDialog::FormulaDialog (UiContext& c, int o) : ctx (c), osc (o)
{
    setSize (620, 352);
    exampleFormulas = {
        "Morph sine to saw|sin(2*pi*x) * (1-y) + saw(x) * y",
        "FM sweep|sin(2*pi*x + y*8*sin(2*pi*x))",
        "Additive: odd harmonics|sin(2*pi*x) + y*sin(6*pi*x)/3 + y*y*sin(10*pi*x)/5 + y*y*y*sin(14*pi*x)/7",
        "Pulse width sweep|pulse(x, 0.05 + 0.9*y)",
        "Soft saturation sweep|tanh((1 + y*10) * sin(2*pi*x))",
        "Hollow square|sqr(x) * (1-y) + tri(x) * y",
        "Sync-like ramp|saw(mod(x * (1 + y*7), 1))",
        "Fold|sin(2*pi*x * (1 + y*3)) * (0.4 + 0.6*cos(pi*y))" };
    for (int i = 0; i < exampleFormulas.size(); ++i) presets.addItem (exampleFormulas[i].upToFirstOccurrenceOf ("|", false, false), i + 1);
    presets.setTextWhenNothingSelected ("Choose an example...");
    presets.onChange = [this]
    {
        const int i = presets.getSelectedId() - 1;
        if (i >= 0) { formula.setText (exampleFormulas[i].fromFirstOccurrenceOf ("|", false, false)); apply(); }
    };
    for (int n : { 4, 8, 16, 32, 64, 128, 256 }) frames.addItem (juce::String (n), n);
    frames.setSelectedId (32, juce::dontSendNotification);
    formula.setMultiLine (true, true);
    formula.setReturnKeyStartsNewLine (false);
    formula.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain));
    formula.setText ("sin(2*pi*x) * (1-y) + saw(x) * y", juce::dontSendNotification);
    formula.onReturnKey = [this] { apply(); };
    applyBtn.onClick = [this] { apply(); };
    closeBtn.onClick = [this] { if (ctx.closeModal) ctx.closeModal(); };
    applyBtn.setColour (juce::TextButton::buttonColourId, col::accentDim);
    for (auto* child : std::initializer_list<juce::Component*> { &formula, &presets, &frames, &applyBtn, &closeBtn, &title, &help, &error, &framesCap, &presetCap })
        addAndMakeVisible (child);
    formula.setTooltip ("Type an expression of x (phase) and y (frame position). Press Enter or Apply to build the table.");
}

void FormulaDialog::paint (juce::Graphics& g)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.setColour (col::accent.withAlpha (0.6f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.2f);
}

void FormulaDialog::resized()
{
    auto r = getLocalBounds().reduced (18, 14);
    title.setBounds (r.removeFromTop (26));
    r.removeFromTop (6);
    formula.setBounds (r.removeFromTop (84));
    r.removeFromTop (6);
    help.setBounds (r.removeFromTop (48));
    r.removeFromTop (8);
    auto row = r.removeFromTop (26);
    presetCap.setBounds (row.removeFromLeft (64));
    presets.setBounds (row.removeFromLeft (250));
    row.removeFromLeft (20);
    framesCap.setBounds (row.removeFromLeft (52));
    frames.setBounds (row.removeFromLeft (80));
    r.removeFromTop (10);
    error.setBounds (r.removeFromTop (40));
    auto btn = r.removeFromBottom (30);
    closeBtn.setBounds (btn.removeFromRight (90));
    btn.removeFromRight (8);
    applyBtn.setBounds (btn.removeFromRight (110));
}

void FormulaDialog::apply()
{
    juce::String err;
    if (ctx.proc.setWavetableFromFormula (osc, formula.getText(), frames.getSelectedId(), err))
    {
        error.setColour (col::accent);
        error.setText ("Wavetable built. Close this window when you are happy with it.");
    }
    else
    {
        error.setColour (col::bad);
        error.setText (err.isEmpty() ? juce::String ("The formula could not be evaluated.") : err);
    }
}

//==============================================================================
PresetBrowser::SaveForm::SaveForm()
{
    setSize (480, 372);
    name.setTextToShowWhenEmpty ("Preset name", col::textFaint);
    author.setTextToShowWhenEmpty ("Your name", col::textFaint);
    description.setMultiLine (true, true);
    description.setReturnKeyStartsNewLine (true);
    description.setTextToShowWhenEmpty ("What does it sound like? (optional)", col::textFaint);
    for (auto& c : presetCategories()) category.addItem (c, category.getNumItems() + 1);
    category.setSelectedId (1, juce::dontSendNotification);
    save.setColour (juce::TextButton::buttonColourId, col::accentDim);
    for (auto* child : std::initializer_list<juce::Component*> { &name, &author, &description, &category, &save, &cancel, &lName, &lCat, &lAuthor, &lDesc, &err })
        addAndMakeVisible (child);
}

void PresetBrowser::SaveForm::paint (juce::Graphics& g)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.setColour (col::accent.withAlpha (0.6f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.2f);
    g.setColour (col::text); g.setFont (uiFont (15.0f, true));
    g.drawText ("Save preset", 18, 12, 300, 26, juce::Justification::centredLeft);
}

void PresetBrowser::SaveForm::resized()
{
    auto r = getLocalBounds().reduced (18, 14);
    r.removeFromTop (34);
    lName.setBounds (r.removeFromTop (14)); name.setBounds (r.removeFromTop (28)); r.removeFromTop (8);
    auto row = r.removeFromTop (14);
    lCat.setBounds (row.removeFromLeft (row.getWidth() / 2)); lAuthor.setBounds (row.withTrimmedLeft (8));
    row = r.removeFromTop (28);
    category.setBounds (row.removeFromLeft (row.getWidth() / 2 - 4)); author.setBounds (row.withTrimmedLeft (12));
    r.removeFromTop (8);
    lDesc.setBounds (r.removeFromTop (14));
    auto btn = r.removeFromBottom (30);
    cancel.setBounds (btn.removeFromRight (90)); btn.removeFromRight (8); save.setBounds (btn.removeFromRight (100));
    err.setBounds (btn);
    r.removeFromBottom (6);
    description.setBounds (r);
}

PresetBrowser::Confirm::Confirm()
{
    setSize (400, 150);
    yes.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff8f2f3a));
    addAndMakeVisible (text); addAndMakeVisible (yes); addAndMakeVisible (no);
}

void PresetBrowser::Confirm::paint (juce::Graphics& g)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.setColour (col::bad.withAlpha (0.7f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.2f);
}

void PresetBrowser::Confirm::resized()
{
    auto r = getLocalBounds().reduced (18, 16);
    auto btn = r.removeFromBottom (30);
    no.setBounds (btn.removeFromRight (100)); btn.removeFromRight (8); yes.setBounds (btn.removeFromRight (100));
    text.setBounds (r);
}

//==============================================================================
namespace
{
    struct StarZone : juce::Component, juce::SettableTooltipClient
    {
        std::function<void()> onClick;
        bool hitTest (int x, int) override { return x < 34; }
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    };
}

PresetBrowser::PresetBrowser (UiContext& c) : Animated (c.hub, *this), ctx (c)
{
    setWantsKeyboardFocus (true);
    categories.add ("All");
    for (auto& cat : presetCategories()) categories.add (cat);
    categories.add ("User");
    categories.add ("Favourites");

    catList.setModel (&catModel);
    catList.setRowHeight (28);
    presetList.setModel (this);
    presetList.setRowHeight (30);
    presetList.setMultipleSelectionEnabled (false);
    presetList.setOutlineThickness (1);
    catList.setOutlineThickness (1);
    search.setTextToShowWhenEmpty ("Search presets...", col::textFaint);
    search.onTextChange = [this] { rebuildFiltered(); };
    search.onEscapeKey = [this] { close(); };
    search.setFont (uiFont (13.0f));
    search.setTooltip ("Type to filter by name, category or author.");
    closeBtn.onClick = [this] { close(); };
    saveBtn.onClick = [this] { showSave(); };
    deleteBtn.onClick = [this] { askDelete(); };
    importBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Import preset", PresetManager::getUserPresetFolder(), "*" + PresetManager::getPresetExtension());
        juce::Component::SafePointer<PresetBrowser> self (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self] (const juce::FileChooser& fc)
        {
            if (self == nullptr || fc.getResult() == juce::File()) return;
            self->ctx.proc.getPresetManager().importPresetFile (fc.getResult());
            self->refresh();
        });
    };
    folderBtn.onClick = [] { auto f = PresetManager::getUserPresetFolder(); f.createDirectory(); f.revealToUser(); };
    initBtn.onClick = [this] { ctx.proc.getPresetManager().loadInit(); refresh(); };
    saveBtn.setTooltip ("Save the current sound as a user preset.");
    deleteBtn.setTooltip ("Delete the selected user preset. Factory presets cannot be deleted.");
    importBtn.setTooltip ("Import a .tesspreset file into your library.");
    folderBtn.setTooltip ("Open the folder where your presets are stored.");
    initBtn.setTooltip ("Load the basic Init patch.");

    descText.setJustificationType (juce::Justification::topLeft);
    descText.setFont (uiFont (12.5f));
    descText.setColour (juce::Label::textColourId, col::textDim);

    saveForm.save.onClick = [this] { doSave(); };
    saveForm.cancel.onClick = [this] { hideSave(); };
    confirm.no.onClick = [this] { confirm.setVisible (false); scrim.setVisible (false); };
    confirm.yes.onClick = [this]
    {
        ctx.proc.getPresetManager().deleteUserPreset (pendingDelete);
        confirm.setVisible (false); scrim.setVisible (false);
        refresh();
    };

    for (auto* child : std::initializer_list<juce::Component*> { &heading, &search, &closeBtn, &catList, &presetList, &countCaption, &descTitle, &descText,
                                                                &saveBtn, &deleteBtn, &importBtn, &folderBtn, &initBtn })
        addAndMakeVisible (child);
    addChildComponent (scrim);
    addChildComponent (saveForm);
    addChildComponent (confirm);
    setVisible (false);
}

PresetBrowser::~PresetBrowser() = default;

void PresetBrowser::open (bool showSaveForm)
{
    setVisible (true);
    toFront (true);
    refresh();
    if (showSaveForm) showSave();
    else presetList.grabKeyboardFocus();
}

void PresetBrowser::close()
{
    saveForm.setVisible (false); confirm.setVisible (false); scrim.setVisible (false);
    setVisible (false);
    if (onClose) onClose();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    drawPanel (g, getLocalBounds().toFloat().reduced (6.0f, 4.0f));
    auto d = getLocalBounds().withLeft (getWidth() - 396).reduced (10, 14).withTrimmedTop (38);
    g.setColour (col::field);
    g.fillRoundedRectangle (d.toFloat().withTrimmedBottom (0.0f).reduced (0, 0), 6.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (d.toFloat().reduced (0.5f), 6.0f, 1.0f);
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (18, 14);
    auto top = r.removeFromTop (30);
    heading.setBounds (top.removeFromLeft (100));
    closeBtn.setBounds (top.removeFromRight (80));
    top.removeFromRight (10);
    countCaption.setBounds (top.removeFromRight (120));
    search.setBounds (top.removeFromLeft (340).reduced (0, 1));
    r.removeFromTop (8);
    auto right = r.removeFromRight (380);
    r.removeFromRight (10);
    catList.setBounds (r.removeFromLeft (170));
    r.removeFromLeft (10);
    presetList.setBounds (r);
    right.removeFromTop (0);
    auto d = right.reduced (14, 12);
    descTitle.setBounds (d.removeFromTop (26));
    d.removeFromTop (4);
    auto btns = d.removeFromBottom (36 * 3 + 10);
    descText.setBounds (d);
    layoutRow (btns.removeFromTop (30), { &saveBtn, &deleteBtn }, 8); btns.removeFromTop (8);
    layoutRow (btns.removeFromTop (30), { &importBtn, &folderBtn }, 8); btns.removeFromTop (8);
    initBtn.setBounds (btns.removeFromTop (30));
    scrim.setBounds (getLocalBounds());
    saveForm.setCentrePosition (getLocalBounds().getCentre());
    confirm.setCentrePosition (getLocalBounds().getCentre());
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (saveForm.isVisible()) hideSave(); else if (confirm.isVisible()) { confirm.setVisible (false); scrim.setVisible (false); } else close(); return true; }
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
    {
        const int n = (int) filtered.size();
        if (n == 0) return true;
        int row = presetList.getSelectedRow();
        row = juce::jlimit (0, n - 1, row < 0 ? 0 : row + (k == juce::KeyPress::upKey ? -1 : 1));
        presetList.selectRow (row);
        return true;
    }
    return false;
}

void PresetBrowser::refresh()
{
    ctx.proc.getPresetManager().rescan();
    rebuildFiltered();
}

void PresetBrowser::rebuildFiltered()
{
    auto& pm = ctx.proc.getPresetManager();
    const auto& all = pm.getPresets();
    const auto q = search.getText().trim();
    filtered.clear();
    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& p = all[(size_t) i];
        if (activeCategory == "User") { if (p.isFactory) continue; }
        else if (activeCategory == "Favourites") { if (! pm.isFavourite (p)) continue; }
        else if (activeCategory != "All" && p.category != activeCategory) continue;
        if (q.isNotEmpty() && ! (p.name.containsIgnoreCase (q) || p.category.containsIgnoreCase (q) || p.author.containsIgnoreCase (q))) continue;
        filtered.push_back (i);
    }
    presetList.updateContent();
    catList.updateContent();
    countCaption.setText (juce::String ((int) filtered.size()) + (filtered.size() == 1 ? " preset" : " presets"));
    selectCurrent();
    updateButtons();
}

void PresetBrowser::selectCurrent()
{
    auto& pm = ctx.proc.getPresetManager();
    suppressSelect = true;
    int row = -1;
    for (int i = 0; i < (int) filtered.size(); ++i)
        if (filtered[(size_t) i] == pm.getCurrentIndex()) { row = i; break; }
    if (row >= 0) { presetList.selectRow (row, true, true); presetList.scrollToEnsureRowIsOnscreen (row); }
    else presetList.deselectAllRows();
    suppressSelect = false;
    descTitle.setText (pm.getCurrentName());
    const auto cat = pm.getCurrentCategory(), au = pm.getCurrentAuthor(), desc = pm.getCurrentDescription();
    descText.setText ((cat.isNotEmpty() ? cat : juce::String ("-")) + (au.isNotEmpty() ? "  -  " + au : juce::String())
                      + "\n\n" + (desc.isNotEmpty() ? desc : juce::String ("No description.")), juce::dontSendNotification);
}

void PresetBrowser::updateButtons()
{
    const auto& all = ctx.proc.getPresetManager().getPresets();
    const int cur = ctx.proc.getPresetManager().getCurrentIndex();
    deleteBtn.setEnabled (cur >= 0 && cur < (int) all.size() && ! all[(size_t) cur].isFactory);
}

int PresetBrowser::getNumRows() { return (int) filtered.size(); }

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) filtered.size()) return;
    auto& pm = ctx.proc.getPresetManager();
    const auto& p = pm.getPresets()[(size_t) filtered[(size_t) row]];
    if (selected) { g.setColour (col::accentDim.withAlpha (0.55f)); g.fillRect (1, 0, w - 2, h); g.setColour (col::accent); g.fillRect (1, 0, 3, h); }
    else if (row % 2) { g.setColour (col::panel.withAlpha (0.45f)); g.fillRect (1, 0, w - 2, h); }
    // star
    const bool fav = pm.isFavourite (p);
    juce::Path star;
    star.addStar ({ 17.0f, (float) h * 0.5f }, 5, 3.6f, 8.0f);
    g.setColour (fav ? col::warn : col::textFaint);
    if (fav) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.0f));
    g.setColour (selected ? juce::Colours::white : col::text);
    g.setFont (uiFont (13.5f, selected));
    g.drawText (p.name, 38, 0, w - 38 - 260, h, juce::Justification::centredLeft, true);
    g.setColour (col::textDim); g.setFont (uiFont (12.0f));
    g.drawText (p.category, w - 250, 0, 110, h, juce::Justification::centredLeft, true);
    g.drawText (p.isFactory ? juce::String ("Tessera") : (p.author.isNotEmpty() ? p.author : juce::String ("User")), w - 130, 0, 120, h, juce::Justification::centredLeft, true);
}

juce::Component* PresetBrowser::refreshComponentForRow (int row, bool, juce::Component* existing)
{
    if (row < 0 || row >= (int) filtered.size()) { delete existing; return nullptr; }
    auto* z = dynamic_cast<StarZone*> (existing);
    if (z == nullptr) { delete existing; z = new StarZone(); }
    z->setTooltip ("Click the star to mark a favourite.");
    const int idx = filtered[(size_t) row];
    z->onClick = [this, idx]
    {
        auto& pm = ctx.proc.getPresetManager();
        pm.toggleFavourite (pm.getPresets()[(size_t) idx]);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PresetBrowser> (this)] { if (safe) safe->rebuildFiltered(); });
    };
    return z;
}

void PresetBrowser::selectedRowsChanged (int row)
{
    if (suppressSelect || row < 0 || row >= (int) filtered.size()) return;
    auto& pm = ctx.proc.getPresetManager();
    pm.load (pm.getPresets()[(size_t) filtered[(size_t) row]]);
    selectCurrent();
    updateButtons();
}

void PresetBrowser::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { close(); }

void PresetBrowser::CategoryModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= owner.categories.size()) return;
    const bool active = owner.categories[row] == owner.activeCategory;
    if (active) { g.setColour (col::accentDim.withAlpha (0.55f)); g.fillRect (1, 0, w - 2, h); g.setColour (col::accent); g.fillRect (1, 0, 3, h); }
    else if (selected) { g.setColour (col::panelHi); g.fillRect (1, 0, w - 2, h); }
    g.setColour (active ? juce::Colours::white : col::text);
    g.setFont (uiFont (13.0f, active));
    g.drawText (owner.categories[row], 14, 0, w - 20, h, juce::Justification::centredLeft, true);
}

void PresetBrowser::CategoryModel::selectedRowsChanged (int row)
{
    if (row < 0 || row >= owner.categories.size()) return;
    owner.activeCategory = owner.categories[row];
    owner.rebuildFiltered();
}

void PresetBrowser::showSave()
{
    auto& pm = ctx.proc.getPresetManager();
    const auto cur = pm.getCurrentName();
    saveForm.name.setText (cur == "Init" ? juce::String() : cur, false);
    const int ci = presetCategories().indexOf (pm.getCurrentCategory());
    saveForm.category.setSelectedId (ci >= 0 ? ci + 1 : 1, juce::dontSendNotification);
    saveForm.author.setText (pm.getCurrentAuthor().isEmpty() || pm.getCurrentAuthor() == "Tessera" ? juce::String() : pm.getCurrentAuthor(), false);
    saveForm.description.setText (pm.getCurrentDescription(), false);
    saveForm.err.setText ({});
    scrim.setVisible (true); scrim.toFront (false);
    saveForm.setVisible (true);
    saveForm.toFront (true);
    saveForm.name.grabKeyboardFocus();
    repaint();
}

void PresetBrowser::doSave()
{
    const auto n = saveForm.name.getText().trim();
    if (n.isEmpty()) { saveForm.err.setText ("Please give the preset a name."); return; }
    if (! ctx.proc.getPresetManager().save (n, saveForm.category.getText(), saveForm.author.getText().trim(), saveForm.description.getText().trim()))
    { saveForm.err.setText ("Could not write the preset file."); return; }
    hideSave();
    refresh();
}

void PresetBrowser::hideSave() { saveForm.setVisible (false); scrim.setVisible (false); repaint(); presetList.grabKeyboardFocus(); }

void PresetBrowser::askDelete()
{
    auto& pm = ctx.proc.getPresetManager();
    const auto& all = pm.getPresets();
    const int cur = pm.getCurrentIndex();
    if (cur < 0 || cur >= (int) all.size() || all[(size_t) cur].isFactory) return;
    pendingDelete = all[(size_t) cur];
    confirm.text.setText ("Delete \"" + pendingDelete.name + "\"?\nThis removes the preset file from your library.");
    scrim.setVisible (true); scrim.toFront (false);
    confirm.setVisible (true);
    confirm.toFront (true);
    repaint();
}

} // namespace tessera::ui
