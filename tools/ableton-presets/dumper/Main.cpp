// preset-dumper <plugin.vst3> <out.json>
//
// Loads the VST3, steps through every factory program, and records the exact
// bytes the plug-in returns from IComponent::getState and IEditController::getState.
// Those are the bytes Ableton Live stores in a .adv preset (ProcessorState and
// ControllerState), so a preset built from them loads exactly like one saved in Live.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

using namespace juce;

namespace
{
String toHex (const MemoryBlock& mb)
{
    return String::toHexString (mb.getData(), (int) mb.getSize(), 0).toUpperCase();
}

void settle (AudioPluginInstance& p, int blocks)
{
    AudioBuffer<float> buffer (jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels(), 2), 512);
    MidiBuffer midi;

    for (int i = 0; i < blocks; ++i)
    {
        buffer.clear();
        midi.clear();
        p.processBlock (buffer, midi);
        MessageManager::getInstance()->runDispatchLoopUntil (5);
    }
}

bool readState (AudioPluginInstance& p, MemoryBlock& component, MemoryBlock& controller)
{
    MemoryBlock raw;
    p.getStateInformation (raw);

    auto xml = AudioProcessor::getXmlFromBinary (raw.getData(), (int) raw.getSize());

    if (xml == nullptr || ! xml->hasTagName ("VST3PluginState"))
        return false;

    component.reset();
    controller.reset();

    if (auto* c = xml->getChildByName ("IComponent"))
        component.fromBase64Encoding (c->getAllSubText());

    if (auto* c = xml->getChildByName ("IEditController"))
        controller.fromBase64Encoding (c->getAllSubText());

    return component.getSize() > 0;
}

int run (const StringArray& args)
{
    if (args.size() < 2)
    {
        std::cerr << "usage: preset-dumper <plugin.vst3> <out.json>" << std::endl;
        return 2;
    }

    const File pluginFile (File::getCurrentWorkingDirectory().getChildFile (args[0]));
    const File outFile (File::getCurrentWorkingDirectory().getChildFile (args[1]));

    VST3PluginFormat format;
    OwnedArray<PluginDescription> types;
    format.findAllTypesForFile (types, pluginFile.getFullPathName());

    if (types.isEmpty())
    {
        std::cerr << "No VST3 plug-in found in " << pluginFile.getFullPathName() << std::endl;
        return 1;
    }

    const auto& desc = *types.getFirst();
    String error;
    auto plugin = format.createInstanceFromDescription (desc, 48000.0, 512, error);

    if (plugin == nullptr)
    {
        std::cerr << "Could not load plug-in: " << error << std::endl;
        return 1;
    }

    plugin->enableAllBuses();
    plugin->prepareToPlay (48000.0, 512);
    settle (*plugin, 8);

    DynamicObject::Ptr root = new DynamicObject();
    root->setProperty ("name", desc.name);
    root->setProperty ("vendor", desc.manufacturerName);
    root->setProperty ("isInstrument", desc.isInstrument);
    root->setProperty ("category", desc.category);
    root->setProperty ("numInputs", plugin->getTotalNumInputChannels());
    root->setProperty ("numOutputs", plugin->getTotalNumOutputChannels());
    root->setProperty ("version", desc.version);

    Array<var> presets;
    const int numPrograms = plugin->getNumPrograms();
    StringArray seen;

    for (int i = 0; i < numPrograms; ++i)
    {
        plugin->setCurrentProgram (i);
        settle (*plugin, 16);

        MemoryBlock component, controller;

        if (! readState (*plugin, component, controller))
        {
            std::cerr << "Program " << i << ": plug-in returned no state" << std::endl;
            return 1;
        }

        const auto name = plugin->getProgramName (i).trim();
        const auto hash = String (component.toBase64Encoding().hashCode64());

        DynamicObject::Ptr p = new DynamicObject();
        p->setProperty ("index", i);
        p->setProperty ("name", name);
        p->setProperty ("processorState", toHex (component));
        p->setProperty ("controllerState", toHex (controller));
        p->setProperty ("duplicateOf", seen.indexOf (hash));
        presets.add (var (p.get()));
        seen.add (hash);

        std::cout << "  " << i << ": " << name << " (" << (int) component.getSize() << " bytes)" << std::endl;
    }

    root->setProperty ("presets", presets);
    plugin->releaseResources();

    if (! outFile.replaceWithText (JSON::toString (var (root.get()))))
    {
        std::cerr << "Could not write " << outFile.getFullPathName() << std::endl;
        return 1;
    }

    std::cout << desc.name << ": " << numPrograms << " programs -> " << outFile.getFullPathName() << std::endl;
    return 0;
}
} // namespace

int main (int argc, char* argv[])
{
    ScopedJuceInitialiser_GUI juce;
    StringArray args;

    for (int i = 1; i < argc; ++i)
        args.add (String::fromUTF8 (argv[i]));

    return run (args);
}
