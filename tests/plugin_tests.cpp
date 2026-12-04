#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <juce_gui_extra/juce_gui_extra.h>
#include <array>
#include <cmath>
#include <functional>
#include <iostream>
#include <locale>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
int assertions = 0;

void require (bool condition, const std::string& message)
{
    ++assertions;
    if (! condition) throw std::runtime_error (message);
}

bool near (double a, double b, double tolerance = 0.002)
{
    return std::isfinite (a) && std::isfinite (b) && std::abs (a - b) <= tolerance;
}

volt::ParameterValues readValues (VoltAudioProcessor& processor)
{
    volt::ParameterValues values {};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = processor.parameters.getRawParameterValue (volt::parameterSpecs[i].id)->load();
    return values;
}

void expectValues (VoltAudioProcessor& processor, const volt::ParameterValues& expected,
                   const std::string& context)
{
    const auto actual = readValues (processor);
    for (std::size_t i = 0; i < actual.size(); ++i)
        require (near (actual[i], expected[i]), context + ": " + volt::parameterSpecs[i].id);
}

void setValue (VoltAudioProcessor& processor, const char* id, float value)
{
    auto* parameter = processor.parameters.getParameter (id);
    require (parameter != nullptr, std::string ("Missing parameter: ") + id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

struct TemporaryDirectory
{
    juce::File path = juce::File::getSpecialLocation (juce::File::tempDirectory)
        .getNonexistentChildFile ("volt-integration-" + juce::Uuid().toString(), {}, false);
    TemporaryDirectory() { require (path.createDirectory().wasOk(), "Create temporary preset directory"); }
    ~TemporaryDirectory() { path.deleteRecursively(); }
};

void testFactoryPrograms()
{
    VoltAudioProcessor processor;
    require (processor.getParameters().size() == 22, "Exactly 22 host parameters");
    require (processor.getLatencySamples() == 32, "Fixed latency is reported before prepareToPlay");
    require (processor.getNumPrograms() == 7, "Exactly seven factory programs");
    require (processor.getFactoryPresetNames().size() == 7, "Seven editor preset names");
    require (processor.getCurrentProgram() == 1, "Default host program is Edge of Breakup");
    require (processor.getCurrentPresetName() == "Edge of Breakup", "Default editor preset label");
    require (processor.getBypassParameter() == processor.parameters.getParameter ("bypass"),
             "Host bypass points at the actual bypass parameter");

    for (int preset = 0; preset < 7; ++preset)
    {
        processor.setCurrentProgram (preset);
        require (processor.getCurrentProgram() == preset, "Host program follows selected factory");
        require (processor.getCurrentPresetName() == processor.getProgramName (preset),
                 "Factory label matches the host program");
        expectValues (processor, volt::factoryPresets[static_cast<std::size_t> (preset)].values,
                      "Factory program values");
    }

    processor.loadFactoryPreset (3);
    setValue (processor, "bass", 3.7f);
    require (processor.getCurrentPresetName() == "Custom", "Editing a parameter marks the tone Custom");
    require (processor.getCurrentProgram() == 3, "Custom keeps the last host factory index");
    processor.setCurrentProgram (0);
    expectValues (processor, volt::factoryPresets[0].values, "Factory zero after Custom");
    const auto previous = readValues (processor);
    processor.setCurrentProgram (-1);
    processor.loadFactoryPreset (7);
    expectValues (processor, previous, "Invalid factory indexes do not change the sound");
}

juce::AudioProcessor::BusesLayout layout (int inputs, int outputs)
{
    juce::AudioProcessor::BusesLayout result;
    result.inputBuses.add (juce::AudioChannelSet::canonicalChannelSet (inputs));
    result.outputBuses.add (juce::AudioChannelSet::canonicalChannelSet (outputs));
    return result;
}

void testBusLayoutsAndProcessing()
{
    VoltAudioProcessor supported;
    require (supported.isBusesLayoutSupported (layout (1, 1)), "Mono to mono is supported");
    require (supported.isBusesLayoutSupported (layout (1, 2)), "Mono to stereo is supported");
    require (supported.isBusesLayoutSupported (layout (2, 2)), "Stereo to stereo is supported");
    require (! supported.isBusesLayoutSupported (layout (2, 1)), "Stereo to mono is rejected");
    require (! supported.isBusesLayoutSupported (layout (0, 2)), "Missing guitar input is rejected");
    require (! supported.isBusesLayoutSupported (layout (6, 6)), "Unsupported surround layout is rejected");

    for (const auto& pair : { std::pair<int, int>{ 1, 1 }, { 1, 2 }, { 2, 2 } })
    {
        VoltAudioProcessor processor;
        require (processor.setBusesLayout (layout (pair.first, pair.second)), "Apply supported layout");
        setValue (processor, "bypass", 1.0f);
        processor.setRateAndBufferSizeDetails (48000.0, 128);
        processor.prepareToPlay (48000.0, 128);
        require (processor.getLatencySamples() == 32, "Processor reports 32 samples of FIR latency");

        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (100)), 0);
        juce::AudioBuffer<float> zero (pair.second, 0);
        processor.processBlock (zero, midi);
        require (midi.isEmpty(), "A zero-length effect block safely clears MIDI");

        juce::AudioBuffer<float> block (pair.second, 128);
        block.clear();
        block.setSample (0, 0, 0.25f);
        if (pair.first == 2) block.setSample (1, 0, -0.125f);
        processor.processBlock (block, midi);
        for (int channel = 0; channel < pair.second; ++channel)
            for (int sample = 0; sample < block.getNumSamples(); ++sample)
            {
                const auto amplitude = channel == 1 && pair.first == 2 ? -0.125 : 0.25;
                const auto expected = sample == 32 ? amplitude : 0.0;
                require (near (block.getSample (channel, sample), expected, 1.0e-6),
                         "Bypass retains the exact dry signal with latency and correct channel routing");
            }
        processor.releaseResources();
    }

    VoltAudioProcessor hostBypass;
    hostBypass.setRateAndBufferSizeDetails (48000.0, 128);
    hostBypass.prepareToPlay (48000.0, 128);
    juce::AudioBuffer<float> block (2, 128);
    juce::MidiBuffer midi;
    for (int i = 0; i < 40; ++i)
    {
        block.clear();
        hostBypass.processBlockBypassed (block, midi);
    }
    block.clear();
    block.setSample (0, 0, 0.2f);
    hostBypass.processBlockBypassed (block, midi);
    require (near (block.getSample (0, 32), 0.2, 1.0e-6), "Host bypass follows the latency-aligned dry path");
    require (near (hostBypass.parameters.getRawParameterValue ("bypass")->load(), 0.0),
             "processBlockBypassed does not overwrite the user's bypass parameter");
    hostBypass.releaseResources();
}

void testBinaryState()
{
    VoltAudioProcessor original;
    original.loadFactoryPreset (3);
    setValue (original, "bass", 1.9f);
    setValue (original, "delayTime", 477.0f);
    setValue (original, "output", -16.3f);
    const auto expected = readValues (original);
    juce::MemoryBlock state;
    original.getStateInformation (state);
    require (state.getSize() > 0 && state.getSize() < 65536, "Serialize compact DAW state");

    VoltAudioProcessor restored;
    restored.loadFactoryPreset (0);
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    expectValues (restored, expected, "DAW binary state roundtrip");
    require (restored.getCurrentPresetName() == "Custom", "DAW state restores the Custom label");
    require (restored.getCurrentProgram() == 3, "DAW state restores the last host program");

    original.loadFactoryPreset (4);
    original.getStateInformation (state);
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    expectValues (restored, volt::factoryPresets[4].values, "Factory binary state roundtrip");
    require (restored.getCurrentPresetName() == "Ambient Glass", "Exact factory state restores its name");

    const auto beforeInvalid = readValues (restored);
    restored.setStateInformation (nullptr, 100);
    restored.setStateInformation (state.getData(), 1);
    std::array<char, 65537> oversized {};
    restored.setStateInformation (oversized.data(), static_cast<int> (oversized.size()));
    expectValues (restored, beforeInvalid, "Null, truncated and oversized binary state are ignored");
}

struct CommaPunctuation final : std::numpunct<char>
{
    char do_decimal_point() const override { return ','; }
};

struct LocaleGuard
{
    std::locale previous = std::locale();
    LocaleGuard() { std::locale::global (std::locale (std::locale::classic(), new CommaPunctuation)); }
    ~LocaleGuard() { std::locale::global (previous); }
};

void testPresetFiles()
{
    TemporaryDirectory temporary;
    VoltAudioProcessor processor;
    processor.loadFactoryPreset (6);
    setValue (processor, "drive", 4.71f);
    setValue (processor, "gateThreshold", -61.3f);
    const auto saved = readValues (processor);
    const auto goodFile = temporary.path.getChildFile ("custom.volt");
    require (processor.savePresetToFile (goodFile), "Save a user .volt preset");
    processor.loadFactoryPreset (0);
    {
        LocaleGuard commaLocale;
        require (processor.loadPresetFromFile (goodFile), "Preset numeric parsing is locale independent");
    }
    expectValues (processor, saved, "User .volt preset roundtrip");
    require (processor.getCurrentPresetName() == "Custom", "User preset retains custom status");
    require (processor.getCurrentProgram() == 6, "User preset retains last factory index");

    const auto validText = goodFile.loadFileAsString();
    const auto parsed = juce::XmlDocument::parse (validText);
    require (parsed != nullptr, "Saved preset is valid XML");
    const auto validState = juce::ValueTree::fromXml (*parsed);
    auto rejectText = [&] (const juce::String& text, const std::string& label)
    {
        const auto file = temporary.path.getChildFile ("invalid.volt");
        require (file.replaceWithText (text), "Write invalid preset fixture");
        require (! processor.loadPresetFromFile (file), label);
        expectValues (processor, saved, "Invalid preset leaves all parameters unchanged");
    };
    rejectText ("<VOLT_STATE", "Malformed XML is rejected");
    rejectText ("<UNRELATED/>", "Wrong preset schema root is rejected");

    for (const auto invalidValue : { "NaN", "Inf", "9999", "1.2junk" })
    {
        auto bad = validState.createCopy();
        bad.getChildWithProperty ("id", "drive").setProperty ("value", invalidValue, nullptr);
        rejectText (bad.createXml()->toString(), "Nonfinite, out-of-range or trailing numeric text is rejected");
    }
    {
        auto bad = validState.createCopy();
        bad.getChildWithProperty ("id", "ampModel").setProperty ("value", 1.5, nullptr);
        rejectText (bad.createXml()->toString(), "Fractional model choices are rejected");
    }
    {
        auto bad = validState.createCopy();
        bad.getChild (1).setProperty ("id", bad.getChild (0).getProperty ("id"), nullptr);
        rejectText (bad.createXml()->toString(), "Duplicate parameter identifiers are rejected");
    }
    {
        auto bad = validState.createCopy();
        bad.removeChild (0, nullptr);
        rejectText (bad.createXml()->toString(), "Missing parameters are rejected");
    }
    require (! processor.loadPresetFromFile (temporary.path.getChildFile ("missing.volt")),
             "Missing preset is rejected");
    expectValues (processor, saved, "Failed file operations preserve the original tone");
}

template<class ComponentType>
std::vector<ComponentType*> descendants (juce::Component& component)
{
    std::vector<ComponentType*> result;
    for (auto* child : component.getChildren())
    {
        if (auto* match = dynamic_cast<ComponentType*> (child)) result.push_back (match);
        const auto nested = descendants<ComponentType> (*child);
        result.insert (result.end(), nested.begin(), nested.end());
    }
    return result;
}

template<class ComponentType>
ComponentType* named (const std::vector<ComponentType*>& components, const juce::String& name)
{
    for (auto* component : components) if (component->getName() == name) return component;
    return nullptr;
}

void writeSnapshot (juce::Component& editor, const juce::File& file)
{
    const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
    require (image.isValid(), "Render actual JUCE editor snapshot");
    require (image.getWidth() == editor.getWidth() && image.getHeight() == editor.getHeight(),
             "Editor snapshot dimensions match component dimensions");
    juce::MemoryOutputStream bytes;
    juce::PNGImageFormat png;
    require (png.writeImageToStream (image, bytes), "Encode editor screenshot as PNG");
    require (file.replaceWithData (bytes.getData(), bytes.getDataSize()), "Write PNG screenshot");
}

void testEditorAttachments (const juce::File* screenshots)
{
    VoltAudioProcessor processor;
    processor.setRateAndBufferSizeDetails (48000.0, 128);
    processor.prepareToPlay (48000.0, 128);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    require (editor != nullptr, "Create native JUCE editor");
    editor->setVisible (true);
    const auto sliders = descendants<juce::Slider> (*editor);
    const auto combos = descendants<juce::ComboBox> (*editor);
    const auto buttons = descendants<juce::Button> (*editor);
    require (sliders.size() == 14, "Fourteen continuous controls are present");
    require (combos.size() == 3, "Preset, amplifier and cabinet selectors are present");

    for (const auto& spec : volt::parameterSpecs)
    {
        if (spec.kind != volt::ParameterSpec::continuous) continue;
        auto* slider = named (sliders, spec.name);
        require (slider != nullptr, std::string ("Find slider: ") + spec.name);
        require (near (slider->getValue(), processor.parameters.getRawParameterValue (spec.id)->load()),
                 "Initial slider value matches the actual processor parameter");
        const auto requested = spec.minimum + (spec.maximum - spec.minimum) * 0.61f;
        slider->setValue (requested, juce::sendNotificationSync);
        require (near (slider->getValue(), processor.parameters.getRawParameterValue (spec.id)->load()),
                 "Moving a native slider changes its processor parameter");
        setValue (processor, spec.id, spec.initial);
        require (near (slider->getValue(), spec.initial), "Host automation updates the native slider");
    }

    const std::array<std::pair<const char*, const char*>, 5> switches {{
        { "gateEnabled", "Noise gate on/off" }, { "driveEnabled", "Overdrive on/off" },
        { "cabEnabled", "Cabinet filter on/off" }, { "delayEnabled", "Delay on/off" },
        { "reverbEnabled", "Reverb on/off" }
    }};
    for (const auto& item : switches)
    {
        auto* button = named (buttons, item.second);
        require (button != nullptr, std::string ("Find switch: ") + item.second);
        button->setToggleState (! button->getToggleState(), juce::sendNotificationSync);
        require ((processor.parameters.getRawParameterValue (item.first)->load() > 0.5f) == button->getToggleState(),
                 "Effect switch updates processor parameter");
        setValue (processor, item.first, button->getToggleState() ? 0.0f : 1.0f);
        require ((processor.parameters.getRawParameterValue (item.first)->load() > 0.5f) == button->getToggleState(),
                 "Host automation updates effect switch");
    }
    juce::Button* bypass = nullptr;
    for (auto* button : buttons)
        if (static_cast<bool> (button->getProperties().getWithDefault ("master", false))) bypass = button;
    require (bypass != nullptr, "Find master bypass control");
    bypass->setToggleState (true, juce::sendNotificationSync);
    require (processor.parameters.getRawParameterValue ("bypass")->load() > 0.5f, "Master bypass controls host parameter");
    setValue (processor, "bypass", 0.0f);
    require (! bypass->getToggleState(), "Host bypass automation updates the master control");

    for (const auto& choice : { std::pair<const char*, const char*>{ "ampModel", "Amplifier model" },
                               { "cabModel", "Cabinet model" } })
    {
        auto* selector = named (combos, choice.second);
        require (selector != nullptr, "Find model selector");
        selector->setSelectedId (3, juce::sendNotificationSync);
        require (near (processor.parameters.getRawParameterValue (choice.first)->load(), 2),
                 "Model selector maps item 3 to parameter index 2");
        setValue (processor, choice.first, 0.0f);
        require (selector->getSelectedId() == 1, "Host model automation updates the selector");
    }
    auto* preset = named (combos, "Factory preset");
    require (preset != nullptr, "Find factory preset selector");
    preset->setSelectedId (7, juce::sendNotificationSync);
    expectValues (processor, volt::factoryPresets[6].values, "Editor factory preset selection");

    for (const auto& size : { std::pair<int, int>{ 1180, 760 }, { 944, 608 } })
    {
        editor->setSize (size.first, size.second);
        for (auto* slider : sliders)
        {
            const auto bounds = editor->getLocalArea (slider, slider->getLocalBounds());
            require (editor->getLocalBounds().expanded (1).contains (bounds),
                     "All sliders stay inside the editor at normal and minimum sizes");
        }
        for (auto* selector : combos)
        {
            const auto bounds = editor->getLocalArea (selector, selector->getLocalBounds());
            require (editor->getLocalBounds().expanded (1).contains (bounds),
                     "All selectors stay inside the editor at normal and minimum sizes");
        }
        if (screenshots != nullptr)
        {
            const auto file = screenshots->getChildFile (size.first == 1180 ? "VOLT_UI_1180x760.png"
                                                                          : "VOLT_UI_944x608.png");
            writeSnapshot (*editor, file);
        }
    }
    editor.reset();
    processor.releaseResources();
}
}

int main (int argc, char** argv)
{
    std::cout << std::unitbuf;
    juce::ScopedJuceInitialiser_GUI initialiser;
    int failed = 0;
    const auto run = [&] (const char* name, const std::function<void()>& test)
    {
        try { test(); std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& error)
        {
            ++failed;
            std::cerr << "FAIL " << name << ": " << error.what() << '\n';
        }
    };
    juce::File screenshotDirectory;
    const juce::File* screenshots = nullptr;
    if (argc == 2)
    {
        screenshotDirectory = juce::File (juce::String::fromUTF8 (argv[1]));
        if (screenshotDirectory.createDirectory().failed())
        {
            std::cerr << "Cannot create screenshot directory.\n";
            return 2;
        }
        screenshots = &screenshotDirectory;
    }
    else if (argc > 2)
    {
        std::cerr << "Usage: volt_plugin_tests [absolute-screenshot-directory]\n";
        return 2;
    }
    run ("Factory programs and host parameter contract", testFactoryPrograms);
    run ("Bus routing, zero blocks, latency and bypass", testBusLayoutsAndProcessing);
    run ("DAW binary state roundtrip and invalid-state preservation", testBinaryState);
    run ("User presets, locale parsing and invalid-file preservation", testPresetFiles);
    run ("Native editor attachments and responsive layout", [&] { testEditorAttachments (screenshots); });
    std::cout << assertions << " assertions, " << failed << " failed sections\n";
    return failed == 0 ? 0 : 1;
}
