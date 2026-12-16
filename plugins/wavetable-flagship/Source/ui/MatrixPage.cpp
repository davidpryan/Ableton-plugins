#include "OtherPages.h"

namespace tessera::ui
{

static constexpr int kRowH = 32;

static void fillSourceCombo (juce::ComboBox& cb, TesseraProcessor& proc)
{
    cb.clear (juce::dontSendNotification);
    cb.addItem ("None", 1);
    cb.addSeparator();
    cb.addSectionHeading ("Envelopes");
    for (int i = (int) ModSource::Env1; i <= (int) ModSource::Env4; ++i) cb.addItem (modSourceName ((ModSource) i), 1 + i);
    cb.addSectionHeading ("LFOs");
    for (int i = (int) ModSource::Lfo1; i <= (int) ModSource::Lfo8; ++i) cb.addItem (modSourceName ((ModSource) i), 1 + i);
    cb.addSectionHeading ("Macros");
    for (int i = (int) ModSource::Macro1; i <= (int) ModSource::Macro8; ++i)
    {
        const int n = i - (int) ModSource::Macro1;
        const auto nm = proc.getMacroName (n);
        cb.addItem (nm == "Macro " + juce::String (n + 1) ? nm : "Macro " + juce::String (n + 1) + " - " + nm, 1 + i);
    }
    cb.addSectionHeading ("Performance");
    for (int i = (int) ModSource::Velocity; i < kNumModSources; ++i) cb.addItem (modSourceName ((ModSource) i), 1 + i);
}

//==============================================================================
class MatrixPage::Row : public juce::Component, public Animated
{
public:
    Row (UiContext& c, MatrixPage& p) : Animated (c.hub, *this), ctx (c), page (p)
    {
        enable.setClickingTogglesState (true);
        enable.setTooltip ("Enable or bypass this route.");
        enable.onClick = [this] { edit ([this] (ModSlot& s) { s.enabled = enable.getToggleState(); }); };
        fillSourceCombo (source, c.proc); fillSourceCombo (aux, c.proc);
        source.setTooltip ("What drives this route: an envelope, LFO, macro or performance control.");
        aux.setTooltip ("Optional second source that scales the first one (for example mod wheel controlling LFO depth).");
        source.onChange = [this] { if (updating) return; edit ([this] (ModSlot& s) {
            s.source = (ModSource) (source.getSelectedId() - 1);
            if (s.source != ModSource::None && juce::exactlyEqual (s.amount, 0.0f)) s.amount = 0.5f;
            if (s.source != ModSource::None && modSourceIsBipolarByNature (s.source) && s.dest < 0) s.bipolar = true; }); };
        aux.onChange = [this] { if (updating) return; edit ([this] (ModSlot& s) { s.aux = (ModSource) (aux.getSelectedId() - 1); }); };
        dest.setTooltip ("The parameter that is modulated. Click to choose.");
        dest.onClick = [this] { showDestMenu(); };
        amount.setSliderStyle (juce::Slider::LinearHorizontal);
        amount.setRange (-100.0, 100.0, 1.0);
        amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
        amount.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        amount.setColour (juce::Slider::textBoxTextColourId, col::text);
        amount.setDoubleClickReturnValue (true, 0.0);
        amount.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String ((int) v) + "%"; };
        amount.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("-0123456789.").getFloatValue(); };
        amount.setTooltip ("How much of the destination's range the source moves, from -100% to +100%.");
        amount.onValueChange = [this] { if (updating) return; edit ([this] (ModSlot& s) { s.amount = (float) amount.getValue() / 100.0f; }); };
        bipolar.setClickingTogglesState (true);
        bipolar.setTooltip ("Bipolar: map a 0..1 source onto -1..1 so it can push the value both ways.");
        bipolar.onClick = [this] { edit ([this] (ModSlot& s) { s.bipolar = bipolar.getToggleState(); }); };
        curve.setSliderStyle (juce::Slider::LinearHorizontal);
        curve.setRange (-100.0, 100.0, 1.0);
        curve.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        curve.setDoubleClickReturnValue (true, 0.0);
        curve.setTooltip ("Bends the source response: negative is gentle at first, positive is steep at first.");
        curve.onValueChange = [this] { if (updating) return; edit ([this] (ModSlot& s) { s.curve = (float) curve.getValue() / 100.0f; }); repaint(); };
        remove.setTooltip ("Delete this route.");
        remove.onClick = [this] { ctx.proc.getModMatrix().clearSlot (slotIndex); page.noteOwnEdit(); page.rebuildOrder(); };
        for (auto* child : std::initializer_list<juce::Component*> { &enable, &source, &aux, &dest, &amount, &bipolar, &curve, &remove })
            addAndMakeVisible (child);
    }

    void setSlotIndex (int i) { slotIndex = i; refresh(); }
    int getSlotIndex() const { return slotIndex; }

    void refresh()
    {
        const auto s = ctx.proc.getModMatrix().getSlot (slotIndex);
        updating = true;
        enable.setToggleState (s.enabled, juce::dontSendNotification);
        source.setSelectedId (1 + (int) s.source, juce::dontSendNotification);
        aux.setSelectedId (1 + (int) s.aux, juce::dontSendNotification);
        dest.setButtonText (s.dest >= 0 ? destinationName (s.dest) : juce::String ("Choose destination..."));
        amount.setValue (s.amount * 100.0, juce::dontSendNotification);
        bipolar.setToggleState (s.bipolar, juce::dontSendNotification);
        curve.setValue (s.curve * 100.0, juce::dontSendNotification);
        updating = false;
        cached = s;
        const bool used = s.source != ModSource::None || s.dest >= 0;
        for (auto* child : std::initializer_list<juce::Component*> { &enable, &aux, &amount, &bipolar, &curve })
            child->setAlpha (used ? 1.0f : 0.45f);
        remove.setEnabled (used);
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 4);
        r.removeFromLeft (28);
        enable.setBounds (r.removeFromLeft (24).withSizeKeepingCentre (22, 22)); r.removeFromLeft (8);
        source.setBounds (r.removeFromLeft (150)); r.removeFromLeft (6);
        aux.setBounds (r.removeFromLeft (130)); r.removeFromLeft (6);
        dest.setBounds (r.removeFromLeft (230)); r.removeFromLeft (10);
        amount.setBounds (r.removeFromLeft (230)); r.removeFromLeft (6);
        bipolar.setBounds (r.removeFromLeft (38)); r.removeFromLeft (10);
        curve.setBounds (r.removeFromLeft (110));
        curveArea = r.removeFromLeft (46).reduced (4, 0).withTrimmedBottom (0);
        r.removeFromLeft (4);
        meterArea = r.removeFromLeft (70).withSizeKeepingCentre (70, 8);
        r.removeFromLeft (10);
        remove.setBounds (r.removeFromLeft (26));
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        const bool used = cached.source != ModSource::None || cached.dest >= 0;
        g.setColour (used ? col::panelHi.withAlpha (0.55f) : col::panel.withAlpha (0.55f));
        g.fillRoundedRectangle (b, 4.0f);
        if (used && cached.source != ModSource::None)
        {
            g.setColour (modSourceColour (cached.source));
            g.fillRoundedRectangle (b.getX(), b.getY() + 3.0f, 3.0f, b.getHeight() - 6.0f, 1.5f);
        }
        g.setColour (col::textFaint);
        g.setFont (uiFont (11.0f));
        g.drawText (juce::String (slotIndex + 1), juce::Rectangle<int> (8, 0, 28, getHeight()), juce::Justification::centredLeft);
        drawCurvePreview (g, curveArea.toFloat().withSizeKeepingCentre ((float) curveArea.getWidth(), (float) getHeight() - 10.0f), cached.curve,
                          cached.bipolar || modSourceIsBipolarByNature (cached.source), used ? modSourceColour (cached.source) : col::textFaint);
        // live source meter
        auto m = meterArea.toFloat();
        g.setColour (col::field);
        g.fillRoundedRectangle (m, 4.0f);
        if (cached.source != ModSource::None)
        {
            const bool bip = modSourceIsBipolarByNature (cached.source);
            const float v = juce::jlimit (-1.0f, 1.0f, meterValue);
            g.setColour (modSourceColour (cached.source).withAlpha (cached.enabled ? 1.0f : 0.3f));
            if (bip) g.fillRoundedRectangle (juce::jmin (m.getCentreX(), m.getCentreX() + v * m.getWidth() * 0.5f), m.getY(), std::abs (v) * m.getWidth() * 0.5f, m.getHeight(), 3.0f);
            else g.fillRoundedRectangle (m.getX(), m.getY(), juce::jmax (0.0f, v) * m.getWidth(), m.getHeight(), 3.0f);
        }
    }

    void tick() override
    {
        if (cached.source == ModSource::None) { if (! juce::exactlyEqual (meterValue, 0.0f)) { meterValue = 0; repaint (meterArea); } return; }
        const float v = ctx.proc.getEngine().sourceDisplay[(size_t) cached.source].load (std::memory_order_relaxed);
        if (std::abs (v - meterValue) > 0.004f) { meterValue = v; repaint (meterArea.expanded (2)); }
    }

private:
    template <typename F> void edit (F&& f)
    {
        auto& mm = ctx.proc.getModMatrix();
        auto s = mm.getSlot (slotIndex);
        f (s);
        mm.setSlot (slotIndex, s);
        cached = s;
        page.noteOwnEdit();
        const bool used = s.source != ModSource::None || s.dest >= 0;
        remove.setEnabled (used);
        if (updating == false && (source.getSelectedId() - 1 != (int) s.source || std::abs (amount.getValue() - s.amount * 100.0) > 0.5))
            refresh();
        repaint();
    }

    void showDestMenu()
    {
        juce::PopupMenu m;
        const int cur = cached.dest;
        m.addItem (1, "None", true, cur < 0);
        m.addSeparator();
        addDestinationMenu (m, 100, cur);
        juce::Component::SafePointer<Row> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dest), [self] (int r)
        {
            if (self == nullptr || r == 0) return;
            self->edit ([r] (ModSlot& s) { s.dest = r == 1 ? -1 : r - 100; });
            self->refresh();
        });
    }

    UiContext& ctx;
    MatrixPage& page;
    int slotIndex = 0;
    bool updating = false;
    ModSlot cached;
    float meterValue = 0.0f;
    Pill enable { "", Pill::Style::Power };
    juce::ComboBox source, aux;
    juce::TextButton dest, remove { "x" };
    juce::Slider amount, curve;
    Pill bipolar { "BI", Pill::Style::Text };
    juce::Rectangle<int> curveArea, meterArea;
};

//==============================================================================
MatrixPage::MatrixPage (UiContext& c) : Animated (c.hub, *this), ctx (c)
{
    for (int i = 0; i < kNumModSlots; ++i)
    {
        rows.push_back (std::make_unique<Row> (c, *this));
        holder.addAndMakeVisible (*rows.back());
        order[(size_t) i] = i;
    }
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    addAndMakeVisible (clearAll);
    addAndMakeVisible (usage);
    addAndMakeVisible (tip);
    clearAll.setTooltip ("Remove every modulation route.");
    clearAll.onClick = [this] { ctx.proc.getModMatrix().clearAll(); rebuildOrder(); };
    rebuildOrder();
}

MatrixPage::~MatrixPage() = default;

void MatrixPage::noteOwnEdit() { seenVersion = ctx.proc.getModMatrix().version.load(); }

void MatrixPage::rebuildOrder()
{
    auto& mm = ctx.proc.getModMatrix();
    std::vector<int> used, empty;
    for (int i = 0; i < kNumModSlots; ++i)
    {
        const auto s = mm.getSlot (i);
        (s.source != ModSource::None || s.dest >= 0 ? used : empty).push_back (i);
    }
    int n = 0;
    for (int i : used) order[(size_t) n++] = i;
    for (int i : empty) order[(size_t) n++] = i;
    for (int i = 0; i < kNumModSlots; ++i) rows[(size_t) i]->setSlotIndex (order[(size_t) i]);
    seenVersion = mm.version.load();
    lastUsed = (int) used.size();
    usage.setText (juce::String (lastUsed) + " of 64 slots in use");
}

void MatrixPage::tick()
{
    auto& mm = ctx.proc.getModMatrix();
    if (mm.version.load() != seenVersion) rebuildOrder();
}

void MatrixPage::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat().reduced (8.0f, 4.0f));
    g.setColour (col::textDim);
    g.setFont (uiFont (10.5f, true));
    const int x0 = 8 + 8 + 28;
    struct { int x, w; const char* t; } cols[] = { { x0, 24, "ON" }, { x0 + 32, 150, "SOURCE" }, { x0 + 188, 130, "AUX (SCALES SOURCE)" },
        { x0 + 324, 230, "DESTINATION" }, { x0 + 564, 230, "AMOUNT" }, { x0 + 800, 38, "BIPOLAR" }, { x0 + 848, 150, "CURVE" }, { x0 + 1004, 70, "LIVE" } };
    for (auto& c : cols) g.drawText (c.t, juce::Rectangle<int> (c.x, 12, c.w + 20, 16), juce::Justification::centredLeft);
}

void MatrixPage::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto head = r.removeFromTop (22); (void) head;
    auto foot = r.removeFromBottom (30);
    clearAll.setBounds (foot.removeFromRight (90).reduced (0, 3));
    foot.removeFromRight (12);
    usage.setBounds (foot.removeFromRight (200));
    tip.setBounds (foot);
    viewport.setBounds (r);
    holder.setSize (r.getWidth() - viewport.getScrollBarThickness(), kNumModSlots * kRowH);
    for (int i = 0; i < kNumModSlots; ++i) rows[(size_t) i]->setBounds (0, i * kRowH, holder.getWidth(), kRowH);
}

} // namespace tessera::ui
