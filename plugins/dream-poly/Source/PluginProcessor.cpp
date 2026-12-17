#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

DreamPolyProcessor::DreamPolyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DreamPoly", dp::createLayout())
{
    raw.attach (apvts);
    for (auto& c : ccMap) c.store (-1);
    engine.prepare (44100.0);
    setLatencySamples (dream::Engine::kLatencySamples);
    // start on the first factory preset
    dp::applyPreset (apvts, dp::factoryPresets()[0]);
    currentPresetName = dp::factoryPresets()[0].name;
    numParams = getParameters().size();
    ccPending.reset (new std::atomic<float>[(size_t) numParams]);
    for (int i = 0; i < numParams; ++i) ccPending[(size_t) i].store (-1.f);
    startTimerHz (60);
}

void DreamPolyProcessor::timerCallback()
{
    if (const int p = pendingProgram.exchange (-1); p >= 0) applyProgram (p);
    auto& params = getParameters();
    for (int i = 0; i < numParams; ++i)
    {
        const float v = ccPending[(size_t) i].exchange (-1.f);
        if (v >= 0.f)
        {
            auto* par = params[i];
            if (std::abs (par->getValue() - v) < 1.0e-6f) continue;
            par->beginChangeGesture();
            par->setValueNotifyingHost (v);
            par->endChangeGesture();
        }
    }
}

bool DreamPolyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet().isDisabled();
}

void DreamPolyProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setSettings (raw.read());
}

void DreamPolyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    engine.setSettings (raw.read());

    double bpm = 120.0, ppq = 0.0; bool playing = false, haveHost = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) { ppq = *q; haveHost = true; }
            playing = pos->getIsPlaying();
        }
    engine.setTransport (bpm, ppq, playing, haveHost);

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (right == nullptr) right = left;   // mono fallback (layout is stereo-only); no allocation here

    int pos = 0;
    auto renderTo = [&] (int end)
    {
        end = juce::jlimit (pos, n, end);
        if (end > pos) { engine.render (left + pos, right + pos, end - pos); pos = end; }
    };

    for (const auto meta : midi)
    {
        renderTo (meta.samplePosition);
        const auto m = meta.getMessage();
        const int mch = m.getChannel() - 1;
        const bool mpeOn = raw.mpe->load() > 0.5f;
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), mpeOn ? mch : 0);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel())
        {
            const float pb = (float) (m.getPitchWheelValue() - 8192) / 8192.f;
            if (mpeOn && mch > 0) engine.setNoteBend (mch, pb); else engine.pitchBend (pb);
        }
        else if (m.isChannelPressure())
        {
            if (mpeOn && mch > 0) engine.setNotePressure (mch, (float) m.getChannelPressureValue() / 127.f);
            else engine.aftertouch ((float) m.getChannelPressureValue() / 127.f);
        }
        else if (m.isAftertouch()) engine.polyPressure (m.getNoteNumber(), (float) m.getAfterTouchValue() / 127.f);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
        else if (m.isController())
        {
            const int cc = m.getControllerNumber(), val = m.getControllerValue();
            const int target = learnIndex.load();
            if (target >= 0 && cc != 64 && cc < 120)
            {
                for (auto& c : ccMap) if (c.load() == target) c.store (-1);   // one CC per parameter
                ccMap[(size_t) cc].store (target);
                lastLearnedCc.store (cc);
                learnIndex.store (-1);
            }
            if (cc == 1) engine.modWheel ((float) val / 127.f);
            else if (cc == 74 && mpeOn && mch > 0) engine.setNoteSlide (mch, (float) val / 127.f);
            else if (cc == 64) engine.sustainPedal (val >= 64);
            const int pi = ccMap[(size_t) cc].load();
            if (pi >= 0 && pi < numParams)
                ccPending[(size_t) pi].store ((float) val / 127.f);   // applied by timerCallback on the message thread
        }
    }
    renderTo (n);

    // scope feed (every 4th sample)
    {
        int w = scopeWrite.load();
        for (int i = 0; i < n; i += 4) { scope[(size_t) w] = left[i]; w = (w + 1) & (kScopeSize - 1); }
        scopeWrite.store (w);
    }
    outLevel.store (engine.lastPeak());
    voiceCount.store (engine.activeVoices());
    midi.clear();
}

// ---------------------------------------------------------------------------------------------
// presets / programs
const juce::String DreamPolyProcessor::getProgramName (int i)
{
    auto& b = dp::factoryPresets();
    return (i >= 0 && i < (int) b.size()) ? juce::String (b[(size_t) i].name) : juce::String();
}

void DreamPolyProcessor::applyProgram (int index)
{
    auto& b = dp::factoryPresets();
    if (index < 0 || index >= (int) b.size()) return;
    currentProgram = index;
    currentPresetName = b[(size_t) index].name;
    dp::applyPreset (apvts, b[(size_t) index]);
}

void DreamPolyProcessor::setCurrentProgram (int index)
{
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
        && juce::MessageManager::getInstance()->isThisTheMessageThread())
        applyProgram (index);
    else
        pendingProgram.store (index);
}

juce::File DreamPolyProcessor::userPresetDir()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Dream Poly").getChildFile ("Presets");
}

juce::StringArray DreamPolyProcessor::listUserPresets() const
{
    juce::StringArray out;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.xml"))
        out.add (f.getFileNameWithoutExtension());
    out.sort (true);
    return out;
}

bool DreamPolyProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto dir = userPresetDir();
    if (! dir.createDirectory()) return false;
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return false;
    xml->setAttribute ("presetName", clean);
    if (! xml->writeTo (dir.getChildFile (clean + ".xml"))) return false;
    currentPresetName = clean;
    return true;
}

bool DreamPolyProcessor::loadUserPreset (const juce::String& name)
{
    auto f = userPresetDir().getChildFile (juce::File::createLegalFileName (name) + ".xml");
    if (auto xml = juce::XmlDocument::parse (f))
        if (xml->hasTagName (apvts.state.getType()))
        {
            dp::resetToDefaults (apvts);
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            currentPresetName = name;
            return true;
        }
    return false;
}

bool DreamPolyProcessor::deleteUserPreset (const juce::String& name)
{
    return userPresetDir().getChildFile (juce::File::createLegalFileName (name) + ".xml").deleteFile();
}

// ---------------------------------------------------------------------------------------------
// MIDI learn bookkeeping + state
void DreamPolyProcessor::clearCcMap() { for (auto& c : ccMap) c.store (-1); }

int DreamPolyProcessor::ccForParameter (int paramIndex) const
{
    for (size_t i = 0; i < ccMap.size(); ++i) if (ccMap[i].load() == paramIndex) return (int) i;
    return -1;
}

void DreamPolyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("presetName", currentPresetName);
        xml->setAttribute ("program", currentProgram);
        for (int cc = 0; cc < 128; ++cc)
        {
            const int pi = ccMap[(size_t) cc].load();
            if (pi >= 0 && pi < getParameters().size())
                if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (getParameters()[pi]))
                {
                    auto* e = xml->createNewChildElement ("CC");
                    e->setAttribute ("cc", cc);
                    e->setAttribute ("param", p->paramID);
                }
        }
        copyXmlToBinary (*xml, dest);
    }
}

void DreamPolyProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (! xml->hasTagName (apvts.state.getType())) return;
        clearCcMap();
        for (auto* c : xml->getChildWithTagNameIterator ("CC"))
        {
            const int cc = c->getIntAttribute ("cc", -1);
            const auto pid = c->getStringAttribute ("param");
            for (int i = 0; i < getParameters().size(); ++i)
                if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (getParameters()[i]))
                    if (p->paramID == pid && cc >= 0 && cc < 128) ccMap[(size_t) cc].store (i);
        }
        currentPresetName = xml->getStringAttribute ("presetName", currentPresetName);
        currentProgram = juce::jlimit (0, getNumPrograms() - 1, xml->getIntAttribute ("program", 0));
        // drop CC children before handing the tree to the value tree state
        while (auto* c = xml->getChildByName ("CC")) xml->removeChildElement (c, true);
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }
}

juce::AudioProcessorEditor* DreamPolyProcessor::createEditor() { return new DreamPolyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DreamPolyProcessor(); }
