#include "PluginEditor.h"

using namespace rb::ui;

//==============================================================================
// ModulePanel
//==============================================================================
ModulePanel::ModulePanel(juce::AudioProcessorValueTreeState& apvts, const juce::String& moduleName, TipMap* tips)
    : name(moduleName), colour(moduleColour(moduleName))
{
    for (auto& d : rb::paramDefs())
    {
        if (moduleName != d.module) continue;

        if (d.type == rb::PType::Bool)
        {
            if (power == nullptr)
            {
                power = std::make_unique<ParamPower>(apvts, d, colour, tips);
                addAndMakeVisible(*power);
            }
        }
        else if (d.type == rb::PType::Choice)
        {
            choices.push_back(std::make_unique<ParamChoice>(apvts, d, tips));
            addAndMakeVisible(*choices.back());
        }
        else
        {
            knobs.push_back(std::make_unique<ParamKnob>(apvts, d, colour, tips));
            addAndMakeVisible(*knobs.back());
        }
    }
    lastOn = power == nullptr || power->getToggleState();
}

void ModulePanel::refresh()
{
    const bool on = power == nullptr || power->getToggleState();
    if (on != lastOn)
    {
        lastOn = on;
        repaint();
    }
}

void ModulePanel::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    const float cr = juce::jmax(4.0f, (float) getWidth() * 0.03f);
    juce::ColourGradient grad(col::panelHi, 0.0f, 0.0f, col::panel, 0.0f, (float) getHeight(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(r, cr);
    g.setColour(col::edge);
    g.drawRoundedRectangle(r, cr, 1.0f);

    const float hh = headerH();
    const float pad = (float) getWidth() * 0.035f;
    // accent stripe along the top
    g.setColour(colour.withAlpha(power == nullptr || lastOn ? 0.9f : 0.3f));
    g.fillRoundedRectangle(r.getX() + pad, r.getY() + 3.0f, (float) getWidth() * 0.12f, juce::jmax(2.0f, hh * 0.08f), 2.0f);

    g.setColour(lastOn ? col::text : col::textDim);
    g.setFont(makeFont(hh * 0.62f, true).withExtraKerningFactor(0.12f));
    const float tx = pad + hh * 1.05f;
    g.drawText(name.toUpperCase(), juce::Rectangle<float>(tx, hh * 0.1f, (float) getWidth() - tx - pad, hh).toNearestInt(),
               juce::Justification::centredLeft, true);

    // header divider
    g.setColour(col::edge.withAlpha(0.7f));
    g.drawHorizontalLine((int) (hh * 1.2f), pad, (float) getWidth() - pad);
}

void ModulePanel::paintOverChildren(juce::Graphics& g)
{
    if (lastOn) return;
    auto body = getLocalBounds().toFloat().reduced(1.0f);
    body.removeFromTop(headerH() * 1.2f);
    g.setColour(col::bg.withAlpha(0.55f));
    g.fillRoundedRectangle(body, 6.0f);
}

void ModulePanel::resized()
{
    const float hh = headerH();
    const int pad = juce::roundToInt((float) getWidth() * 0.035f);
    if (power != nullptr)
        power->setBounds(pad, juce::roundToInt(hh * 0.15f), juce::roundToInt(hh * 0.95f), juce::roundToInt(hh * 0.95f));

    auto body = getLocalBounds().reduced(pad, 0);
    body.removeFromTop(juce::roundToInt(hh * 1.3f));
    body.removeFromBottom(pad);

    if (! choices.empty())
    {
        auto row = body.removeFromTop(juce::roundToInt((float) body.getHeight() * 0.2f));
        const int gap = pad;
        const int cw = (row.getWidth() - gap * ((int) choices.size() - 1)) / (int) choices.size();
        for (auto& c : choices)
        {
            c->setBounds(row.removeFromLeft(cw));
            row.removeFromLeft(gap);
        }
        body.removeFromTop(pad / 2);
    }

    const int n = (int) knobs.size();
    if (n == 0) return;
    const int cols = n <= 5 ? n : 4;
    const int rows = (n + cols - 1) / cols;
    const float cellH = (float) body.getHeight() / (float) rows;
    const float cellW = juce::jmin((float) body.getWidth() / (float) cols, cellH * 1.05f);

    for (int i = 0; i < n; ++i)
    {
        const int row = i / cols, cc = i % cols;
        const int inRow = juce::jmin(cols, n - row * cols);
        const float x0 = (float) body.getX() + ((float) body.getWidth() - (float) inRow * cellW) * 0.5f;
        knobs[(size_t) i]->setBounds(juce::Rectangle<float>(x0 + (float) cc * cellW,
                                                            (float) body.getY() + (float) row * cellH,
                                                            cellW, cellH).toNearestInt());
    }
}

//==============================================================================
// PeakMeter
//==============================================================================
void PeakMeter::push(float lin)
{
    const float oldL = level, oldH = hold;
    level = lin > level ? lin : level * 0.85f + lin * 0.15f;
    hold = level > hold ? level : hold * 0.985f;
    if (std::abs(level - oldL) > 0.002f || std::abs(hold - oldH) > 0.002f)
        repaint();
}

void PeakMeter::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(col::bg.darker(0.3f));
    g.fillRoundedRectangle(r, 2.0f);

    constexpr int segs = 24;
    const float segH = r.getHeight() / (float) segs;
    auto toNorm = [](float lin) { return juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(lin, -60.0f) + 60.0f) / 60.0f); };
    const float lv = toNorm(level), hv = toNorm(hold);
    const int holdSeg = juce::jlimit(0, segs - 1, (int) (hv * segs));

    for (int i = 0; i < segs; ++i)
    {
        const float n = (float) (i + 1) / (float) segs;
        const float db = -60.0f + n * 60.0f;
        const auto base = db > -3.0f ? col::red : (db > -12.0f ? col::amber : col::green);
        const bool lit = lv >= n - 0.5f / (float) segs || (i == holdSeg && hv > 0.02f);
        g.setColour(lit ? base : base.withAlpha(0.13f));
        const float y = r.getBottom() - (float) (i + 1) * segH;
        g.fillRect(juce::Rectangle<float>(r.getX() + 1.0f, y + 1.0f, r.getWidth() - 2.0f, juce::jmax(1.0f, segH - 1.5f)));
    }
}

//==============================================================================
// ReelsGraphic
//==============================================================================
void ReelsGraphic::tick(float activity, float wobble, bool audioPresent)
{
    const bool run = activity > 0.005f || audioPresent;
    const float oldWob = wob;
    wob = wobble;
    if (run)
    {
        const float speed = 0.02f + activity * 0.28f;
        angleL += speed * 1.08f;
        angleR += speed * 0.92f;
        const float tp = juce::MathConstants<float>::twoPi;
        if (angleL > tp) angleL -= tp;
        if (angleR > tp) angleR -= tp;
    }
    if (run || std::abs(wob - oldWob) > 0.002f)
        repaint();
}

void ReelsGraphic::drawReel(juce::Graphics& g, float cx, float cy, float R, float pack, float angle)
{
    // tape pack
    g.setColour(juce::Colour(0xff3a2a1f));
    g.fillEllipse(cx - pack, cy - pack, pack * 2.0f, pack * 2.0f);
    g.setColour(juce::Colour(0xff55402e));
    g.drawEllipse(cx - pack, cy - pack, pack * 2.0f, pack * 2.0f, 1.0f);
    // hub
    const float hr = R * 0.5f;
    g.setColour(juce::Colour(0xffd9d0be));
    g.fillEllipse(cx - hr, cy - hr, hr * 2.0f, hr * 2.0f);
    g.setColour(juce::Colour(0xff15110d));
    g.fillEllipse(cx - hr * 0.62f, cy - hr * 0.62f, hr * 1.24f, hr * 1.24f);
    // spokes
    g.setColour(juce::Colour(0xffd9d0be));
    for (int k = 0; k < 6; ++k)
    {
        const float a = angle + (float) k * juce::MathConstants<float>::pi / 3.0f;
        g.drawLine(cx + std::sin(a) * hr * 0.6f, cy - std::cos(a) * hr * 0.6f,
                   cx + std::sin(a) * hr * 0.95f, cy - std::cos(a) * hr * 0.95f, juce::jmax(1.0f, R * 0.12f));
    }
}

void ReelsGraphic::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    if (area.getWidth() < 20.0f || area.getHeight() < 12.0f) return;
    const float w = juce::jmin(area.getWidth(), area.getHeight() * 1.6f);
    const float h = w / 1.6f;
    auto body = juce::Rectangle<float>(0.0f, 0.0f, w, h).withCentre(area.getCentre());

    // shell
    g.setColour(juce::Colours::black.withAlpha(0.4f));
    g.fillRoundedRectangle(body.translated(0.0f, h * 0.025f), w * 0.04f);
    juce::ColourGradient shell(juce::Colour(0xff35291f), body.getX(), body.getY(),
                               juce::Colour(0xff1d1610), body.getX(), body.getBottom(), false);
    g.setGradientFill(shell);
    g.fillRoundedRectangle(body, w * 0.04f);
    g.setColour(col::edge);
    g.drawRoundedRectangle(body, w * 0.04f, 1.2f);

    // label
    auto label = juce::Rectangle<float>(body.getX() + w * 0.06f, body.getY() + h * 0.08f, w * 0.88f, h * 0.4f);
    g.setColour(juce::Colour(0xffe6d6b4));
    g.fillRoundedRectangle(label, w * 0.015f);
    auto stripe = label.withHeight(label.getHeight() * 0.22f);
    g.setColour(col::red);
    g.fillRect(stripe.removeFromLeft(label.getWidth() * 0.34f));
    g.setColour(col::amber);
    g.fillRect(stripe.removeFromLeft(label.getWidth() * 0.33f));
    g.setColour(col::teal);
    g.fillRect(stripe);
    g.setColour(juce::Colour(0xff2a221b));
    g.setFont(makeFont(label.getHeight() * 0.3f, true).withExtraKerningFactor(0.1f));
    g.drawText("RETRO BOX  C-90", label.withTrimmedTop(label.getHeight() * 0.3f).toNearestInt(),
               juce::Justification::centred, true);

    // window with reels
    auto win = juce::Rectangle<float>(body.getX() + w * 0.14f, body.getY() + h * 0.52f, w * 0.72f, h * 0.34f);
    g.setColour(juce::Colour(0xff0f0c09));
    g.fillRoundedRectangle(win, win.getHeight() * 0.4f);

    g.saveState();
    juce::Path wp;
    wp.addRoundedRectangle(win, win.getHeight() * 0.4f);
    g.reduceClipRegion(wp);

    const float R = win.getHeight() * 0.42f;
    const float cy = win.getCentreY();
    const float xl = win.getX() + win.getWidth() * 0.26f;
    const float xr = win.getX() + win.getWidth() * 0.74f;
    const float s = std::sin(wob * juce::MathConstants<float>::twoPi);
    const float packL = R * (1.05f + 0.1f * s);
    const float packR = R * (0.8f - 0.1f * s);

    // tape run between the reels, sagging with the wobble phase
    juce::Path tape;
    tape.startNewSubPath(xl, cy + packL);
    tape.quadraticTo((xl + xr) * 0.5f, cy + juce::jmax(packL, packR) + win.getHeight() * (0.05f + 0.07f * s), xr, cy + packR);
    g.setColour(juce::Colour(0xff6b4f38));
    g.strokePath(tape, juce::PathStrokeType(juce::jmax(1.0f, h * 0.012f)));

    drawReel(g, xl, cy, R, packL, angleL);
    drawReel(g, xr, cy, R, packR, angleR);
    g.restoreState();

    g.setColour(col::edge);
    g.drawRoundedRectangle(win, win.getHeight() * 0.4f, 1.0f);

    // screws
    g.setColour(juce::Colour(0xff6a5a48));
    const float sr = w * 0.014f;
    for (float fx : { 0.045f, 0.955f })
        for (float fy : { 0.09f, 0.91f })
            g.fillEllipse(body.getX() + w * fx - sr, body.getY() + h * fy - sr, sr * 2.0f, sr * 2.0f);
}

//==============================================================================
// RetroBoxEditor
//==============================================================================
RetroBoxEditor::RetroBoxEditor(RetroBoxAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), proc(p)
{
    setLookAndFeel(&laf);
    defaultStatus = "Hover over any control to see what it does.  Double-click resets, shift-drag for fine control.";
    statusText = defaultStatus;

    // module panels
    for (auto* m : { "Noise", "Wobble", "Distort", "Digital", "Space", "Magnetic" })
    {
        panels.push_back(std::make_unique<ModulePanel>(proc.apvts, m, &tips));
        addChildComponent(*panels.back());
    }
    for (auto* m : { "Cassette", "Vinyl Cut" })
    {
        deckPanels.push_back(std::make_unique<ModulePanel>(proc.apvts, m, &tips));
        addChildComponent(*deckPanels.back());
    }

    // bottom strip knobs
    auto mk = [this](const char* id, juce::Colour c)
    {
        return std::make_unique<ParamKnob>(proc.apvts, findDef(id), c, &tips);
    };
    kIn = mk("inGain", col::text);
    kMagnitude = mk("magnitude", col::amber);
    kFlux = mk("fluxAmount", moduleColour("Flux"));
    kFluxRate = mk("fluxRate", moduleColour("Flux"));
    kMix = mk("mix", col::text);
    kOut = mk("outGain", col::text);
    for (auto* k : { kIn.get(), kMagnitude.get(), kFlux.get(), kFluxRate.get(), kMix.get(), kOut.get() })
        addChildComponent(*k);
    addChildComponent(meterInFull);
    addChildComponent(meterOutFull);
    addChildComponent(reelsFull);

    // simple view
    const char* vhsIds[5] = { "vhsLullaby", "vhsSleep", "vhsStatic", "vhsCrush", "vhsGlow" };
    const juce::Colour vhsCols[5] = { col::teal, col::violet, col::amber, col::red, col::pink };
    for (int i = 0; i < 5; ++i)
    {
        sVhs[i] = mk(vhsIds[i], vhsCols[i]);
        addChildComponent(*sVhs[i]);
    }
    sMix = mk("mix", col::text);
    sOut = mk("outGain", col::text);
    addChildComponent(*sMix);
    addChildComponent(*sOut);
    addChildComponent(meterInSimple);
    addChildComponent(meterOutSimple);
    addChildComponent(reelsSimple);

    // top bar
    for (auto* b : { &prevBtn, &nextBtn, &presetBtn, &saveBtn, &abBtn, &copyBtn, &undoBtn, &redoBtn })
        addAndMakeVisible(*b);
    addAndMakeVisible(viewBtn);
    addAndMakeVisible(deckBtn);
    addTip(deckBtn, "Deck page", "Switch the panels to the Cassette deck and Vinyl Cut models. Both are off until you switch their power buttons on.");
    deckBtn.onClick = [this] { updateView(); resized(); };
    viewAttachment = std::make_unique<ButtonAttachment>(proc.apvts, "simple", viewBtn);

    addTip(prevBtn, "Previous preset", "Load the previous preset in the list.");
    addTip(nextBtn, "Next preset", "Load the next preset in the list.");
    addTip(presetBtn, "Presets", "Click to browse factory and user presets by category.");
    addTip(saveBtn, "Save preset", "Save the current sound as a user preset.");
    addTip(abBtn, "A/B compare", "Switch between two stored states so you can compare a tweak with the original.");
    addTip(copyBtn, "Copy A/B", "Copy the live settings into the other slot, so you can branch a sound from here.");
    addTip(undoBtn, "Undo", "Undo the last parameter change.");
    addTip(redoBtn, "Redo", "Redo the change you just undid.");
    tips[&viewBtn] = juce::String(findDef("simple").name) + " - " + findDef("simple").tip;
    viewBtn.setTooltip(findDef("simple").tip);

    prevBtn.onClick = [this] { proc.presets.prev(); };
    nextBtn.onClick = [this] { proc.presets.next(); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    saveBtn.onClick = [this] { savePreset(); };
    abBtn.onClick = [this] { proc.presets.toggleAB(); };
    copyBtn.onClick = [this] { proc.presets.copyToOther(); };
    undoBtn.onClick = [this] { proc.undo.undo(); };
    redoBtn.onClick = [this] { proc.undo.redo(); };
    viewBtn.onClick = [this] { updateView(); };

    addMouseListener(this, true);

    setResizable(true, true);
    setResizeLimits(640, 400, 1920, 1200);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio(960.0 / 600.0);
    setSize(960, 600);

    updateView();
    startTimerHz(30);
}

RetroBoxEditor::~RetroBoxEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RetroBoxEditor::addTip(juce::Component& c, const juce::String& name, const juce::String& tip)
{
    tips[&c] = name + " - " + tip;
    if (auto* tc = dynamic_cast<juce::SettableTooltipClient*>(&c))
        tc->setTooltip(tip);
}

void RetroBoxEditor::setStatus(const juce::String& s)
{
    if (s == statusText) return;
    statusText = s;
    repaint(statusArea);
}

void RetroBoxEditor::mouseEnter(const juce::MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
    {
        auto it = tips.find(c);
        if (it != tips.end())
        {
            setStatus(it->second);
            return;
        }
    }
    setStatus(defaultStatus);
}

void RetroBoxEditor::mouseDown(const juce::MouseEvent&)
{
    // Every click starts a new undo step. Attachments already do this for knob/combo/button gestures,
    // but preset loads, Init and A/B went into the previous knob's step, so Undo reverted both together.
    proc.undo.beginNewTransaction();
}

void RetroBoxEditor::mouseExit(const juce::MouseEvent&)
{
    setStatus(defaultStatus);
}

void RetroBoxEditor::updateView()
{
    simple = viewBtn.getToggleState();
    const bool deck = deckBtn.getToggleState();
    deckBtn.setVisible(! simple);
    for (auto& p : panels) p->setVisible(! simple && ! deck);
    for (auto& p : deckPanels) p->setVisible(! simple && deck);
    for (auto* k : { kIn.get(), kMagnitude.get(), kFlux.get(), kFluxRate.get(), kMix.get(), kOut.get() })
        k->setVisible(! simple);
    meterInFull.setVisible(! simple);
    meterOutFull.setVisible(! simple);
    reelsFull.setVisible(! simple);

    for (auto& k : sVhs) k->setVisible(simple);
    sMix->setVisible(simple);
    sOut->setVisible(simple);
    meterInSimple.setVisible(simple);
    meterOutSimple.setVisible(simple);
    reelsSimple.setVisible(simple);
    repaint();
}

//==============================================================================
void RetroBoxEditor::timerCallback()
{
    if (viewBtn.getToggleState() != simple)
        updateView();

    const float mi = proc.meterIn.load(), mo = proc.meterOut.load();
    const float act = proc.noiseActivity.load(), wp = proc.wobblePhase.load();
    const bool present = mo > 0.002f || mi > 0.002f;

    if (simple)
    {
        meterInSimple.push(mi);
        meterOutSimple.push(mo);
        reelsSimple.tick(act, wp, present);
    }
    else
    {
        meterInFull.push(mi);
        meterOutFull.push(mo);
        reelsFull.tick(act, wp, present);
        for (auto& p : panels) p->refresh();
        for (auto& p : deckPanels) p->refresh();
    }

    // preset/AB/undo state
    const auto name = proc.presets.getCurrentName();
    if (name != lastPresetName)
    {
        lastPresetName = name;
        presetBtn.setButtonText(name);
    }
    const bool isB = proc.presets.isB();
    const juce::String abText = isB ? "B" : "A";
    if (abBtn.getButtonText() != abText) abBtn.setButtonText(abText);
    const juce::String cpText = isB ? "B > A" : "A > B";
    if (copyBtn.getButtonText() != cpText) copyBtn.setButtonText(cpText);
    abBtn.setToggleState(isB, juce::dontSendNotification);
    undoBtn.setEnabled(proc.undo.canUndo());
    redoBtn.setEnabled(proc.undo.canRedo());
}

//==============================================================================
void RetroBoxEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& entries = proc.presets.getEntries();
    const int cur = proc.presets.getCurrentIndex();

    for (auto& cat : proc.presets.getCategories())
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) entries.size(); ++i)
            if (entries[(size_t) i].category == cat)
                sub.addItem(i + 1, entries[(size_t) i].name, true, i == cur);
        menu.addSubMenu(cat, sub);
    }
    menu.addSeparator();
    menu.addItem(100000, "Initialise (reset all)");

    juce::Component::SafePointer<RetroBoxEditor> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetBtn),
                       [safe](int result)
                       {
                           if (safe.getComponent() == nullptr || result == 0) return;
                           if (result == 100000) safe->proc.presets.initialise();
                           else safe->proc.presets.load(result - 1);
                       });
}

void RetroBoxEditor::savePreset()
{
    auto* aw = new juce::AlertWindow("Save Preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
    aw->addTextEditor("name", proc.presets.getCurrentName());
    aw->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));

    juce::Component::SafePointer<RetroBoxEditor> safe(this);
    aw->enterModalState(true,
        juce::ModalCallbackFunction::create([safe, aw](int result)
        {
            if (result != 1 || safe.getComponent() == nullptr) return;
            const auto n = aw->getTextEditorContents("name").trim();
            if (n.isEmpty()) return;
            if (! safe->proc.presets.saveUser(n))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save failed",
                                                       "Could not write the preset file.");
        }),
        true);
}

//==============================================================================
void RetroBoxEditor::paint(juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    const float sc = W / 960.0f;

    juce::ColourGradient bgGrad(col::bgTop, 0.0f, 0.0f, col::bg, 0.0f, H, false);
    g.setGradientFill(bgGrad);
    g.fillAll();

    // faint scanlines
    g.setColour(juce::Colours::black.withAlpha(0.12f));
    const float step = juce::jmax(2.0f, 3.0f * sc);
    for (float y = 0.0f; y < H; y += step)
        g.fillRect(0.0f, y, W, juce::jmax(0.5f, step * 0.33f));

    // top bar
    const float topH = 52.0f * sc;
    g.setColour(col::bg.darker(0.4f).withAlpha(0.85f));
    g.fillRect(0.0f, 0.0f, W, topH);
    g.setColour(col::edge);
    g.drawHorizontalLine((int) topH, 0.0f, W);

    // logo
    g.setColour(col::text);
    g.setFont(makeFont(22.0f * sc, true).withExtraKerningFactor(0.14f));
    g.drawText("RETRO BOX", juce::Rectangle<float>(16.0f * sc, 6.0f * sc, 160.0f * sc, 30.0f * sc).toNearestInt(),
               juce::Justification::centredLeft, false);
    const float bw = 18.0f * sc, bh = 3.0f * sc, by = 38.0f * sc;
    g.setColour(col::red);   g.fillRect(16.0f * sc, by, bw, bh);
    g.setColour(col::amber); g.fillRect(16.0f * sc + bw + 2.0f * sc, by, bw, bh);
    g.setColour(col::teal);  g.fillRect(16.0f * sc + (bw + 2.0f * sc) * 2.0f, by, bw, bh);

    // status line
    g.setColour(col::bg.darker(0.5f));
    g.fillRect(statusArea);
    g.setColour(col::edge);
    g.drawHorizontalLine(statusArea.getY(), 0.0f, W);
    g.setColour(statusText == defaultStatus ? col::textDim : col::amber);
    g.setFont(makeFont(juce::jmax(9.0f, 12.0f * sc)));
    g.drawText(statusText, statusArea.reduced((int) (12.0f * sc), 0), juce::Justification::centredLeft, true);

    // bottom strip backing (full view)
    if (! simple)
    {
        auto strip = juce::Rectangle<float>(12.0f * sc, H - 30.0f * sc - 112.0f * sc - 2.0f * sc, W - 24.0f * sc, 112.0f * sc);
        g.setColour(col::panel);
        g.fillRoundedRectangle(strip, 8.0f * sc);
        g.setColour(col::edge);
        g.drawRoundedRectangle(strip.reduced(0.5f), 8.0f * sc, 1.0f);
    }
}

void RetroBoxEditor::resized()
{
    const float sc = (float) getWidth() / 960.0f;
    auto S = [sc](float v) { return juce::roundToInt(v * sc); };

    // top bar
    const int topH = S(52.0f);
    const int bh = S(30.0f), by = (topH - bh) / 2;
    int x = S(190.0f);
    prevBtn.setBounds(x, by, S(28.0f), bh);   x += S(32.0f);
    presetBtn.setBounds(x, by, S(210.0f), bh); x += S(214.0f);
    nextBtn.setBounds(x, by, S(28.0f), bh);   x += S(36.0f);
    saveBtn.setBounds(x, by, S(58.0f), bh);

    int rx = getWidth() - S(14.0f);
    viewBtn.setBounds(rx - S(96.0f), by, S(96.0f), bh);   rx -= S(106.0f);
    deckBtn.setBounds(rx - S(70.0f), by, S(70.0f), bh);   rx -= S(78.0f);
    redoBtn.setBounds(rx - S(54.0f), by, S(54.0f), bh);   rx -= S(58.0f);
    undoBtn.setBounds(rx - S(54.0f), by, S(54.0f), bh);   rx -= S(68.0f);
    copyBtn.setBounds(rx - S(58.0f), by, S(58.0f), bh);   rx -= S(62.0f);
    abBtn.setBounds(rx - S(38.0f), by, S(38.0f), bh);

    // status
    statusArea = juce::Rectangle<int>(0, getHeight() - S(26.0f), getWidth(), S(26.0f));

    auto content = juce::Rectangle<int>(S(12.0f), topH + S(8.0f), getWidth() - S(24.0f),
                                        statusArea.getY() - topH - S(14.0f));
    const int gap = S(10.0f);

    // full view
    {
        auto area = content;
        auto strip = area.removeFromBottom(S(112.0f));
        area.removeFromBottom(gap);

        const int pw = (area.getWidth() - gap * 2) / 3;
        const int ph = (area.getHeight() - gap) / 2;
        for (int i = 0; i < (int) panels.size(); ++i)
            panels[(size_t) i]->setBounds(area.getX() + (i % 3) * (pw + gap), area.getY() + (i / 3) * (ph + gap), pw, ph);
        const int dw = (area.getWidth() - gap) / 2;
        for (int i = 0; i < (int) deckPanels.size(); ++i)
            deckPanels[(size_t) i]->setBounds(area.getX() + i * (dw + gap), area.getY(), dw, area.getHeight());

        strip = strip.reduced(S(10.0f), S(6.0f));
        reelsFull.setBounds(strip.removeFromLeft(S(150.0f)));
        strip.removeFromLeft(S(8.0f));
        meterInFull.setBounds(strip.removeFromLeft(S(12.0f)).reduced(0, S(4.0f)));
        meterOutFull.setBounds(strip.removeFromRight(S(12.0f)).reduced(0, S(4.0f)));
        strip.reduce(S(6.0f), 0);
        ParamKnob* ks[6] = { kIn.get(), kMagnitude.get(), kFlux.get(), kFluxRate.get(), kMix.get(), kOut.get() };
        const int kw = strip.getWidth() / 6;
        for (int i = 0; i < 6; ++i)
            ks[i]->setBounds(strip.getX() + i * kw, strip.getY(), kw, strip.getHeight());
    }

    // simple view
    {
        auto area = content;
        meterInSimple.setBounds(area.removeFromLeft(S(16.0f)).reduced(0, S(10.0f)));
        meterOutSimple.setBounds(area.removeFromRight(S(16.0f)).reduced(0, S(10.0f)));
        area.reduce(S(14.0f), S(4.0f));

        reelsSimple.setBounds(area.removeFromTop(juce::roundToInt((float) area.getHeight() * 0.46f)));
        area.removeFromTop(S(8.0f));

        ParamKnob* ks[7] = { sMix.get(), sVhs[0].get(), sVhs[1].get(), sVhs[2].get(), sVhs[3].get(), sVhs[4].get(), sOut.get() };
        const float wts[7] = { 1.0f, 1.4f, 1.4f, 1.4f, 1.4f, 1.4f, 1.0f };
        const float total = 9.0f;
        float fx = (float) area.getX();
        for (int i = 0; i < 7; ++i)
        {
            const float cw = (float) area.getWidth() * wts[i] / total;
            ks[i]->setBounds(juce::Rectangle<float>(fx, (float) area.getY(), cw, (float) area.getHeight()).toNearestInt());
            fx += cw;
        }
    }
}
