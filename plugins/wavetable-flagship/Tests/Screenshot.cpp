// Renders each page of the Tessera editor to PNG files. Run under a display (xvfb-run on CI).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/Displays.h"
#include "ui/Widgets.h"
#include "ui/Dialogs.h"

using namespace tessera;

static void pump (int ms)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
}

static void renderAudio (TesseraProcessor& p, int blocks, bool withNotes)
{
    juce::AudioBuffer<float> buf (2, 512);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (withNotes && b == 0)
        {
            midi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.8f), 0);
            midi.addEvent (juce::MidiMessage::noteOn (1, 55, 0.7f), 0);
            midi.addEvent (juce::MidiMessage::noteOn (1, 64, 0.7f), 0);
        }
        p.processBlock (buf, midi);
    }
}

template <typename T>
static T* findVisible (juce::Component& root, std::function<bool (T&)> pred = {})
{
    for (auto* c : root.getChildren())
    {
        if (! c->isVisible()) continue;
        if (auto* t = dynamic_cast<T*> (c)) if (! pred || pred (*t)) return t;
        if (auto* r = findVisible<T> (*c, pred)) return r;
    }
    return nullptr;
}

static juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> p, bool right = false, int clicks = 1, juce::Point<float> down = { -1.0f, -1.0f })
{
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p,
                             right ? juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier) : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                             1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), down.x < 0 ? p : down, juce::Time::getCurrentTime(), clicks, false);
}

static int failures = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++failures; }

static void save (juce::Component& c, const juce::File& file)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) { juce::PNGImageFormat png; png.writeImageToStream (img, os); }
    std::printf ("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File ("/tmp/tessera-shots");
    dir.createDirectory();

    auto procOwner = std::make_unique<TesseraProcessor>();   // large object: keep it off the stack
    auto& proc = *procOwner;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    proc.getPresetManager().rescan();

    // pick a lively preset if the factory library has one
    {
        const auto& list = proc.getPresetManager().getPresets();
        for (int i = 0; i < (int) list.size(); ++i)
            if (list[(size_t) i].isFactory && list[(size_t) i].category != "Init") { proc.getPresetManager().loadByIndex (i); break; }
    }

    // a few routes so the knobs show modulation
    auto& mm = proc.getModMatrix();
    mm.addRoute (ModSource::Lfo1, PID::oscAPos, 0.6f);
    mm.addRoute (ModSource::Env2, PID::oscAPos, 0.35f);
    mm.addRoute (ModSource::Lfo2, PID::flt1Cutoff, 0.4f, true);
    mm.addRoute (ModSource::Env2, PID::flt1Cutoff, 0.5f);
    mm.addRoute (ModSource::Macro1, PID::flt1Res, 0.3f);
    mm.addRoute (ModSource::ModWheel, PID::oscBLevel, -0.5f);
    mm.addRoute (ModSource::Velocity, PID::oscALevel, 0.3f);
    mm.addRoute (ModSource::Lfo3, PID::fxChorusDepth, 0.4f);
    proc.setParameterPlain (PID::flt1On, 1.0f);
    proc.setParameterPlain (PID::flt2On, 1.0f);
    proc.setParameterPlain (PID::flt2Type, 5.0f);
    proc.setParameterPlain (PID::oscBOn, 1.0f);
    proc.setParameterPlain (PID::oscCOn, 1.0f);
    proc.setParameterPlain (PID::oscCEngine, 2.0f);
    proc.setParameterPlain (PID::oscAVoices, 5.0f);
    proc.setParameterPlain (PID::subOn, 1.0f);
    proc.setParameterPlain (PID::noiseOn, 1.0f);
    proc.setParameterPlain (PID::oscAWarpMode, 12.0f);
    proc.setParameterPlain (PID::oscAWarpAmt, 0.35f);
    proc.setParameterPlain (PID::fxDistOn, 1.0f);
    proc.setParameterPlain (PID::fxEqOn, 1.0f);
    proc.setParameterPlain (PID::fxEqLowGain, 4.0f);
    proc.setParameterPlain (PID::fxEqMidGain, -5.0f);
    proc.setParameterPlain (PID::fxEqHighGain, 3.0f);
    proc.setParameterPlain (PID::fxChorusOn, 1.0f);
    proc.setParameterPlain (PID::fxCompOn, 1.0f);
    proc.setParameterPlain (PID::fxCompRatio, 6.0f);
    proc.setParameterPlain (PID::fxDelayOn, 1.0f);
    proc.setParameterPlain (PID::fxReverbOn, 1.0f);
    proc.setParameterPlain (PID::arpOn, 1.0f);
    proc.setParameterPlain (PID::lfo1Sync, 0.0f);
    proc.setParameterPlain (PID::lfo1Rate, 1.5f);

    std::unique_ptr<juce::AudioProcessorEditor> editorPtr (proc.createEditor());
    auto* editor = dynamic_cast<TesseraEditor*> (editorPtr.get());
    if (editor == nullptr) { std::printf ("no editor\n"); return 1; }
    editor->setVisible (true);

    auto settle = [&] (int blocks = 40)
    {
        for (int i = 0; i < blocks; ++i) { renderAudio (proc, 1, i == 0 && blocks > 1 && false); editor->tickNow(); }
        pump (50);
        editor->tickNow();
    };

    renderAudio (proc, 1, true);
    for (int i = 0; i < 12; ++i) { renderAudio (proc, 4, false); }
    settle (30);

    // 1. SYNTH + ENV
    editor->showPage (0); editor->selectModTab (1); settle (20);
    save (*editor, dir.getChildFile ("synth-env.png"));
    // 2. SYNTH + LFO
    editor->selectModTab (4); settle (20);
    save (*editor, dir.getChildFile ("synth-lfo.png"));
    editor->selectModTab (12); settle (20);
    save (*editor, dir.getChildFile ("synth-macros.png"));
    // wave 2: spectral warp and growl macros
    {
        const auto& list = proc.getPresetManager().getPresets();
        for (int i = 0; i < (int) list.size(); ++i)
            if (list[(size_t) i].isFactory && list[(size_t) i].name == "Spectral Growler") { proc.getPresetManager().loadByIndex (i); break; }
        renderAudio (proc, 1, true);
        for (int i = 0; i < 12; ++i) renderAudio (proc, 4, false);
        editor->showPage (0); editor->selectModTab (4); settle (20);
        save (*editor, dir.getChildFile ("spectral-growl.png"));
        editor->selectModTab (12); settle (20);
        save (*editor, dir.getChildFile ("growl-macros.png"));
        check (findVisible<juce::TextButton> (*editor, [] (juce::TextButton& b) { return b.getButtonText() == "GROWL"; }) != nullptr, "GROWL button is on the Macros tab");
    }
    // 3. MOD MATRIX
    editor->showPage (1); settle (20);
    save (*editor, dir.getChildFile ("matrix.png"));
    // 4. FX
    editor->showPage (2); settle (20);
    save (*editor, dir.getChildFile ("fx.png"));
    // 5. VOICE / ARP
    editor->showPage (3); settle (20);
    save (*editor, dir.getChildFile ("voice-arp.png"));
    // 6. preset browser
    editor->showPage (0);
    editor->openPresetBrowser (false); settle (10);
    save (*editor, dir.getChildFile ("presets.png"));
    editor->openPresetBrowser (true); settle (10);
    save (*editor, dir.getChildFile ("presets-save.png"));
    editor->closePresetBrowser();
    // help mode
    editor->setHelpMode (true); settle (5);
    save (*editor, dir.getChildFile ("synth-help.png"));
    editor->setHelpMode (false);

    // 150 %
    editor->selectModTab (4);
    editor->setSize (1920, 1230); settle (10);
    save (*editor, dir.getChildFile ("synth-150.png"));
    // 65 %
    editor->setSize (832, 533); settle (10);
    save (*editor, dir.getChildFile ("synth-65.png"));

    // ---- interaction smoke tests ----
    {
        editor->setSize (1280, 820);
        editor->showPage (0); editor->selectModTab (4); settle (5);
        // LFO editor: double-click adds a point, endpoints are fixed
        auto* lv = findVisible<ui::LfoView> (*editor);
        check (lv != nullptr, "LFO view is visible");
        if (lv)
        {
            lv->setGrid (0);
            const int before = (int) proc.getLfoShapes().getShape (0).points.size();
            const auto p = juce::Point<float> ((float) lv->getWidth() * 0.37f, (float) lv->getHeight() * 0.4f);
            lv->mouseDoubleClick (mouseAt (*lv, p, false, 2));
            check ((int) proc.getLfoShapes().getShape (0).points.size() == before + 1, "LFO double-click adds a breakpoint");
            const auto p2 = juce::Point<float> ((float) lv->getWidth() * 0.37f, (float) lv->getHeight() * 0.4f);
            lv->mouseMove (mouseAt (*lv, p2));
            lv->mouseDown (mouseAt (*lv, p2));
            lv->mouseDrag (mouseAt (*lv, p2 + juce::Point<float> (10.0f, -20.0f)));
            lv->mouseUp (mouseAt (*lv, p2));
            lv->mouseDown (mouseAt (*lv, p2 + juce::Point<float> (10.0f, -20.0f), true));
            lv->mouseUp (mouseAt (*lv, p2));
            check ((int) proc.getLfoShapes().getShape (0).points.size() == before, "LFO right-click deletes the point");
        }
        // drop a source on a knob
        auto* knob = findVisible<ui::ModKnob> (*editor, [] (ui::ModKnob& k) { return k.getPid() == PID::oscBPos; });
        check (knob != nullptr, "found Osc B Position knob");
        if (knob)
        {
            const auto n0 = proc.getModMatrix().findSlotsForDest (PID::oscBPos).size();
            juce::DragAndDropTarget::SourceDetails sd ("modsrc:" + juce::String ((int) ModSource::Env3), nullptr, {});
            check (knob->isInterestedInDragSource (sd), "knob accepts a mod source drag");
            knob->itemDropped (sd);
            check (proc.getModMatrix().findSlotsForDest (PID::oscBPos).size() == n0 + 1, "drop creates a route");
            // ring drag changes amount
            auto slots = proc.getModMatrix().findSlotsForDest (PID::oscBPos);
            const float a0 = proc.getModMatrix().getSlot (slots.back()).amount;
            const auto edge = juce::Point<float> ((float) knob->getWidth() * 0.5f, 3.0f);
            knob->mouseDown (mouseAt (*knob, edge));
            knob->mouseDrag (mouseAt (*knob, edge + juce::Point<float> (0.0f, -20.0f), false, 1, edge));
            knob->mouseUp (mouseAt (*knob, edge));
            check (proc.getModMatrix().getSlot (slots.back()).amount != a0, "ring drag edits mod amount");
        }
        // env editor drag of the attack handle
        editor->selectModTab (1); settle (3);
        if (auto* ev = findVisible<ui::EnvView> (*editor))
        {
            const float a0 = proc.getParams().get (PID::env2Attack);
            const juce::Point<float> start (14.0f + 4.0f, 14.0f);
            ev->mouseMove (mouseAt (*ev, start));
            ev->mouseDown (mouseAt (*ev, start));
            ev->mouseDrag (mouseAt (*ev, start + juce::Point<float> (60.0f, 0.0f)));
            ev->mouseUp (mouseAt (*ev, start));
            check (proc.getParams().get (PID::env2Attack) > a0 + 0.01f, "dragging the attack handle changes attack");
        }
        // preset browser selection loads a preset
        editor->openPresetBrowser (false); settle (3);
        if (auto* pb = findVisible<ui::PresetBrowser> (*editor))
        {
            const auto before = proc.getPresetManager().getCurrentName();
            pb->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            pb->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            check (proc.getPresetManager().getCurrentName() != before, "arrow keys in the browser load presets");
        }
        editor->closePresetBrowser();
        std::printf ("smoke test failures: %d\n", failures);
    }

    editorPtr.reset();
    return failures == 0 ? 0 : 2;
}
