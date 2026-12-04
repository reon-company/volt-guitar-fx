#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <juce_gui_extra/juce_gui_extra.h>
#include <algorithm>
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
constexpr std::array<const char*, 22> legacyParameterIds {{
    "input", "gateThreshold", "gateEnabled", "drive", "driveTone", "driveEnabled",
    "ampGain", "ampModel", "bass", "mid", "treble", "cabModel", "cabEnabled",
    "delayTime", "delayFeedback", "delayMix", "delayEnabled", "reverbSize",
    "reverbMix", "reverbEnabled", "output", "bypass"
}};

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
    require (processor.getParameters().size() == 24, "Exactly 24 host parameters");
    for (std::size_t i = 0; i < legacyParameterIds.size(); ++i)
    {
        const auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*> (
            processor.getParameters()[static_cast<int> (i)]);
        require (parameter != nullptr && parameter->paramID == legacyParameterIds[i],
                 "Existing host parameter identifiers and order remain unchanged");
        require (parameter->getVersionHint() == 1, "Existing AU parameter version hints remain 1");
    }
    const auto* driveModel = processor.parameters.getParameter ("driveModel");
    const auto* driveLevel = processor.parameters.getParameter ("driveLevel");
    require (driveModel != nullptr && driveLevel != nullptr
             && driveModel->getVersionHint() == 2 && driveLevel->getVersionHint() == 2,
             "New drive controls use version hint 2 for stable AU automation ordering");
    require (processor.getLatencySamples() == 32, "Fixed latency is reported before prepareToPlay");
    require (processor.getNumPrograms() == 7, "Exactly seven factory programs");
    require (processor.getFactoryPresetNames().size() == 7, "Seven editor preset names");
    require (processor.getCurrentProgram() == 1, "Default host program retains factory index 1");
    require (processor.getCurrentPresetName() == volt::factoryPresets[1].name, "Default editor preset label");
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

std::unique_ptr<VoltAudioProcessor> createForWrapper (juce::AudioProcessor::WrapperType type)
{
    // Follow JUCE's createPluginFilterOfType construction contract. The type is
    // captured by AudioProcessor's base constructor, then reset for later tests.
    struct WrapperTypeReset
    {
        ~WrapperTypeReset()
        {
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
        }
    } reset;
    juce::AudioProcessor::setTypeOfNextNewPlugin (type);
    return std::make_unique<VoltAudioProcessor>();
}

void testStandaloneInputRouting()
{
    for (const auto type : { juce::AudioProcessor::wrapperType_VST3,
                             juce::AudioProcessor::wrapperType_AudioUnit })
    {
        const auto plugin = createForWrapper (type);
        require (plugin->wrapperType == type, "JUCE captures the requested plug-in wrapper type");
        require (plugin->getMainBusNumInputChannels() == 2
                 && plugin->getMainBusNumOutputChannels() == 2,
                 "VST3 and AU keep their stereo input/output default");
        require (plugin->isBusesLayoutSupported (layout (1, 2))
                 && plugin->isBusesLayoutSupported (layout (2, 2)),
                 "Plug-in hosts retain mono and stereo input support");
    }

    auto standalone = createForWrapper (juce::AudioProcessor::wrapperType_Standalone);
    require (standalone->wrapperType == juce::AudioProcessor::wrapperType_Standalone,
             "JUCE captures the standalone wrapper type before processor construction");
    require (standalone->getMainBusNumInputChannels() == 1
             && standalone->getMainBusNumOutputChannels() == 2,
             "Standalone starts with one guitar input and stereo output");

    setValue (*standalone, "gateEnabled", 0.0f);
    setValue (*standalone, "delayEnabled", 0.0f);
    setValue (*standalone, "reverbEnabled", 0.0f);
    standalone->setRateAndBufferSizeDetails (48000.0, 128);
    standalone->prepareToPlay (48000.0, 128);

    juce::AudioBuffer<float> block (2, 128);
    juce::MidiBuffer midi;
    double leftEnergy = 0.0, rightEnergy = 0.0;
    float largestChannelDifference = 0.0f;
    bool allFinite = true;
    for (int blockIndex = 0; blockIndex < 20; ++blockIndex)
    {
        block.clear();
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto position = blockIndex * block.getNumSamples() + sample;
            block.setSample (0, sample, 0.15f * std::sin (
                static_cast<float> (2.0 * juce::MathConstants<double>::pi * 220.0 * position / 48000.0)));
        }
        // The unconnected second channel remains silent before processing.
        // No test-only bus reconfiguration or input duplication is performed.
        standalone->processBlock (block, midi);
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto left = block.getSample (0, sample);
            const auto right = block.getSample (1, sample);
            allFinite = allFinite && std::isfinite (left) && std::isfinite (right);
            leftEnergy += static_cast<double> (left) * left;
            rightEnergy += static_cast<double> (right) * right;
            largestChannelDifference = std::max (largestChannelDifference, std::abs (left - right));
        }
    }
    require (allFinite, "Standalone mono guitar processing stays finite");
    require (leftEnergy > 1.0e-5 && rightEnergy > 1.0e-5,
             "One guitar input produces an effected signal in both output channels");
    require (largestChannelDifference < 1.0e-6f,
             "Mono guitar reaches both channels equally before stereo space effects");
    standalone->releaseResources();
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
    setValue (original, "driveModel", 2.0f);
    setValue (original, "driveLevel", 7.4f);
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
    require (restored.getCurrentPresetName() == volt::factoryPresets[4].name, "Exact factory state restores its name");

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
    setValue (processor, "driveModel", 1.0f);
    setValue (processor, "driveLevel", -8.6f);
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

void testLegacyStateMigration()
{
    TemporaryDirectory temporary;
    // A fixed v0.1.x fixture uses the original IDs and 22 independently chosen
    // values, so migration is checked against old data rather than a new preset.
    constexpr std::array<float, 22> legacyValues {{
        -3.4f, -65.2f, 1.0f, 4.21f, 6.37f, 1.0f, 5.46f, 2.0f,
        1.1f, -2.2f, 3.3f, 2.0f, 1.0f, 477.0f, 41.5f, 23.8f,
        1.0f, 62.3f, 17.2f, 0.0f, -15.6f, 0.0f
    }};
    juce::ValueTree legacy ("VOLT_STATE");
    legacy.setProperty ("schemaVersion", 1, nullptr);
    legacy.setProperty ("factoryPreset", -1, nullptr);
    legacy.setProperty ("lastFactoryProgram", 3, nullptr);
    auto expected = volt::defaultValues();
    for (std::size_t i = 0; i < legacyValues.size(); ++i)
    {
        juce::ValueTree parameter ("PARAM");
        parameter.setProperty ("id", legacyParameterIds[i], nullptr);
        parameter.setProperty ("value", legacyValues[i], nullptr);
        legacy.addChild (parameter, -1, nullptr);
        expected[i] = legacyValues[i];
    }
    expected[volt::index (volt::Param::driveModel)] = 0.0f;
    expected[volt::index (volt::Param::driveLevel)] = 0.0f;

    const auto legacyFile = temporary.path.getChildFile ("legacy-22.volt");
    require (legacyFile.replaceWithText (legacy.createXml()->toString()), "Write authentic schema-1 preset fixture");
    VoltAudioProcessor restored;
    setValue (restored, "driveModel", 2.0f);
    setValue (restored, "driveLevel", 9.1f);
    require (restored.loadPresetFromFile (legacyFile), "Load exactly 22 original schema-1 parameters");
    expectValues (restored, expected, "Legacy preset preserves every old value and defaults new controls");
    require (restored.getCurrentProgram() == 3, "Legacy preset preserves the last host factory index");

    juce::MemoryBlock legacyBinary;
    juce::AudioProcessor::copyXmlToBinary (*legacy.createXml(), legacyBinary);
    VoltAudioProcessor binaryRestored;
    setValue (binaryRestored, "driveModel", 1.0f);
    setValue (binaryRestored, "driveLevel", -10.3f);
    binaryRestored.setStateInformation (legacyBinary.getData(), static_cast<int> (legacyBinary.getSize()));
    expectValues (binaryRestored, expected, "Legacy DAW binary state uses the same non-destructive migration");
    require (binaryRestored.getCurrentProgram() == 3, "Legacy DAW state preserves host factory metadata");

    const auto migratedFile = temporary.path.getChildFile ("migrated-24.volt");
    require (restored.savePresetToFile (migratedFile), "Save a migrated preset");
    const auto migratedXml = juce::XmlDocument::parse (migratedFile);
    require (migratedXml != nullptr, "Read migrated preset XML");
    const auto migrated = juce::ValueTree::fromXml (*migratedXml);
    require (migrated.getProperty ("schemaVersion").toString() == "2" && migrated.getNumChildren() == 24,
             "Saving a migrated preset upgrades it to schema 2 with all 24 parameters");
    VoltAudioProcessor migratedAgain;
    require (migratedAgain.loadPresetFromFile (migratedFile), "Reload the upgraded schema-2 preset");
    expectValues (migratedAgain, expected, "Migration remains stable through save and reload");

    const auto reject = [&] (const juce::ValueTree& invalid, const std::string& label)
    {
        const auto file = temporary.path.getChildFile ("invalid-migration.volt");
        const auto xml = invalid.createXml();
        require (xml != nullptr && file.replaceWithText (xml->toString()), "Write invalid state fixture");
        require (! restored.loadPresetFromFile (file), label + " (preset)");
        expectValues (restored, expected, "Rejected preset leaves the previous tone unchanged");
        juce::MemoryBlock bytes;
        juce::AudioProcessor::copyXmlToBinary (*xml, bytes);
        restored.setStateInformation (bytes.getData(), static_cast<int> (bytes.getSize()));
        expectValues (restored, expected, label + " (DAW binary state is ignored)");
    };
    {
        auto bad = legacy.createCopy();
        bad.removeChild (4, nullptr);
        reject (bad, "Schema 1 rejects a missing original parameter");
    }
    {
        auto bad = legacy.createCopy();
        bad.getChild (1).setProperty ("id", "input", nullptr);
        reject (bad, "Schema 1 rejects duplicate original parameter identifiers");
    }
    {
        auto bad = legacy.createCopy();
        bad.getChild (0).setProperty ("id", "driveModel", nullptr);
        bad.getChild (0).setProperty ("value", 0.0f, nullptr);
        reject (bad, "Schema 1 accepts only the original 22 identifiers");
    }
    {
        auto bad = legacy.createCopy();
        bad.setProperty ("schemaVersion", 2, nullptr);
        reject (bad, "Schema 2 requires the new controls and never silently applies legacy defaults");
    }
    {
        auto bad = migrated.createCopy();
        bad.removeProperty ("schemaVersion", nullptr);
        reject (bad, "Missing schema version is rejected");
    }
    for (const auto version : { "1.5", "3" })
    {
        auto bad = migrated.createCopy();
        bad.setProperty ("schemaVersion", version, nullptr);
        reject (bad, "Fractional and unknown schema versions are rejected");
    }
    for (const auto choice : { 1.5f, 3.0f })
    {
        auto bad = migrated.createCopy();
        bad.getChildWithProperty ("id", "driveModel").setProperty ("value", choice, nullptr);
        reject (bad, "Fractional and out-of-range drive model choices are rejected");
    }
    {
        auto bad = migrated.createCopy();
        bad.getChildWithProperty ("id", "driveLevel").setProperty ("value", 19.0f, nullptr);
        reject (bad, "Out-of-range new drive level is rejected");
    }
    {
        auto bad = migrated.createCopy();
        bad.removeChild (bad.getChildWithProperty ("id", "driveLevel"), nullptr);
        reject (bad, "Schema 2 rejects a missing new parameter");
    }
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
    require (sliders.size() == 15, "Fifteen continuous controls include independent drive level");
    require (combos.size() == 4, "Preset, amplifier, cabinet and drive selectors are present");
    require (std::count_if (buttons.begin(), buttons.end(), [] (const juce::Button* button)
             { return button->getClickingTogglesState(); }) == 6,
             "Five effect toggles and master bypass remain present");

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
        { "gateEnabled", "Noise gate on/off" }, { "driveEnabled", "Drive pedal on/off" },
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
                               { "cabModel", "Cabinet model" }, { "driveModel", "Drive model" } })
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
    run ("Standalone mono input and plug-in stereo defaults", testStandaloneInputRouting);
    run ("Bus routing, zero blocks, latency and bypass", testBusLayoutsAndProcessing);
    run ("DAW binary state roundtrip and invalid-state preservation", testBinaryState);
    run ("User presets, locale parsing and invalid-file preservation", testPresetFiles);
    run ("Legacy 22-parameter state migration and schema validation", testLegacyStateMigration);
    run ("Native editor attachments and responsive layout", [&] { testEditorAttachments (screenshots); });
    std::cout << assertions << " assertions, " << failed << " failed sections\n";
    return failed == 0 ? 0 : 1;
}
