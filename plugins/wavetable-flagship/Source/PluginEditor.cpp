#include "PluginEditor.h"

namespace tessera
{

using namespace ui;

static constexpr int kHeaderH = 56, kKeysH = 64;
static constexpr int kMainY = kHeaderH, kMainH = kBaseH - kHeaderH - kKeysH;

void TesseraEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    // subtle mosaic tile texture
    const int tile = 40;
    for (int ty = 0; ty < kBaseH / tile + 1; ++ty)
        for (int tx = 0; tx < kBaseW / tile + 1; ++tx)
        {
            const auto h = ((juce::uint32) tx * 73856093u) ^ ((juce::uint32) ty * 19349663u);
            const float v = (float) (h % 100) / 100.0f;
            g.setColour (col::bgTile.withMultipliedBrightness (0.85f + 0.3f * v));
            g.fillRoundedRectangle ((float) (tx * tile) + 1.0f, (float) (ty * tile) + 1.0f, (float) tile - 2.0f, (float) tile - 2.0f, 4.0f);
        }
}

TesseraEditor::TesseraEditor (TesseraProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), ctx (p), header (ctx), synthPage (ctx), matrixPage (ctx), fxPage (ctx), voicePage (ctx),
      browser (ctx), keys (ctx)
{
    setLookAndFeel (&laf);
    juce::LookAndFeel::setDefaultLookAndFeel (&laf);
    ctx.content = &content;
    addAndMakeVisible (content);

    for (auto* c : std::initializer_list<juce::Component*> { &header, &synthPage, &matrixPage, &fxPage, &voicePage, &keys, &browser, &hintBar, &modal, &valueBubble, &explainBubble })
        content.addChildComponent (c);
    header.setVisible (true); keys.setVisible (true); synthPage.setVisible (true);
    hintBar.setVisible (false);

    ctx.explain = [this] (juce::Component* anchor, const juce::String& title, const juce::String& text)
    {
        if (anchor == nullptr) return;
        explainBubble.showFor (title, text, content.getLocalArea (anchor, anchor->getLocalBounds()), content.getLocalBounds());
    };
    ctx.showValueBubble = [this] (const juce::String& text, juce::Component* anchor)
    {
        if (anchor == nullptr) return;
        valueBubble.showAt (text, content.getLocalArea (anchor, anchor->getLocalBounds()), content.getLocalBounds());
    };
    ctx.hideValueBubble = [this] { valueBubble.setVisible (false); };
    ctx.showModal = [this] (std::unique_ptr<juce::Component> c) { modal.show (std::move (c)); };
    ctx.closeModal = [this] { modal.close(); };
    ctx.openPresetBrowser = [this] (bool save) { openPresetBrowser (save); };

    header.onTab = [this] (int t) { closePresetBrowser(); showPage (t); };
    header.onHelp = [this] { setHelpMode (! helpMode); };
    header.onPresetClick = [this] { if (browser.isVisible()) closePresetBrowser(); else openPresetBrowser (false); };
    browser.onClose = [this] { header.setBrowserOpen (false); };

    proc.getPresetManager().onChange = [this]
    {
        header.repaint();
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<TesseraEditor> (this)]
        {
            if (safe != nullptr && safe->browser.isVisible()) safe->browser.syncSelection();
        });
    };

    tooltip = std::make_unique<juce::TooltipWindow> (&content, 550);
    addKeyListener (this);
    setWantsKeyboardFocus (true);

    constrainer.setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    constrainer.setMinimumSize (juce::roundToInt (kBaseW * 0.65), juce::roundToInt (kBaseH * 0.65));
    constrainer.setMaximumSize (kBaseW * 2, kBaseH * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);

    int w = kBaseW;
    if (proc.editorWidth > 0) w = juce::jlimit (juce::roundToInt (kBaseW * 0.65), kBaseW * 2, proc.editorWidth);
    setSize (w, juce::roundToInt ((double) w * kBaseH / kBaseW));

    layoutPages();
    showPage (0);
    startTimerHz (30);
}

TesseraEditor::~TesseraEditor()
{
    stopTimer();
    proc.getPresetManager().onChange = nullptr;
    removeKeyListener (this);
    tooltip.reset();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void TesseraEditor::layoutPages()
{
    header.setBounds (0, 0, kBaseW, kHeaderH);
    const juce::Rectangle<int> main (0, kMainY, kBaseW, kMainH);
    synthPage.setBounds (main); matrixPage.setBounds (main); fxPage.setBounds (main); voicePage.setBounds (main); browser.setBounds (main);
    keys.setBounds (0, kBaseH - kKeysH, kBaseW, kKeysH);
    hintBar.setBounds (0, kBaseH - kKeysH - 26, kBaseW, 26);
    modal.setBounds (0, 0, kBaseW, kBaseH);
}

void TesseraEditor::resized()
{
    const double s = (double) getWidth() / (double) kBaseW;
    content.setTransform (juce::AffineTransform::scale ((float) s));
    content.setBounds (0, 0, kBaseW, kBaseH);
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
}

void TesseraEditor::showPage (int p)
{
    page = juce::jlimit (0, 3, p);
    synthPage.setVisible (page == 0);
    matrixPage.setVisible (page == 1);
    fxPage.setVisible (page == 2);
    voicePage.setVisible (page == 3);
    header.setActiveTab (page);
    explainBubble.hide();
    repaint();
}

void TesseraEditor::selectModTab (int tab) { synthPage.selectModTab (tab); }

void TesseraEditor::openPresetBrowser (bool saveForm)
{
    header.setBrowserOpen (true);
    browser.open (saveForm);
}

void TesseraEditor::closePresetBrowser()
{
    if (browser.isVisible()) browser.close();
}

void TesseraEditor::setHelpMode (bool on)
{
    helpMode = on;
    ctx.helpMode = on;
    hintBar.setVisible (on);
    hintBar.toFront (false);
    header.setHelpActive (on);
}

void TesseraEditor::timerCallback()
{
    if (ctx.dragSource >= 0 && ! isDragAndDropActive()) ctx.dragSource = -1;
    ctx.hub.tickAll();
    if (helpMode)
    {
        juce::String tip;
        if (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse())
            for (auto* p = c; p != nullptr && tip.isEmpty(); p = p->getParentComponent())
                if (auto* tc = dynamic_cast<juce::TooltipClient*> (p)) tip = tc->getTooltip();
        hintBar.setText (tip);
    }
}

bool TesseraEditor::keyPressed (const juce::KeyPress& k, juce::Component*)
{
    if (k == juce::KeyPress::escapeKey)
    {
        if (modal.isOpen()) { modal.close(); return true; }
        if (browser.isVisible()) { closePresetBrowser(); return true; }
        if (explainBubble.isVisible()) { explainBubble.hide(); return true; }
    }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { proc.getUndoManager().undo(); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)
        || k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)) { proc.getUndoManager().redo(); return true; }
    return false;
}

} // namespace tessera
