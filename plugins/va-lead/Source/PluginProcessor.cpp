#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace va;

juce::AudioProcessorValueTreeState::ParameterLayout VaLeadProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& defs = paramDefs();
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = defs[(size_t) i];
        if (d.id.rfind("unused", 0) == 0) continue;
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case kChoice:
            {
                juce::StringArray sa;
                for (auto& c : d.choices) sa.add(c);
                layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, sa, (int) d.def));
                break;
            }
            case kToggle:
                // toggles are two-state choices so that fractional host values are rounded and state restores exactly
                layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, juce::StringArray { "Off", "On" }, d.def > 0.5f ? 1 : 0));
                break;
            case kInt:
                layout.add(std::make_unique<juce::AudioParameterInt>(pid, d.name, (int) d.lo, (int) d.hi, (int) d.def));
                break;
            default:
            {
                juce::NormalisableRange<float> range(d.lo, d.hi, 0.f, d.skew);
                auto attr = juce::AudioParameterFloatAttributes()
                                .withLabel(d.unit)
                                .withStringFromValueFunction([i](float v, int) { return juce::String(formatValue(i, v)); });
                layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, range, d.def, attr));
                break;
            }
        }
    }
    return layout;
}

VaLeadProcessor::VaLeadProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "VALEAD", createLayout())
{
    gatherParams();
}

void VaLeadProcessor::gatherParams()
{
    const auto& defs = paramDefs();
    for (int i = 0; i < kNumParams; ++i)
    {
        if (defs[(size_t) i].id.rfind("unused", 0) == 0) continue;
        params[(size_t) i] = dynamic_cast<juce::RangedAudioParameter*>(apvts.getParameter(defs[(size_t) i].id));
        rawValues[(size_t) i] = apvts.getRawParameterValue(defs[(size_t) i].id);
    }
}

void VaLeadProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, samplesPerBlock);
    monoScratch.assign((size_t) std::max(samplesPerBlock, 512), 0.f);
    for (int i = 0; i < kNumParams; ++i) scratch[(size_t) i] = getValue(i);
    engine.setParams(scratch.data());
}

bool VaLeadProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void VaLeadProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    for (int i = 0; i < kNumParams; ++i) scratch[(size_t) i] = getValue(i);
    engine.setParams(scratch.data());

    double bpm = 120.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    engine.setTransport(bpm, ppq, playing);

    keyboardState.processNextMidiBuffer(midi, 0, n, true);
    if (pendingAllNotesOff.exchange(false)) engine.allNotesOff();

    float* L = buffer.getWritePointer(0);
    const bool mono = buffer.getNumChannels() < 2;

    int pos = 0;
    auto renderTo = [&](int end)
    {
        if (!mono)
        {
            if (end > pos) { engine.render(L + pos, buffer.getWritePointer(1) + pos, end - pos); pos = end; }
            return;
        }
        // mono output (layout is stereo-only, but never allocate here): render via the preallocated scratch
        while (end > pos && !monoScratch.empty())
        {
            const int len = std::min(end - pos, (int) monoScratch.size());
            engine.render(L + pos, monoScratch.data(), len);
            for (int i = 0; i < len; ++i) L[pos + i] = 0.5f * (L[pos + i] + monoScratch[(size_t) i]);
            pos += len;
        }
    };
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        renderTo(std::min(n, std::max(pos, meta.samplePosition)));
        if (msg.isNoteOn()) engine.noteOn(msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine.noteOff(msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
        else if (msg.isPitchWheel()) engine.setPitchBend((float) (msg.getPitchWheelValue() - 8192) / 8192.f);
        else if (msg.isChannelPressure()) engine.setAftertouch(msg.getChannelPressureValue() / 127.f);
        else if (msg.isAftertouch()) engine.setAftertouch(msg.getAfterTouchValue() / 127.f);
        else if (msg.isController())
        {
            if (msg.getControllerNumber() == 1) engine.setModWheel(msg.getControllerValue() / 127.f);
            else if (msg.getControllerNumber() == 64) engine.setSustainPedal(msg.getControllerValue() >= 64);
        }
    }
    renderTo(n);
    midi.clear();
}

// ---------------------------------------------------------------- presets / state

void VaLeadProcessor::setParamValue(int index, float realValue)
{
    if (auto* p = paramFor(index))
        p->setValueNotifyingHost(p->convertTo0to1(realValue));
}

void VaLeadProcessor::applyValues(const std::vector<float>& values)
{
    for (int i = 0; i < kNumParams; ++i)
        if (paramFor(i) != nullptr) setParamValue(i, values[(size_t) i]);
    // the engine belongs to the audio thread: ask processBlock to release the notes
    pendingAllNotesOff.store(true);
}

void VaLeadProcessor::applyFactoryPreset(int index)
{
    const auto& ps = presets();
    if (index < 0 || index >= (int) ps.size()) return;
    currentFactory = index;
    presetName = ps[(size_t) index].name;
    applyValues(presetValues(ps[(size_t) index]));
    sendChangeMessage();
}

juce::File VaLeadProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("VA Lead").getChildFile("Presets");
}

juce::Array<juce::File> VaLeadProcessor::userPresetFiles() const
{
    juce::Array<juce::File> files;
    auto dir = userPresetDirectory();
    if (dir.isDirectory()) files = dir.findChildFiles(juce::File::findFiles, false, "*.valead");
    files.sort();
    return files;
}

bool VaLeadProcessor::saveUserPreset(const juce::String& name)
{
    auto clean = juce::File::createLegalFileName(name.trim());
    if (clean.isEmpty()) return false;
    auto dir = userPresetDirectory();
    if (!dir.createDirectory()) return false;
    juce::XmlElement xml("VaLeadPreset");
    xml.setAttribute("name", clean);
    for (int i = 0; i < kNumParams; ++i)
        if (paramFor(i) != nullptr) xml.setAttribute(juce::String(paramDefs()[(size_t) i].id), (double) getValue(i));
    if (!xml.writeTo(dir.getChildFile(clean + ".valead"))) return false;
    presetName = clean;
    sendChangeMessage();
    return true;
}

bool VaLeadProcessor::loadUserPreset(const juce::File& file)
{
    auto xml = juce::parseXML(file);
    if (xml == nullptr || xml->getTagName() != "VaLeadPreset") return false;
    auto values = defaultValues();
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& id = paramDefs()[(size_t) i].id;
        if (xml->hasAttribute(juce::String(id))) values[(size_t) i] = (float) xml->getDoubleAttribute(juce::String(id));
    }
    applyValues(values);
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

void VaLeadProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("presetName", presetName);
    xml->setAttribute("factoryIndex", currentFactory);
    copyXmlToBinary(*xml, dest);
}

void VaLeadProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
    {
        if (xml->hasTagName(apvts.state.getType()))
        {
            presetName = xml->getStringAttribute("presetName", "Init");
            currentFactory = xml->getIntAttribute("factoryIndex", 0);
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            sendChangeMessage();
        }
    }
}

juce::AudioProcessorEditor* VaLeadProcessor::createEditor() { return new VaLeadEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VaLeadProcessor(); }
