#include "UI/PluginEditor.h"

namespace dsl::ui
{
namespace
{
constexpr int kWidth = 1040, kHeight = 660;

float gainToDb(float g) { return g > 1.0e-6f ? 20.0f * std::log10(g) : -120.0f; }

juce::String noteName(int n) { return juce::MidiMessage::getMidiNoteName(juce::jlimit(0, 127, n), true, true, 3); }

void drawPanel(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r.toFloat(), 6.0f);
    g.setColour(colours::outline);
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 6.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour(colours::dim);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(title.toUpperCase(), r.reduced(12, 6).removeFromTop(14), juce::Justification::left);
    }
}

// Knobs in the slot panel, in display order.
const int kSlotKnobParams[] = { S_TUNE, S_DECAY, S_PUNCH, S_SWEEP, S_TONE, S_CLICK, S_NOISE, S_DRIVE, S_LEVEL, S_PAN, S_NOTE };

juce::String knobLabel(int model, int p)
{
    // a few controls mean something more specific on some models
    if (p == S_NOISE && (model == M_SNARE808 || model == M_SNARE909)) return "Snappy";
    if (p == S_PUNCH && model == M_CLAP) return "Claps";
    if (p == S_SWEEP && model == M_CLAP) return "Spread";
    if (p == S_PUNCH && (model == M_COWBELL || model == M_HAT)) return "Attack";
    if (p == S_TONE && model == M_LOGDRUM) return "Hollow";
    return slotKnobNames()[(size_t) p];
}

juce::String knobTip(int p)
{
    switch (p)
    {
        case S_TUNE: return "Pitch in semitones. Kicks and log drums sit at 50 Hz and 98 Hz (G2) at 0.";
        case S_DECAY: return "How long the hit rings, to -60 dB.";
        case S_PUNCH: return "How far the pitch drops at the start of the hit (claps: how many claps).";
        case S_SWEEP: return "How fast the pitch drop settles (claps: the gap between claps).";
        case S_TONE: return "Darker to the left, brighter and more harmonics to the right.";
        case S_CLICK: return "Level of the attack transient: beater click, stick or snap.";
        case S_NOISE: return "Noise layer: snare wires, breath, hat sizzle.";
        case S_DRIVE: return "Saturation on this voice.";
        case S_LEVEL: return "Slot level.";
        case S_PAN: return "Slot pan.";
        case S_NOTE: return "MIDI note that plays this slot. Live's C1 (36) is the first Drum Rack pad.";
        default: return {};
    }
}
} // namespace

// ---------------------------------------------------------------- Knob
Knob::Knob(DrumSynthLabProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour) : proc(p)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 15);
    addAndMakeVisible(slider);
    name.setJustificationType(juce::Justification::centred);
    name.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    name.setColour(juce::Label::textColourId, colours::text);
    name.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(name);
    rebind(paramIndex, label, colour);
}

void Knob::rebind(int paramIndex, const juce::String& label, juce::Colour colour)
{
    att.reset();
    att = std::make_unique<SliderAtt>(proc.apvts, paramDefs()[(size_t) paramIndex].id, slider);
    name.setText(label, juce::dontSendNotification);
    slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
    slider.setDoubleClickReturnValue(true, paramDefs()[(size_t) paramIndex].def);
    repaint();
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(15));
    slider.setBounds(r);
}

// ---------------------------------------------------------------- PadRow
juce::Rectangle<float> PadRow::padBounds(int s) const
{
    const float gap = 8.0f;
    const float w = ((float) getWidth() - gap * (kNumSlots - 1)) / kNumSlots;
    return { (float) s * (w + gap), 0.0f, w, (float) getHeight() };
}

void PadRow::paint(juce::Graphics& g)
{
    const int chrom = (int) proc.value(globalParam(G_CHROMATIC)) - 1;
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto r = padBounds(s).reduced(0.5f);
        const auto c = colours::band(s);
        const int model = juce::jlimit(0, kNumModels - 1, (int) proc.value(slotParam(s, S_MODEL)));
        g.setColour(colours::panelHi.interpolatedWith(c, 0.10f + 0.55f * glow[(size_t) s]));
        g.fillRoundedRectangle(r, 7.0f);
        g.setColour(s == selected ? c : colours::outline);
        g.drawRoundedRectangle(r, 7.0f, s == selected ? 2.0f : 1.0f);

        auto inner = r.reduced(10.0f, 8.0f);
        g.setColour(c);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(juce::String(s + 1), inner.removeFromTop(14.0f), juce::Justification::left);
        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
        g.drawFittedText(juce::String(modelShortNames()[(size_t) model]), inner.removeFromTop(inner.getHeight() - 16.0f).toNearestInt(), juce::Justification::centred, 2);
        g.setColour(colours::text.withAlpha(0.75f));
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        juce::String foot = noteName((int) proc.value(slotParam(s, S_NOTE)));
        if (s == chrom) foot += "  + keys";
        const int choke = (int) proc.value(slotParam(s, S_CHOKE));
        if (choke > 0) foot += "  choke " + juce::String::charToString((juce::juce_wchar) ('A' + choke - 1));
        g.drawText(foot, inner.toNearestInt(), juce::Justification::centred);
    }
}

void PadRow::mouseDown(const juce::MouseEvent& e)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        const auto r = padBounds(s);
        if (!r.contains(e.position)) continue;
        const float vel = juce::jlimit(0.3f, 1.0f, 1.0f - 0.7f * (e.position.y - r.getY()) / r.getHeight());
        proc.triggerFromUi(s, vel);
        selected = s;
        if (onSelect) onSelect(s);
        repaint();
        return;
    }
}

void PadRow::tick()
{
    bool dirty = false;
    for (int s = 0; s < kNumSlots; ++s)
    {
        const float a = juce::jlimit(0.0f, 1.0f, proc.getSynth().slotActivity(s) * 1.5f);
        const float next = std::max(a, glow[(size_t) s] * 0.82f);
        if (std::abs(next - glow[(size_t) s]) > 0.004f) { glow[(size_t) s] = next; dirty = true; }
    }
    if (dirty) repaint();
}

// ---------------------------------------------------------------- WaveView
void WaveView::refresh(int slot)
{
    std::vector<float> v(kNumSlotParams);
    for (int k = 0; k < kNumSlotParams; ++k) v[(size_t) k] = proc.value(slotParam(slot, k));
    if (slot == shownSlot && v == shownValues) return;
    shownSlot = slot;
    shownValues = v;

    const auto all = proc.currentValues();
    const float sr = 22050.0f;
    seconds = juce::jlimit(0.25f, 3.0f, v[S_DECAY] * 0.0011f + 0.08f);
    wave.assign((size_t) (seconds * sr), 0.0f);
    DrumSynth::renderPreview(all.data(), slot, sr, wave.data(), (int) wave.size());

    // pitch at the start and once it settles, from the voice's own model
    const int model = juce::jlimit(0, kNumModels - 1, (int) v[S_MODEL]);
    const float base = modelBaseHz(model) * std::pow(2.0f, v[S_TUNE] / 12.0f);
    const float punch = v[S_PUNCH] * 0.01f;
    float depth = 0.0f;
    switch (model)
    {
        case M_KICK: depth = 7.0f; break;
        case M_KICK808: depth = 1.2f; break;
        case M_KICK909: depth = 10.0f; break;
        case M_SNARE808: depth = 0.5f; break;
        case M_SNARE909: depth = 1.5f; break;
        case M_TOM: depth = 1.0f; break;
        case M_CLAVE: depth = 0.3f; break;
        case M_LOGDRUM: depth = 0.8f; break;
        default: depth = 0.0f; break;
    }
    const bool pitched = model != M_CLAP && model != M_HAT;
    startHz = pitched ? base * (1.0f + punch * depth) : 0.0f;
    endHz = pitched ? base : 0.0f;
    repaint();
}

void WaveView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::bg);
    g.fillRoundedRectangle(r, 5.0f);
    if (wave.empty()) return;
    const auto c = colours::band(shownSlot);
    auto plot = r.reduced(8.0f, 10.0f).withTrimmedBottom(16.0f);
    const float mid = plot.getCentreY(), half = plot.getHeight() * 0.5f;
    float peak = 1.0e-6f;
    for (float x : wave) peak = std::max(peak, std::abs(x));
    const float scale = 0.95f / peak;

    g.setColour(colours::outline);
    g.drawHorizontalLine((int) mid, plot.getX(), plot.getRight());
    const int cols = (int) plot.getWidth();
    juce::Path fill;
    const size_t n = wave.size();
    for (int x = 0; x < cols; ++x)
    {
        const size_t a = (size_t) ((double) x / cols * (double) n), b = std::max(a + 1, (size_t) ((double) (x + 1) / cols * (double) n));
        float lo = 0, hi = 0;
        for (size_t i = a; i < b && i < n; ++i) { lo = std::min(lo, wave[i]); hi = std::max(hi, wave[i]); }
        const float px = plot.getX() + (float) x;
        g.setColour(c.withAlpha(0.85f));
        g.drawVerticalLine((int) px, mid - hi * scale * half, mid - lo * scale * half + 1.0f);
    }

    // time axis
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(10.5f)));
    const float step = seconds > 1.5f ? 0.5f : (seconds > 0.6f ? 0.2f : 0.1f);
    for (float t = step; t < seconds; t += step)
    {
        const float x = plot.getX() + t / seconds * plot.getWidth();
        g.drawVerticalLine((int) x, plot.getBottom(), plot.getBottom() + 3.0f);
        g.drawText(juce::String((int) std::round(t * 1000.0f)) + " ms", juce::Rectangle<float>(x - 30, plot.getBottom() + 3.0f, 60, 12), juce::Justification::centred);
    }
    if (startHz > 0)
    {
        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        juce::String s = startHz > endHz * 1.02f ? juce::String((int) std::round(startHz)) + " Hz to " + juce::String((int) std::round(endHz)) + " Hz"
                                                 : juce::String((int) std::round(endHz)) + " Hz";
        const int midi = (int) std::round(69.0 + 12.0 * std::log2(endHz / 440.0));
        if (midi >= 0 && midi < 128) s += "  (" + noteName(midi) + ")";
        g.drawText(s, r.reduced(12.0f, 8.0f).removeFromTop(14.0f), juce::Justification::right);
    }
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(10.5f)));
    g.drawText("Click to play", r.reduced(12.0f, 8.0f).removeFromTop(14.0f), juce::Justification::left);
}

// ---------------------------------------------------------------- Meter
void Meter::push(float peak)
{
    level = std::max(peak, level * 0.8f);
    if (peak >= hold) { hold = peak; holdTicks = 40; }
    else if (--holdTicks <= 0) hold *= 0.92f;
    repaint();
}

void Meter::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::bg);
    g.fillRoundedRectangle(r, 3.0f);
    auto toY = [](float lvl) { return (juce::jlimit(-60.0f, 6.0f, gainToDb(lvl)) + 60.0f) / 66.0f; };
    const float v = toY(level);
    g.setColour(v > 60.0f / 66.0f ? juce::Colours::red : colours::band(3));
    g.fillRect(r.withTop(r.getBottom() - v * r.getHeight()).reduced(1.0f, 0.0f));
    g.setColour(colours::text);
    g.fillRect(r.getX(), r.getBottom() - toY(hold) * r.getHeight(), r.getWidth(), 1.5f);
}

// ---------------------------------------------------------------- DragWav
void DragWav::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(dragging ? colours::accent.withAlpha(0.3f) : colours::panelHi);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(colours::accent.withAlpha(0.8f));
    const float dash[] = { 4.0f, 3.0f };
    juce::Path p;
    p.addRoundedRectangle(r, 4.0f);
    juce::Path dashed;
    juce::PathStrokeType(1.0f).createDashedStroke(dashed, p, dash, 2);
    g.fillPath(dashed);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("DRAG WAV", getLocalBounds(), juce::Justification::centred);
}

void DragWav::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    const auto f = proc.writeSlotWav(slot);
    if (!f.existsAsFile()) return;
    dragging = true;
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this, [this] { dragging = false; repaint(); });
}

// ---------------------------------------------------------------- Editor
DrumSynthLabEditor::DrumSynthLabEditor(DrumSynthLabProcessor& p)
    : AudioProcessorEditor(&p), proc(p), pads(p), dragWav(p), wave(p)
{
    setLookAndFeel(&lnf);

    addAndMakeVisible(presetBox);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        const int nf = (int) factoryPresets().size();
        if (id >= 1 && id <= nf) proc.applyFactoryPreset(id - 1);
        else if (id > 1000 && id - 1001 < userFiles.size()) proc.loadUserPreset(userFiles[id - 1001]);
    };
    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton }) addAndMakeVisible(b);
    prevButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { importPreset(); };
    addAndMakeVisible(outMeter);

    addAndMakeVisible(pads);
    pads.onSelect = [this](int s) { selectSlot(s); };

    slotTitle.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    addAndMakeVisible(slotTitle);
    for (auto* l : { &modelLabel, &chokeLabel, &chromaticLabel })
    {
        l->setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        l->setColour(juce::Label::textColourId, colours::dim);
        addAndMakeVisible(l);
    }
    modelLabel.setText("MODEL", juce::dontSendNotification);
    chokeLabel.setText("CHOKE", juce::dontSendNotification);
    chromaticLabel.setText("PLAY ON KEYS", juce::dontSendNotification);
    modelBox.addItemList(juce::StringArray([] { juce::StringArray a; for (auto& s : modelNames()) a.add(s); return a; }()), 1);
    chokeBox.addItemList({ "Off", "A", "B", "C", "D" }, 1);
    {
        juce::StringArray c { "Off" };
        for (int s = 1; s <= kNumSlots; ++s) c.add("Slot " + juce::String(s));
        chromaticBox.addItemList(c, 1);
    }
    for (auto* b : { &modelBox, &chokeBox, &chromaticBox }) addAndMakeVisible(b);
    chokeBox.setTooltip("Slots in the same choke group cut each other off (closed hat stops open hat).");
    chromaticBox.setTooltip("Notes from C3 (60) up play this slot chromatically: 808 basslines, log drum melodies.");
    chromaticAtt = std::make_unique<ComboAtt>(proc.apvts, "chromatic", chromaticBox);

    for (auto* b : { &randomButton, &copyButton, &auditionButton }) addAndMakeVisible(b);
    randomButton.setTooltip("Roll new settings for this slot's sound (keeps model, note, level and pan).");
    randomButton.onClick = [this] { proc.randomizeSlot(selected); proc.triggerFromUi(selected, 0.9f); };
    copyButton.onClick = [this] { showCopyMenu(); };
    auditionButton.onClick = [this] { proc.triggerFromUi(selected, 1.0f); };
    addAndMakeVisible(dragWav);
    dragWav.setTooltip("Drag the selected slot's hit into Live as a WAV sample.");

    for (int p2 : kSlotKnobParams)
    {
        slotKnobs.push_back(std::make_unique<Knob>(proc, slotParam(0, p2), slotKnobNames()[(size_t) p2], colours::band(0)));
        slotKnobs.back()->setTooltip(knobTip(p2));
        addAndMakeVisible(*slotKnobs.back());
    }
    addAndMakeVisible(wave);
    wave.onClick = [this] { proc.triggerFromUi(selected, 1.0f); };

    const auto acc = colours::accent;
    glide = std::make_unique<Knob>(proc, globalParam(G_GLIDE), "Glide", acc);
    velSens = std::make_unique<Knob>(proc, globalParam(G_VELSENS), "Velocity", acc);
    busDrive = std::make_unique<Knob>(proc, globalParam(G_DRIVE), "Drive", acc);
    busComp = std::make_unique<Knob>(proc, globalParam(G_COMP), "Comp", acc);
    output = std::make_unique<Knob>(proc, globalParam(G_OUTPUT), "Output", colours::text);
    glide->setTooltip("Portamento for the chromatic slot. Overlap notes to slide without a new hit.");
    velSens->setTooltip("How much velocity changes level.");
    busDrive->setTooltip("Saturation on the whole kit.");
    busComp->setTooltip("Bus compressor: glues the kit and brings up tails.");
    for (auto* k : { glide.get(), velSens.get(), busDrive.get(), busComp.get(), output.get() }) addAndMakeVisible(k);

    proc.addChangeListener(this);
    refreshPresetBox();
    selectSlot(0);
    setSize(kWidth, kHeight);
    startTimerHz(30);
}

DrumSynthLabEditor::~DrumSynthLabEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void DrumSynthLabEditor::selectSlot(int s)
{
    selected = juce::jlimit(0, kNumSlots - 1, s);
    pads.selected = selected;
    dragWav.slot = selected;
    const auto c = colours::band(selected);
    const int model = juce::jlimit(0, kNumModels - 1, (int) proc.value(slotParam(selected, S_MODEL)));
    modelAtt.reset();
    chokeAtt.reset();
    modelAtt = std::make_unique<ComboAtt>(proc.apvts, paramDefs()[(size_t) slotParam(selected, S_MODEL)].id, modelBox);
    chokeAtt = std::make_unique<ComboAtt>(proc.apvts, paramDefs()[(size_t) slotParam(selected, S_CHOKE)].id, chokeBox);
    for (size_t i = 0; i < slotKnobs.size(); ++i)
        slotKnobs[i]->rebind(slotParam(selected, kSlotKnobParams[i]), knobLabel(model, kSlotKnobParams[i]), c);
    slotTitle.setColour(juce::Label::textColourId, c);
    slotTitle.setText("Slot " + juce::String(selected + 1) + "  " + juce::String(modelNames()[(size_t) model]), juce::dontSendNotification);
    wave.refresh(selected);
    pads.repaint();
    repaint();
}

void DrumSynthLabEditor::timerCallback()
{
    pads.tick();
    outMeter.push(proc.getSynth().outputPeak());
    wave.refresh(selected);
    // the model can change from the box, automation or a preset: keep labels in step
    const int model = juce::jlimit(0, kNumModels - 1, (int) proc.value(slotParam(selected, S_MODEL)));
    const juce::String title = "Slot " + juce::String(selected + 1) + "  " + juce::String(modelNames()[(size_t) model]);
    if (slotTitle.getText() != title)
    {
        slotTitle.setText(title, juce::dontSendNotification);
        for (size_t i = 0; i < slotKnobs.size(); ++i)
            slotKnobs[i]->name.setText(knobLabel(model, kSlotKnobParams[i]), juce::dontSendNotification);
        pads.repaint();
    }
    static int slow = 0;
    if (++slow % 10 == 0) pads.repaint(); // notes, chokes and chromatic slot shown on pads
}

void DrumSynthLabEditor::refreshPresetBox()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& fp = factoryPresets();
    juce::String lastCat;
    for (int i = 0; i < (int) fp.size(); ++i)
    {
        if (fp[(size_t) i].category != lastCat.toStdString())
        {
            lastCat = fp[(size_t) i].category;
            presetBox.addSectionHeading(lastCat);
        }
        presetBox.addItem(fp[(size_t) i].name, i + 1);
    }
    userFiles = proc.userPresetFiles();
    if (!userFiles.isEmpty())
    {
        presetBox.addSectionHeading("User");
        for (int i = 0; i < userFiles.size(); ++i) presetBox.addItem(userFiles[i].getFileNameWithoutExtension(), 1001 + i);
    }
    const auto name = proc.getPresetName();
    for (int i = 0; i < presetBox.getNumItems(); ++i)
        if (presetBox.getItemText(i) == name) { presetBox.setSelectedItemIndex(i, juce::dontSendNotification); return; }
    presetBox.setText(name, juce::dontSendNotification);
}

void DrumSynthLabEditor::stepPreset(int delta)
{
    const int n = presetBox.getNumItems();
    if (n == 0) return;
    int idx = presetBox.getSelectedItemIndex();
    idx = (idx < 0 ? 0 : (idx + delta + n) % n);
    presetBox.setSelectedItemIndex(idx, juce::sendNotification);
}

void DrumSynthLabEditor::savePreset()
{
    auto dir = DrumSynthLabProcessor::userPresetDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save kit", dir.getChildFile(proc.getPresetName() + ".dslkit"), "*.dslkit");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f == juce::File()) return;
                             proc.saveUserPreset(f.withFileExtension("dslkit"));
                             refreshPresetBox();
                         });
}

void DrumSynthLabEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load kit", DrumSynthLabProcessor::userPresetDirectory(), "*.dslkit");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile()) proc.loadUserPreset(f);
                             refreshPresetBox();
                         });
}

void DrumSynthLabEditor::showCopyMenu()
{
    juce::PopupMenu m;
    for (int s = 0; s < kNumSlots; ++s)
        if (s != selected) m.addItem(s + 1, "Slot " + juce::String(s + 1));
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&copyButton), [this](int r)
    {
        if (r <= 0) return;
        proc.copySlot(selected, r - 1);
        selectSlot(r - 1);
    });
}

void DrumSynthLabEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("DRUM SYNTH LAB", 16, 12, 240, 28, juce::Justification::left);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawText("kick designer, 808 / 909 voices and log drums", 228, 16, 300, 20, juce::Justification::left);

    drawPanel(g, slotArea, "");
    drawPanel(g, waveArea, "Waveform and pitch");
    drawPanel(g, playArea, "Playing");
    drawPanel(g, busArea, "Kit bus");
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawFittedText("Each pad plays on its own note. Notes from C3 up play the chosen slot in tune, "
                     "for 808 basslines and log drum melodies. Overlap notes to glide.",
                     hintArea, juce::Justification::topLeft, 5);
}

void DrumSynthLabEditor::resized()
{
    auto r = getLocalBounds().reduced(12);
    auto top = r.removeFromTop(44);
    outMeter.setBounds(top.removeFromRight(22).reduced(0, 4));
    top.removeFromRight(10);
    loadButton.setBounds(top.removeFromRight(62).reduced(0, 6));
    top.removeFromRight(4);
    saveButton.setBounds(top.removeFromRight(62).reduced(0, 6));
    top.removeFromRight(10);
    nextButton.setBounds(top.removeFromRight(30).reduced(0, 6));
    presetBox.setBounds(top.removeFromRight(240).reduced(2, 6));
    prevButton.setBounds(top.removeFromRight(30).reduced(0, 6));

    r.removeFromTop(4);
    padArea = r.removeFromTop(104);
    pads.setBounds(padArea);
    r.removeFromTop(10);

    auto bottom = r.removeFromBottom(150);
    r.removeFromBottom(10);
    slotArea = r.removeFromLeft(620);
    r.removeFromLeft(10);
    waveArea = r;

    // slot panel
    auto s = slotArea.reduced(14, 10);
    auto head = s.removeFromTop(30);
    slotTitle.setBounds(head.removeFromLeft(260));
    auditionButton.setBounds(head.removeFromRight(56).reduced(0, 2));
    head.removeFromRight(6);
    copyButton.setBounds(head.removeFromRight(86).reduced(0, 2));
    head.removeFromRight(6);
    randomButton.setBounds(head.removeFromRight(90).reduced(0, 2));
    s.removeFromTop(6);
    auto row0 = s.removeFromTop(26);
    modelLabel.setBounds(row0.removeFromLeft(50));
    modelBox.setBounds(row0.removeFromLeft(180));
    row0.removeFromLeft(16);
    chokeLabel.setBounds(row0.removeFromLeft(52));
    chokeBox.setBounds(row0.removeFromLeft(70));
    dragWav.setBounds(row0.removeFromRight(110));
    s.removeFromTop(8);
    const int perRow = 6;
    const int kw = s.getWidth() / perRow;
    auto row1 = s.removeFromTop(s.getHeight() / 2);
    auto row2 = s;
    for (size_t i = 0; i < slotKnobs.size(); ++i)
    {
        auto& row = i < perRow ? row1 : row2;
        slotKnobs[i]->setBounds(row.removeFromLeft(kw).reduced(2, 1));
    }

    wave.setBounds(waveArea.reduced(10).withTrimmedTop(18));

    // bottom: playing and bus
    playArea = bottom.removeFromLeft(620);
    bottom.removeFromLeft(10);
    busArea = bottom;
    auto pa = playArea.reduced(14, 10).withTrimmedTop(18);
    auto chrom = pa.removeFromLeft(200);
    chromaticLabel.setBounds(chrom.removeFromTop(18));
    chromaticBox.setBounds(chrom.removeFromTop(28));
    pa.removeFromLeft(10);
    glide->setBounds(pa.removeFromLeft(96));
    velSens->setBounds(pa.removeFromLeft(96));
    pa.removeFromLeft(10);
    hintArea = pa.withTrimmedTop(4);

    auto ba = busArea.reduced(14, 10).withTrimmedTop(18);
    const int bw = ba.getWidth() / 3;
    busDrive->setBounds(ba.removeFromLeft(bw));
    busComp->setBounds(ba.removeFromLeft(bw));
    output->setBounds(ba);
}
} // namespace dsl::ui
