#include "PluginEditor.h"

using namespace vaui;
using namespace va;

static constexpr int kW = 1100, kH = 740;

class VaLeadEditor::Builder
{
public:
    Builder(Page& pg, VaLeadProcessor& p) : page(pg), proc(p) {}
    Panel* panel(const juce::String& title, juce::Rectangle<int> r, juce::Colour c = col::accent)
    {
        auto* x = new Panel(title, c); x->setBounds(r); add(x); return x;
    }
    Knob* knob(const juce::String& id, const juce::String& label, int x, int y, juce::Colour c = col::accent, int w = 54, int h = 68)
    {
        auto* k = new Knob(proc, id, label); k->setAccent(c); k->setBounds(x, y, w, h); add(k); return k;
    }
    Combo* combo(const juce::String& id, const juce::String& label, int x, int y, int w, int h = 36)
    {
        auto* c = new Combo(proc, id, label); c->setBounds(x, y, w, h); add(c); return c;
    }
    Led* led(const juce::String& id, const juce::String& label, int x, int y, int w = 80, int h = 22)
    {
        auto* l = new Led(proc, id, label); l->setBounds(x, y, w, h); add(l); return l;
    }
    template <typename T> T* place(T* c, juce::Rectangle<int> r) { c->setBounds(r); add(c); return c; }
    void label(const juce::String& text, juce::Rectangle<int> r, juce::Colour c = col::dim, float size = 11.f, juce::Justification j = juce::Justification::centredLeft)
    {
        auto* l = new juce::Label({}, text); l->setBounds(r); l->setColour(juce::Label::textColourId, c); l->setFont(juce::FontOptions(size)); l->setJustificationType(j); l->setInterceptsMouseClicks(false, false); add(l);
    }
private:
    void add(juce::Component* c) { page.owned.emplace_back(c); page.addAndMakeVisible(c); }
    Page& page; VaLeadProcessor& proc;
};

// ---------------------------------------------------------------------------------------------- pages
void VaLeadEditor::buildSoundPage(Page& pg)
{
    Builder b(pg, proc);
    const juce::Rectangle<int> oscRect(0, 0, 1084, 332);
    b.panel("Oscillators", oscRect, col::accent);
    const char* oid[4] = { "a1", "a2", "b1", "b2" };
    const char* onm[4] = { "A1", "A2", "B1", "B2" };
    for (int o = 0; o < 4; ++o)
    {
        const int y = 28 + o * 72 + (o >= 2 ? 6 : 0);
        const juce::String id = oid[o];
        if (o == 2) { /* separator drawn by panel gap */ }
        b.label(onm[o], { 14, y + 2, 40, 18 }, o < 2 ? col::accent : col::accent2, 15.f);
        b.combo(id + "_wave", {}, 14, y + 22, 78, 24);
        b.combo(id + "_retrig", {}, 14, y + 47, 78, 22);
        int x = 100;
        const auto c = o < 2 ? col::accent : col::accent2;
        const char* ids[10] = { "_oct", "_semi", "_fine", "_phase", "_pw", "_uni", "_det", "_spread", "_lvl", "_pan" };
        const char* lbl[10] = { "Octave", "Semi", "Fine", "Phase", "PW", "Unison", "Detune", "Stereo", "Level", "Pan" };
        for (int k = 0; k < 10; ++k) { b.knob(id + ids[k], lbl[k], x, y, c, 56, 68); x += 58; }
    }
    // part strips
    for (int part = 0; part < 2; ++part)
    {
        const juce::String pid = part == 0 ? "pa" : "pb";
        const int y = 28 + part * 150 + (part ? 6 : 0);
        const int x0 = 700;
        const auto c = part == 0 ? col::accent : col::accent2;
        b.label(part == 0 ? "PART A" : "PART B", { x0, y, 100, 16 }, c, 12.f);
        b.knob(pid + "_vol", "Volume", x0, y + 16, c, 56, 68);
        b.knob(pid + "_pan", "Pan", x0 + 58, y + 16, c, 56, 68);
        b.knob(pid + "_xamt", "Cross Amt", x0 + 116, y + 16, c, 56, 68);
        b.combo(pid + "_xmode", "Cross Mod (2nd osc > 1st)", x0, y + 88, 172, 36);
    }
    // oscillator tips
    b.label("Retrig: Free keeps phase, Retrig restarts at Phase, Random starts anywhere.", { 884, 28, 190, 60 }, col::dim, 10.5f, juce::Justification::topLeft);
    b.label("Cross mod: the second oscillator in each part modulates the first (FM, Ring, Sync, AM).", { 884, 90, 190, 60 }, col::dim, 10.5f, juce::Justification::topLeft);
    b.label("Unison: up to 8 detuned voices per oscillator, spread across the stereo field.", { 884, 152, 190, 60 }, col::dim, 10.5f, juce::Justification::topLeft);

    // filters
    const int fy = 340;
    b.panel("Filters", { 0, fy, 660, 200 }, col::accent3);
    for (int f = 0; f < 2; ++f)
    {
        const juce::String id = f == 0 ? "f1" : "f2";
        const int x0 = 12 + f * 224;
        b.label(f == 0 ? "FILTER 1" : "FILTER 2", { x0, fy + 26, 100, 16 }, col::accent3, 12.f);
        b.combo(id + "_type", {}, x0 + 72, fy + 24, 100, 22);
        const char* ids[6] = { "_cut", "_res", "_drive", "_key", "_env", "_vel" };
        const char* lbl[6] = { "Cutoff", "Reso", "Drive", "Key Trk", "Env Amt", "Velocity" };
        for (int k = 0; k < 6; ++k) b.knob(id + ids[k], lbl[k], x0 + (k % 3) * 70, fy + 54 + (k / 3) * 70, col::accent3, 56, 68);
    }
    b.combo("filtroute", "Routing", 470, fy + 26, 180, 36);
    b.label("Split: part A > filter 1, part B > filter 2. Serial: both parts > filter 1 > filter 2. Dual: both parts into both filters.", { 470, fy + 70, 180, 90 }, col::dim, 10.5f, juce::Justification::topLeft);
    b.place(new FilterView(proc), { 668, fy, 214, 200 });

    b.panel("Voice", { 890, fy, 194, 200 }, col::accent2);
    b.combo("mode", "Mode", 900, fy + 26, 86, 36);
    b.combo("portamode", "Glide Mode", 992, fy + 26, 86, 36);
    b.knob("voices", "Voices", 898, fy + 66, col::accent2, 56, 68);
    b.knob("porta", "Glide", 954, fy + 66, col::accent2, 56, 68);
    b.knob("bend", "Bend", 1010, fy + 66, col::accent2, 56, 68);
    b.knob("tune", "Tune", 898, fy + 128, col::accent2, 56, 68);
    b.knob("drift", "Drift", 954, fy + 128, col::accent2, 56, 68);
}

void VaLeadEditor::buildModPage(Page& pg)
{
    Builder b(pg, proc);
    const juce::Colour ecol[4] = { col::accent, col::accent3, col::accent2, juce::Colour(0xffb58cff) };
    const char* eid[4] = { "amp", "m1", "m2", "m3" };
    const char* ename[4] = { "Amp Envelope", "Mod Envelope 1", "Mod Envelope 2", "Mod Envelope 3" };
    for (int e = 0; e < 4; ++e)
    {
        const int x = e * 273;
        b.panel(ename[e], { x, 0, 265, 186 }, ecol[e]);
        b.place(new EnvView(proc, e, ecol[e]), { x + 10, 26, 245, 62 });
        const juce::String id = eid[e];
        const char* ids[5] = { "_a", "_d", "_s", "_r", "_vel" }; const char* lbl[5] = { "Attack", "Decay", "Sustain", "Release", "Vel Sens" };
        const int count = e == 0 ? 5 : 4, step = e == 0 ? 49 : 61, kw = e == 0 ? 49 : 58;
        for (int k = 0; k < count; ++k) b.knob(id + ids[k], lbl[k], x + 10 + k * step, 92, ecol[e], kw, 68);
        b.label(e == 0 ? "Shapes the volume of every note" : "Source in the mod matrix; Env Amt on filters", { x + 10, 164, 245, 16 }, col::dim, 10.f);
    }

    const int ly = 194;
    for (int l = 0; l < 3; ++l)
    {
        const int x = l * 364;
        const juce::String id = "l" + juce::String(l + 1);
        b.panel("LFO " + juce::String(l + 1), { x, ly, 356, 150 }, col::accent3);
        b.place(new LfoView(proc, l), { x + 10, ly + 26, 110, 56 });
        b.combo(id + "_shape", "Shape", x + 128, ly + 22, 108, 36);
        b.combo(id + "_sync", "Tempo Sync", x + 244, ly + 22, 102, 36);
        b.led(id + "_retrig", "Key retrig", x + 8, ly + 88, 100, 20);
        b.knob(id + "_rate", "Rate", x + 120, ly + 78, col::accent3, 56, 68);
        b.knob(id + "_phase", "Phase", x + 182, ly + 78, col::accent3, 56, 68);
        b.knob(id + "_fade", "Fade In", x + 244, ly + 78, col::accent3, 56, 68);
        b.label("Sync overrides Rate", { x + 8, ly + 112, 108, 14 }, col::dim, 10.f);
    }

    // matrix
    const int my = 352;
    b.panel("Modulation Matrix", { 0, my, 1084, 176 }, col::accent2);
    for (int half = 0; half < 2; ++half)
    {
        const int x0 = 12 + half * 540;
        b.label("SOURCE", { x0, my + 22, 100, 14 }, col::dim, 10.f);
        b.label("DESTINATION", { x0 + 128, my + 22, 100, 14 }, col::dim, 10.f);
        b.label("AMOUNT", { x0 + 262, my + 22, 100, 14 }, col::dim, 10.f);
        b.label("VIA", { x0 + 430, my + 22, 60, 14 }, col::dim, 10.f);
        for (int r = 0; r < 6; ++r)
        {
            const int s = half * 6 + r;
            const juce::String id = "mm" + juce::String(s + 1);
            const int y = my + 38 + r * 22;
            b.combo(id + "_src", {}, x0, y, 122, 20);
            b.combo(id + "_dst", {}, x0 + 128, y, 128, 20);
            b.place(new AmountBar(proc, id + "_amt"), { x0 + 262, y, 160, 20 });
            b.combo(id + "_via", {}, x0 + 430, y, 98, 20);
        }
    }
}

void VaLeadEditor::buildArpPage(Page& pg)
{
    Builder b(pg, proc);
    b.panel("Arpeggiator", { 0, 0, 1084, 120 }, col::accent);
    b.led("arp_on", "Arp On", 14, 30, 90);
    b.led("arp_hold", "Hold", 14, 58, 90);
    b.combo("arp_mode", "Mode", 112, 26, 120, 36);
    b.combo("arp_rate", "Rate", 242, 26, 90, 36);
    b.knob("arp_oct", "Octaves", 350, 26, col::accent, 58, 68);
    b.knob("arp_gate", "Gate", 414, 26, col::accent, 58, 68);
    b.knob("arp_swing", "Swing", 478, 26, col::accent, 58, 68);
    b.knob("arp_steps", "Steps", 542, 26, col::accent, 58, 68);
    b.knob("arp_hum", "Humanize", 606, 26, col::accent, 58, 68);
    b.label("Plays the keys you hold. Host tempo and transport are followed; with the transport stopped it runs at the project tempo.", { 690, 28, 380, 70 }, col::dim, 11.f, juce::Justification::topLeft);
    b.panel("Pattern", { 0, 128, 1084, 330 }, col::accent2);
    b.place(new StepGrid(proc), { 8, 150, 1068, 300 });
    b.label("Click the STEP row to switch a step on or off. Drag in the TRANSPOSE, VELOCITY and GATE lanes to draw. Right-click a bar to reset it. Gate above 100% ties into the next step. Steps beyond the Steps knob are dimmed and skipped.", { 8, 462, 1068, 40 }, col::dim, 11.f, juce::Justification::topLeft);
}

void VaLeadEditor::buildFxPage(Page& pg)
{
    Builder b(pg, proc);
    const int w4 = 265, gap = 8, h = 256, y2 = 264;
    auto head = [&](const char* title, const char* onId, juce::Rectangle<int> r, juce::Colour c)
    {
        b.panel(title, r, c);
        b.led(onId, "On", r.getRight() - 62, r.getY() + 6, 56, 20);
    };
    // row 1
    head("Distortion", "dist_on", { 0, 0, w4, h }, col::warn);
    b.combo("dist_type", "Type", 12, 28, 110, 36);
    b.knob("dist_drive", "Drive", 12, 74, col::warn, 56, 68); b.knob("dist_tone", "Tone", 74, 74, col::warn, 56, 68); b.knob("dist_mix", "Mix", 136, 74, col::warn, 56, 68);

    head("Phaser", "ph_on", { w4 + gap, 0, w4, h }, col::accent2);
    { int x = w4 + gap + 12;
      b.combo("ph_stages", "Stages", x, 28, 80, 36);
      b.knob("ph_rate", "Rate", x, 74, col::accent2, 56, 68); b.knob("ph_depth", "Depth", x + 62, 74, col::accent2, 56, 68);
      b.knob("ph_fb", "Feedback", x, 148, col::accent2, 56, 68); b.knob("ph_mix", "Mix", x + 62, 148, col::accent2, 56, 68); }

    head("Chorus / Ensemble", "ch_on", { 2 * (w4 + gap), 0, w4, h }, col::accent);
    { int x = 2 * (w4 + gap) + 12;
      b.combo("ch_mode", "Mode", x, 28, 120, 36);
      b.knob("ch_rate", "Rate", x, 74, col::accent, 56, 68); b.knob("ch_depth", "Depth", x + 62, 74, col::accent, 56, 68);
      b.knob("ch_delay", "Delay", x, 148, col::accent, 56, 68); b.knob("ch_mix", "Mix", x + 62, 148, col::accent, 56, 68); }

    head("EQ", "eq_on", { 3 * (w4 + gap), 0, 1084 - 3 * (w4 + gap), h }, col::accent3);
    { int x = 3 * (w4 + gap) + 12;
      b.knob("eq_low", "Low", x, 40, col::accent3, 56, 68); b.knob("eq_mid", "Mid", x + 62, 40, col::accent3, 56, 68);
      b.knob("eq_midf", "Mid Freq", x + 62, 114, col::accent3, 56, 68); b.knob("eq_high", "High", x + 124, 40, col::accent3, 56, 68); }

    // row 2
    head("Delay", "dl_on", { 0, y2, 440, h - 30 }, col::accent2);
    b.combo("dl_syncl", "Left Sync", 12, y2 + 28, 90, 36); b.combo("dl_syncr", "Right Sync", 110, y2 + 28, 90, 36);
    b.led("dl_ping", "Ping-pong", 214, y2 + 40, 110);
    b.knob("dl_timel", "Time L", 12, y2 + 74, col::accent2, 56, 68); b.knob("dl_timer", "Time R", 74, y2 + 74, col::accent2, 56, 68);
    b.knob("dl_fb", "Feedback", 136, y2 + 74, col::accent2, 56, 68); b.knob("dl_lp", "Tone", 198, y2 + 74, col::accent2, 56, 68); b.knob("dl_mix", "Mix", 260, y2 + 74, col::accent2, 56, 68);
    b.label("Sync set to Free uses the Time knobs in ms.", { 12, y2 + 150, 300, 16 }, col::dim, 10.f);

    head("Reverb", "rv_on", { 448, y2, 340, h - 30 }, col::accent);
    { int x = 460;
      b.knob("rv_size", "Size", x, y2 + 30, col::accent, 56, 68); b.knob("rv_damp", "Damping", x + 62, y2 + 30, col::accent, 56, 68); b.knob("rv_width", "Width", x + 124, y2 + 30, col::accent, 56, 68);
      b.knob("rv_pre", "Pre-delay", x + 186, y2 + 30, col::accent, 56, 68); b.knob("rv_mix", "Mix", x, y2 + 104, col::accent, 56, 68); }

    head("Compressor", "cp_on", { 796, y2, 288, h - 30 }, col::accent3);
    { int x = 808;
      b.knob("cp_thr", "Threshold", x, y2 + 30, col::accent3, 56, 68); b.knob("cp_ratio", "Ratio", x + 62, y2 + 30, col::accent3, 56, 68); b.knob("cp_makeup", "Makeup", x + 124, y2 + 30, col::accent3, 56, 68);
      b.knob("cp_att", "Attack", x, y2 + 104, col::accent3, 56, 68); b.knob("cp_rel", "Release", x + 62, y2 + 104, col::accent3, 56, 68); }
    b.label("Signal path: Distortion > Phaser > Chorus > EQ > Delay > Reverb > Compressor > Limiter", { 0, 494, 1084, 20 }, col::dim, 11.f, juce::Justification::centred);
}

// ---------------------------------------------------------------------------------------------- editor
VaLeadEditor::VaLeadEditor(VaLeadProcessor& p)
    : AudioProcessorEditor(&p), proc(p), keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel(&laf);
    addAndMakeVisible(content);
    content.setSize(kW, kH);

    const char* names[4] = { "SOUND", "MOD", "ARP", "FX" };
    for (int i = 0; i < 4; ++i)
    {
        auto* t = tabs.add(new juce::TextButton(names[i]));
        t->setClickingTogglesState(true);
        t->setRadioGroupId(7);
        t->onClick = [this, i] { showTab(i); };
        content.addAndMakeVisible(t);
    }
    for (Page* pg : { &soundPage, &modPage, &arpPage, &fxPage }) content.addChildComponent(pg);
    buildSoundPage(soundPage); buildModPage(modPage); buildArpPage(arpPage); buildFxPage(fxPage);

    presetButton.setButtonText(proc.getPresetName());
    presetButton.onClick = [this] { showPresetMenu(); };
    prevButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { askSavePreset(); };
    for (auto* b : { &presetButton, &prevButton, &nextButton, &saveButton }) content.addAndMakeVisible(b);

    masterKnob = std::make_unique<Knob>(proc, "gain", "Master");
    content.addAndMakeVisible(*masterKnob);
    scope = std::make_unique<ScopeView>(proc); content.addAndMakeVisible(*scope);
    meter = std::make_unique<MeterView>(proc); content.addAndMakeVisible(*meter);
    keyboard.setKeyWidth(26.f);
    keyboard.setAvailableRange(24, 108);
    keyboard.setLowestVisibleKey(36);
    keyboard.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, col::accent.withAlpha(0.8f));
    keyboard.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::accent.withAlpha(0.3f));
    content.addAndMakeVisible(keyboard);
    logo.setText("VA LEAD", juce::dontSendNotification); logo.setFont(juce::FontOptions(30.f, juce::Font::bold)); logo.setColour(juce::Label::textColourId, col::accent); logo.setInterceptsMouseClicks(false, false);
    tagline.setText("VIRTUAL ANALOG SYNTHESIZER", juce::dontSendNotification); tagline.setFont(juce::FontOptions(10.5f, juce::Font::bold)); tagline.setColour(juce::Label::textColourId, col::dim); tagline.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(logo); content.addAndMakeVisible(tagline);
    voiceLabel.setColour(juce::Label::textColourId, col::dim); voiceLabel.setFont(juce::FontOptions(11.f)); voiceLabel.setJustificationType(juce::Justification::centredRight);
    content.addAndMakeVisible(voiceLabel);

    tabs[0]->setToggleState(true, juce::dontSendNotification);
    showTab(0);

    constrainer.setFixedAspectRatio((double) kW / (double) kH);
    constrainer.setSizeLimits(kW / 2, kH / 2, kW * 2, kH * 2);
    setConstrainer(&constrainer);
    setResizable(true, true);
    setSize(kW, kH);
    proc.addChangeListener(this);
    startTimerHz(10);
}

VaLeadEditor::~VaLeadEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void VaLeadEditor::paint(juce::Graphics& g) { g.fillAll(col::bg); }

void VaLeadEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    content.setTransform(juce::AffineTransform::scale(s));
    content.setBounds(0, 0, kW, kH);

    // header
    logo.setBounds(16, 6, 200, 36); tagline.setBounds(18, 38, 220, 16);
    presetButton.setBounds(330, 14, 250, 30);
    prevButton.setBounds(292, 14, 34, 30);
    nextButton.setBounds(584, 14, 34, 30);
    saveButton.setBounds(624, 14, 56, 30);
    scope->setBounds(700, 8, 190, 44);
    meter->setBounds(900, 8, 10, 44);
    masterKnob->setBounds(1010, 0, 70, 58);
    voiceLabel.setBounds(916, 20, 88, 18);
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setBounds(14 + i * 88, 66, 82, 26);
    for (Page* pg : { &soundPage, &modPage, &arpPage, &fxPage }) pg->setBounds(8, 100, 1084, 560);
    keyboard.setBounds(8, 668, 1084, 64);
}

void VaLeadEditor::showTab(int i)
{
    Page* pages[4] = { &soundPage, &modPage, &arpPage, &fxPage };
    for (int k = 0; k < 4; ++k) pages[k]->setVisible(k == i);
}

void VaLeadEditor::timerCallback()
{
    voiceLabel.setText(juce::String(proc.getEngine().activeVoices()) + " voices", juce::dontSendNotification);
    if (proc.getEngine().gainReduction() > 0.5f && proc.getValue(va::X_CP_ON) > 0.5f) {}
}

void VaLeadEditor::stepPreset(int dir)
{
    const int n = proc.getNumPrograms();
    if (n == 0) return;
    proc.applyFactoryPreset((proc.getCurrentProgram() + dir + n) % n);
}

void VaLeadEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& ps = va::presets();
    for (const auto& cat : va::presetCategories())
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < ps.size(); ++i)
            if (ps[i].category == cat) sub.addItem(1000 + (int) i, ps[i].name, true, proc.getPresetName() == juce::String(ps[i].name));
        menu.addSubMenu(cat, sub);
    }
    menu.addSeparator();
    auto files = proc.userPresetFiles();
    if (files.isEmpty()) menu.addItem(-1, "User presets (none saved yet)", false);
    else
    {
        juce::PopupMenu user;
        for (int i = 0; i < files.size(); ++i) user.addItem(5000 + i, files[i].getFileNameWithoutExtension());
        menu.addSubMenu("User presets", user);
    }
    menu.addSeparator();
    menu.addItem(2, "Save preset as...");
    menu.addItem(3, "Show preset folder");
    menu.addItem(4, "Initialise patch");
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetButton).withMinimumWidth(220),
        [this, files](int r)
        {
            if (r >= 5000) proc.loadUserPreset(files[r - 5000]);
            else if (r >= 1000) proc.applyFactoryPreset(r - 1000);
            else if (r == 2) askSavePreset();
            else if (r == 3) { auto d = VaLeadProcessor::userPresetDirectory(); d.createDirectory(); d.revealToUser(); }
            else if (r == 4) proc.applyFactoryPreset(0);
        });
}

void VaLeadEditor::askSavePreset()
{
    auto* w = new juce::AlertWindow("Save preset", "Name your preset. It is stored in Documents/VA Lead/Presets.", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", proc.getPresetName());
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<VaLeadEditor> safe(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w](int r) { if (r == 1 && safe != nullptr) safe->proc.saveUserPreset(w->getTextEditorContents("name")); }), true);
}
