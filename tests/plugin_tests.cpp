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
constexpr std::array<const char*, 24> version2ParameterIds {{
    "input", "gateThreshold", "gateEnabled", "drive", "driveTone", "driveEnabled",
    "ampGain", "ampModel", "bass", "mid", "treble", "cabModel", "cabEnabled",
    "delayTime", "delayFeedback", "delayMix", "delayEnabled", "reverbSize",
    "reverbMix", "reverbEnabled", "output", "bypass", "driveModel", "driveLevel"
}};
constexpr std::array<const char*, 9> version3ParameterIds {{
    "centaurEnabled", "centaurDrive", "centaurTone", "centaurLevel",
    "ratEnabled", "ratDrive", "ratTone", "ratLevel", "pedalOrder"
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
    require (processor.getParameters().size() == 33, "Exactly 33 host parameters");
    for (std::size_t i = 0; i < version2ParameterIds.size(); ++i)
    {
        const auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*> (
            processor.getParameters()[static_cast<int> (i)]);
        require (parameter != nullptr && parameter->paramID == version2ParameterIds[i],
                 "Existing host parameter identifiers and order remain unchanged");
        require (parameter->getVersionHint() == (i < 22 ? 1 : 2),
                 "Existing AU parameter version hints remain 1 and 2");
    }
    for (std::size_t i = 0; i < version3ParameterIds.size(); ++i)
    {
        const auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*> (
            processor.getParameters()[static_cast<int> (version2ParameterIds.size() + i)]);
        require (parameter != nullptr && parameter->paramID == version3ParameterIds[i],
                 "Centaur, RAT and pedal order controls follow all 24 existing identifiers");
        require (parameter->getVersionHint() == 3,
                 "New pedal controls use version hint 3 for stable AU automation ordering");
    }
    require (processor.getLatencySamples() == 32, "Fixed latency is reported before prepareToPlay");
    require (processor.getNumPrograms() == 9, "Exactly nine factory programs");
    require (processor.getFactoryPresetNames().size() == 9, "Nine editor preset names");
    require (processor.getCurrentProgram() == 1, "Default host program retains factory index 1");
    require (processor.getCurrentPresetName() == volt::factoryPresets[1].name, "Default editor preset label");
    require (processor.getBypassParameter() == processor.parameters.getParameter ("bypass"),
             "Host bypass points at the actual bypass parameter");

    constexpr std::array<const char*, 9> expectedNames {{
        "Two-Rock Clean", "Centaur Edge", "Marshall Crunch", "Mesa Lead",
        "Ambient Two-Rock", "RAT Tight Metal", "TS9 Blues", "TS9 + Centaur", "TS9 + Centaur + RAT"
    }};
    // Fixed v0.2.0 values protect the seven shipped sounds against an accidental
    // change while adding the independently bypassed pedals and new presets.
    constexpr std::array<std::array<float, 24>, 7> version2FactoryValues {{
        {{ 0, -66, 1, 2.5f, 5, 0, 2.0f, 0, 0.8f, -0.8f, 1.5f, 0, 1, 380, 30, 18, 0, 45, 18, 1, -5, 0, 1, 0 }},
        {{ 0, -62, 1, 2.5f, 5.2f, 1, 4.2f, 0, 1, 1.2f, 1, 1, 1, 380, 30, 18, 0, 45, 12, 1, -7.5f, 0, 1, 2.0f }},
        {{ 0, -62, 1, 1.4f, 5.5f, 1, 5.8f, 1, 1, 2, 1.8f, 1, 1, 380, 30, 18, 0, 30, 8, 1, -11, 0, 0, 1.5f }},
        {{ 0, -56, 1, 1.2f, 5.2f, 1, 6.4f, 2, 2, 1, 0.5f, 2, 1, 330, 25, 17, 1, 45, 15, 1, -12.5f, 0, 0, 4.0f }},
        {{ 0, -62, 1, 2.5f, 5, 0, 2.4f, 0, 0, -1, 1.8f, 0, 1, 520, 44, 32, 1, 82, 36, 1, -8, 0, 1, 0 }},
        {{ 0, -48, 1, 6.8f, 3.8f, 1, 4.5f, 1, 1.8f, -1.0f, 0.6f, 2, 1, 380, 30, 18, 0, 25, 6, 1, -11, 0, 2, -2.0f }},
        {{ 0, -64, 1, 3.2f, 4.2f, 1, 4.0f, 0, 1.5f, 2.2f, -1.2f, 1, 1, 380, 30, 18, 0, 45, 9, 1, -8.5f, 0, 0, 2.0f }}
    }};
    for (int preset = 0; preset < 9; ++preset)
    {
        processor.setCurrentProgram (preset);
        require (processor.getCurrentProgram() == preset, "Host program follows selected factory");
        require (processor.getProgramName (preset) == expectedNames[static_cast<std::size_t> (preset)],
                 "Existing factory names and indexes are preserved, with the stack appended");
        require (processor.getCurrentPresetName() == processor.getProgramName (preset),
                 "Factory label matches the host program");
        expectValues (processor, volt::factoryPresets[static_cast<std::size_t> (preset)].values,
                      "Factory program values");
        if (preset < 7)
        {
            const auto values = readValues (processor);
            for (std::size_t i = 0; i < version2ParameterIds.size(); ++i)
                require (near (values[i], version2FactoryValues[static_cast<std::size_t> (preset)][i]),
                         std::string ("Existing factory sound retains historical parameter: ") + version2ParameterIds[i]);
            require (near (values[volt::index (volt::Param::centaurEnabled)], 0.0)
                     && near (values[volt::index (volt::Param::centaurDrive)], 2.5)
                     && near (values[volt::index (volt::Param::centaurTone)], 5.0)
                     && near (values[volt::index (volt::Param::centaurLevel)], 0.0)
                     && near (values[volt::index (volt::Param::ratEnabled)], 0.0)
                     && near (values[volt::index (volt::Param::ratDrive)], 5.0)
                     && near (values[volt::index (volt::Param::ratTone)], 4.5)
                     && near (values[volt::index (volt::Param::ratLevel)], 0.0)
                     && near (values[volt::index (volt::Param::pedalOrder)], 0.0),
                     "Existing factory programs retain both new pedals disabled at their defaults");
        }
        if (preset == 7)
            require (processor.parameters.getRawParameterValue ("driveEnabled")->load() > 0.5f
                     && near (processor.parameters.getRawParameterValue ("driveModel")->load(), 0.0)
                     && processor.parameters.getRawParameterValue ("centaurEnabled")->load() > 0.5f
                     && processor.parameters.getRawParameterValue ("ratEnabled")->load() < 0.5f,
                     "TS9 + Centaur enables its two pedals and leaves the separate RAT off");
    }
    require (processor.parameters.getRawParameterValue ("driveEnabled")->load() > 0.5f
             && near (processor.parameters.getRawParameterValue ("driveModel")->load(), 0.0)
             && processor.parameters.getRawParameterValue ("centaurEnabled")->load() > 0.5f
             && processor.parameters.getRawParameterValue ("ratEnabled")->load() > 0.5f,
             "The appended TS9 + Centaur + RAT preset enables all three pedals");

    processor.loadFactoryPreset (3);
    setValue (processor, "bass", 3.7f);
    require (processor.getCurrentPresetName() == "Custom", "Editing a parameter marks the tone Custom");
    require (processor.getCurrentProgram() == 3, "Custom keeps the last host factory index");
    processor.setCurrentProgram (0);
    expectValues (processor, volt::factoryPresets[0].values, "Factory zero after Custom");
    const auto previous = readValues (processor);
    processor.setCurrentProgram (-1);
    processor.loadFactoryPreset (9);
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
    setValue (original, "centaurEnabled", 1.0f);
    setValue (original, "centaurDrive", 6.31f);
    setValue (original, "centaurTone", 3.72f);
    setValue (original, "centaurLevel", 5.8f);
    setValue (original, "ratEnabled", 1.0f);
    setValue (original, "ratDrive", 8.43f);
    setValue (original, "ratTone", 2.81f);
    setValue (original, "ratLevel", -3.9f);
    setValue (original, "pedalOrder", 5.0f);
    const auto expected = readValues (original);
    juce::MemoryBlock state;
    original.getStateInformation (state);
    require (state.getSize() > 0 && state.getSize() < 65536, "Serialize compact DAW state");
    const auto stateXml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
    require (stateXml != nullptr, "DAW state contains valid XML");
    const auto savedState = juce::ValueTree::fromXml (*stateXml);
    require (savedState.getProperty ("schemaVersion").toString() == "3" && savedState.getNumChildren() == 33,
             "New DAW state saves schema 3 with all 33 parameters");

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
    setValue (processor, "centaurEnabled", 1.0f);
    setValue (processor, "centaurDrive", 4.83f);
    setValue (processor, "centaurTone", 7.16f);
    setValue (processor, "centaurLevel", -6.2f);
    setValue (processor, "ratEnabled", 1.0f);
    setValue (processor, "ratDrive", 3.16f);
    setValue (processor, "ratTone", 6.74f);
    setValue (processor, "ratLevel", 9.4f);
    setValue (processor, "pedalOrder", 3.0f);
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
    require (validState.getProperty ("schemaVersion").toString() == "3" && validState.getNumChildren() == 33,
             "New user presets save schema 3 with all 33 parameters");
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
    // Independent fixed fixtures represent both released schemas. Their values
    // intentionally differ from each other and from today's factory presets.
    constexpr std::array<float, 22> version1Values {{
        -3.4f, -65.2f, 1.0f, 4.21f, 6.37f, 1.0f, 5.46f, 2.0f,
        1.1f, -2.2f, 3.3f, 2.0f, 1.0f, 477.0f, 41.5f, 23.8f,
        1.0f, 62.3f, 17.2f, 0.0f, -15.6f, 0.0f
    }};
    constexpr std::array<float, 24> version2Values {{
        2.8f, -58.4f, 0.0f, 1.73f, 8.19f, 1.0f, 7.24f, 1.0f,
        -4.4f, 2.6f, -1.7f, 0.0f, 1.0f, 619.0f, 57.8f, 31.4f,
        1.0f, 73.6f, 26.1f, 1.0f, -11.7f, 0.0f, 2.0f, -6.8f
    }};
    const auto makeFixture = [] (int schema, const auto& values, int lastProgram)
    {
        juce::ValueTree state ("VOLT_STATE");
        state.setProperty ("schemaVersion", schema, nullptr);
        state.setProperty ("factoryPreset", -1, nullptr);
        state.setProperty ("lastFactoryProgram", lastProgram, nullptr);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            juce::ValueTree parameter ("PARAM");
            parameter.setProperty ("id", version2ParameterIds[i], nullptr);
            parameter.setProperty ("value", values[i], nullptr);
            state.addChild (parameter, -1, nullptr);
        }
        return state;
    };
    const auto expectedMigration = [] (const auto& values)
    {
        volt::ParameterValues expected {};
        std::copy (values.begin(), values.end(), expected.begin());
        // Explicit historical defaults, independent of the current factory
        // preset. Schema 1 additionally leaves driveModel and driveLevel at 0.
        expected[volt::index (volt::Param::centaurEnabled)] = 0.0f;
        expected[volt::index (volt::Param::centaurDrive)] = 2.5f;
        expected[volt::index (volt::Param::centaurTone)] = 5.0f;
        expected[volt::index (volt::Param::centaurLevel)] = 0.0f;
        expected[volt::index (volt::Param::ratEnabled)] = 0.0f;
        expected[volt::index (volt::Param::ratDrive)] = 5.0f;
        expected[volt::index (volt::Param::ratTone)] = 4.5f;
        expected[volt::index (volt::Param::ratLevel)] = 0.0f;
        expected[volt::index (volt::Param::pedalOrder)] = 0.0f;
        return expected;
    };
    const std::array<juce::ValueTree, 2> legacyStates {{
        makeFixture (1, version1Values, 3), makeFixture (2, version2Values, 5)
    }};
    const std::array<volt::ParameterValues, 2> expectedStates {{
        expectedMigration (version1Values), expectedMigration (version2Values)
    }};
    const auto seedNewControls = [] (VoltAudioProcessor& processor)
    {
        setValue (processor, "driveModel", 1.0f);
        setValue (processor, "driveLevel", 9.1f);
        setValue (processor, "centaurEnabled", 1.0f);
        setValue (processor, "centaurDrive", 9.13f);
        setValue (processor, "centaurTone", 1.72f);
        setValue (processor, "centaurLevel", 13.7f);
        setValue (processor, "ratEnabled", 1.0f);
        setValue (processor, "ratDrive", 8.21f);
        setValue (processor, "ratTone", 2.49f);
        setValue (processor, "ratLevel", -7.1f);
        setValue (processor, "pedalOrder", 5.0f);
    };

    juce::ValueTree migrated;
    for (std::size_t fixture = 0; fixture < legacyStates.size(); ++fixture)
    {
        const auto& legacy = legacyStates[fixture];
        const auto& expected = expectedStates[fixture];
        const auto schema = static_cast<int> (fixture) + 1;
        const auto label = "Schema " + std::to_string (schema);
        const auto lastProgram = fixture == 0 ? 3 : 5;
        const auto legacyFile = temporary.path.getChildFile ("legacy-schema-" + juce::String (schema) + ".volt");
        require (legacyFile.replaceWithText (legacy.createXml()->toString()), "Write fixed legacy preset fixture");
        VoltAudioProcessor restored;
        seedNewControls (restored);
        require (restored.loadPresetFromFile (legacyFile), label + " loads its exact historical parameter set");
        expectValues (restored, expected, label + " preset preserves old values and defaults only missing controls");
        require (restored.getCurrentProgram() == lastProgram && restored.getCurrentPresetName() == "Custom",
                 label + " preset preserves host program metadata and custom status");

        juce::MemoryBlock legacyBinary;
        juce::AudioProcessor::copyXmlToBinary (*legacy.createXml(), legacyBinary);
        VoltAudioProcessor binaryRestored;
        seedNewControls (binaryRestored);
        binaryRestored.setStateInformation (legacyBinary.getData(), static_cast<int> (legacyBinary.getSize()));
        expectValues (binaryRestored, expected, label + " DAW binary state preserves all historical values");
        require (binaryRestored.getCurrentProgram() == lastProgram && binaryRestored.getCurrentPresetName() == "Custom",
                 label + " DAW state preserves host program metadata and custom status");

        const auto migratedFile = temporary.path.getChildFile ("migrated-schema-" + juce::String (schema) + ".volt");
        require (restored.savePresetToFile (migratedFile), "Save migrated preset");
        const auto migratedXml = juce::XmlDocument::parse (migratedFile);
        require (migratedXml != nullptr, "Read migrated preset XML");
        migrated = juce::ValueTree::fromXml (*migratedXml);
        require (migrated.getProperty ("schemaVersion").toString() == "3" && migrated.getNumChildren() == 33,
                 label + " saves as schema 3 with all 33 parameters");
        VoltAudioProcessor migratedAgain;
        require (migratedAgain.loadPresetFromFile (migratedFile), "Reload upgraded schema-3 preset");
        expectValues (migratedAgain, expected, label + " migration stays stable through save and reload");
    }

    VoltAudioProcessor protectedState;
    protectedState.loadFactoryPreset (8);
    setValue (protectedState, "centaurLevel", -4.8f);
    const auto beforeInvalid = readValues (protectedState);
    const auto beforeProgram = protectedState.getCurrentProgram();
    const auto beforeName = protectedState.getCurrentPresetName();
    const auto reject = [&] (const juce::ValueTree& invalid, const std::string& label)
    {
        const auto file = temporary.path.getChildFile ("invalid-migration.volt");
        const auto xml = invalid.createXml();
        require (xml != nullptr && file.replaceWithText (xml->toString()), "Write invalid state fixture");
        require (! protectedState.loadPresetFromFile (file), label + " (preset)");
        expectValues (protectedState, beforeInvalid, "Rejected preset leaves all 33 parameters unchanged");
        require (protectedState.getCurrentProgram() == beforeProgram && protectedState.getCurrentPresetName() == beforeName,
                 "Rejected preset leaves host program and label unchanged");
        juce::MemoryBlock bytes;
        juce::AudioProcessor::copyXmlToBinary (*xml, bytes);
        protectedState.setStateInformation (bytes.getData(), static_cast<int> (bytes.getSize()));
        expectValues (protectedState, beforeInvalid, label + " (DAW binary state is ignored)");
        require (protectedState.getCurrentProgram() == beforeProgram && protectedState.getCurrentPresetName() == beforeName,
                 "Rejected DAW state leaves host program and label unchanged");
    };
    for (const auto& valid : { legacyStates[0], legacyStates[1], migrated })
    {
        const auto label = "Schema " + valid.getProperty ("schemaVersion").toString().toStdString();
        {
            auto bad = valid.createCopy();
            bad.removeChild (bad.getNumChildren() - 1, nullptr);
            reject (bad, label + " rejects a missing parameter");
        }
        {
            auto bad = valid.createCopy();
            bad.getChild (1).setProperty ("id", "input", nullptr);
            reject (bad, label + " rejects duplicate identifiers");
        }
        {
            auto bad = valid.createCopy();
            bad.getChild (0).setProperty ("id", "unknownControl", nullptr);
            reject (bad, label + " rejects unknown identifiers");
        }
        {
            auto bad = valid.createCopy();
            bad.getChild (0).removeProperty ("value", nullptr);
            reject (bad, label + " rejects a missing value");
        }
        for (const auto declaredSchema : { 1, 2, 3 })
        {
            if (valid.getProperty ("schemaVersion").toString() == juce::String (declaredSchema)) continue;
            auto bad = valid.createCopy();
            bad.setProperty ("schemaVersion", declaredSchema, nullptr);
            reject (bad, label + " cannot be relabeled as a different parameter schema");
        }
    }
    for (std::size_t fixture = 0; fixture < legacyStates.size(); ++fixture)
    {
        auto bad = legacyStates[fixture].createCopy();
        bad.getChild (0).setProperty ("id", fixture == 0 ? "driveModel" : "centaurEnabled", nullptr);
        bad.getChild (0).setProperty ("value", 0.0f, nullptr);
        reject (bad, "A legacy schema rejects identifiers introduced after that schema");
    }
    {
        auto bad = migrated.createCopy();
        bad.removeProperty ("schemaVersion", nullptr);
        reject (bad, "Missing schema version is rejected");
    }
    {
        auto bad = migrated.createCopy();
        while (bad.getNumChildren() > 28) bad.removeChild (bad.getNumChildren() - 1, nullptr);
        reject (bad, "Schema 3 rejects the unreleased 28-parameter intermediate format");
    }
    for (const auto version : { "1.5", "3.5", "4", "0" })
    {
        auto bad = migrated.createCopy();
        bad.setProperty ("schemaVersion", version, nullptr);
        reject (bad, "Fractional and unknown schema versions are rejected");
    }
    for (const auto& valid : { legacyStates[1], migrated })
    {
        for (const auto choice : { 1.5f, 3.0f })
        {
            auto bad = valid.createCopy();
            bad.getChildWithProperty ("id", "driveModel").setProperty ("value", choice, nullptr);
            reject (bad, "Legacy and current schemas reject invalid drive model choices");
        }
        auto bad = valid.createCopy();
        bad.getChildWithProperty ("id", "driveLevel").setProperty ("value", 19.0f, nullptr);
        reject (bad, "Legacy and current schemas reject out-of-range drive level");
    }
    const std::array<std::pair<const char*, float>, 10> invalidNewPedalValues {{
        { "centaurEnabled", 0.5f }, { "centaurEnabled", 2.0f },
        { "centaurDrive", 10.1f }, { "centaurTone", -0.1f }, { "centaurLevel", 18.1f },
        { "ratEnabled", 0.5f }, { "ratEnabled", 2.0f },
        { "ratDrive", 10.1f }, { "ratTone", -0.1f }, { "ratLevel", -18.1f }
    }};
    for (const auto& item : invalidNewPedalValues)
    {
        auto bad = migrated.createCopy();
        bad.getChildWithProperty ("id", item.first).setProperty ("value", item.second, nullptr);
        reject (bad, "Schema 3 rejects invalid pedal switch and continuous values");
    }
    for (const auto order : { -1.0f, 1.5f, 6.0f })
    {
        auto bad = migrated.createCopy();
        bad.getChildWithProperty ("id", "pedalOrder").setProperty ("value", order, nullptr);
        reject (bad, "Pedal order requires an integer choice from 0 through 5");
    }
    {
        auto bad = migrated.createCopy();
        bad.getChildWithProperty ("id", "centaurLevel").setProperty ("value", "NaN", nullptr);
        reject (bad, "Schema 3 rejects nonfinite Centaur values");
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
    require (sliders.size() == 21, "Twenty-one continuous controls include all three pedals' gain, tone and level");
    require (combos.size() == 5, "Preset, amplifier, cabinet, drive and pedal order selectors are present");
    require (std::count_if (buttons.begin(), buttons.end(), [] (const juce::Button* button)
             { return button->getClickingTogglesState(); }) == 8,
             "Seven effect toggles and master bypass are present");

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

    const std::array<std::pair<const char*, const char*>, 7> switches {{
        { "gateEnabled", "Noise gate on/off" }, { "driveEnabled", "Drive pedal on/off" },
        { "centaurEnabled", "Centaur pedal on/off" }, { "ratEnabled", "RAT pedal on/off" },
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
    auto* orderSelector = named (combos, "Pedal order");
    require (orderSelector != nullptr && orderSelector->getNumItems() == 6,
             "Find all six pedal order choices");
    const std::array<juce::Button*, 3> pedalSwitches {{
        named (buttons, "Drive pedal on/off"), named (buttons, "Centaur pedal on/off"),
        named (buttons, "RAT pedal on/off")
    }};
    for (const auto* button : pedalSwitches)
        require (button != nullptr, "Find each pedal switch for visible order checks");
    constexpr std::array<std::array<std::size_t, 3>, 6> expectedOrders {{
        { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 },
        { 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 }
    }};
    const auto expectVisibleOrder = [&] (int order)
    {
        std::array<int, 3> positions {};
        for (std::size_t pedal = 0; pedal < pedalSwitches.size(); ++pedal)
            positions[pedal] = editor->getLocalArea (pedalSwitches[pedal],
                pedalSwitches[pedal]->getLocalBounds()).getCentreX();
        const auto& permutation = expectedOrders[static_cast<std::size_t> (order)];
        require (positions[permutation[0]] < positions[permutation[1]]
                 && positions[permutation[1]] < positions[permutation[2]],
                 "Visible pedal cards follow the selected left-to-right signal order");
    };
    const std::array<std::pair<const char*, float>, 12> distinctPedalValues {{
        { "driveEnabled", 1.0f }, { "drive", 8.13f }, { "driveTone", 2.17f }, { "driveLevel", -3.2f },
        { "centaurEnabled", 1.0f }, { "centaurDrive", 1.82f }, { "centaurTone", 7.93f }, { "centaurLevel", 4.8f },
        { "ratEnabled", 1.0f }, { "ratDrive", 6.34f }, { "ratTone", 4.61f }, { "ratLevel", -5.6f }
    }};
    for (const auto& item : distinctPedalValues) setValue (processor, item.first, item.second);
    auto orderedValues = readValues (processor);
    for (int order = 0; order < 6; ++order)
    {
        require (orderSelector->getItemText (order) == volt::pedalOrderNames[static_cast<std::size_t> (order)],
                 "The order selector labels match the processor choices");
        orderSelector->setSelectedId (order + 1, juce::sendNotificationSync);
        orderedValues[volt::index (volt::Param::pedalOrder)] = static_cast<float> (order);
        expectValues (processor, orderedValues, "Changing order in the editor preserves every pedal setting");
        expectVisibleOrder (order);
        const auto automatedOrder = 5 - order;
        setValue (processor, "pedalOrder", static_cast<float> (automatedOrder));
        require (orderSelector->getSelectedId() == automatedOrder + 1,
                 "Host pedal order automation updates the selector");
        orderedValues[volt::index (volt::Param::pedalOrder)] = static_cast<float> (automatedOrder);
        expectValues (processor, orderedValues, "Automating order preserves all other parameter values");
        expectVisibleOrder (automatedOrder);
    }
    orderSelector->setSelectedId (5, juce::sendNotificationSync);
    auto bulkValues = readValues (processor);
    const std::array<std::pair<const char*, bool>, 2> bulkActions {{
        { "All pedals off", false }, { "All pedals on", true }
    }};
    for (const auto& action : bulkActions)
    {
        auto* button = named (buttons, action.first);
        require (button != nullptr && button->isEnabled() && ! button->getClickingTogglesState()
                 && static_cast<bool> (button->onClick),
                 std::string ("Find connected pedal action button: ") + action.first);
        // triggerClick posts an asynchronous command. Exercise the actual
        // registered click handler synchronously on this GUI test thread.
        button->onClick();
        const auto value = action.second ? 1.0f : 0.0f;
        for (const auto parameter : { volt::Param::driveEnabled, volt::Param::centaurEnabled, volt::Param::ratEnabled })
            bulkValues[volt::index (parameter)] = value;
        expectValues (processor, bulkValues, std::string (action.first) + " changes only the three pedal switches");
        for (const auto* pedal : pedalSwitches)
            require (pedal->getToggleState() == action.second, "Bulk pedal action updates all three visible switches");
        require (orderSelector->getSelectedId() == 5, "Bulk pedal actions preserve the selected order");
        expectVisibleOrder (4);
    }
    auto* preset = named (combos, "Factory preset");
    require (preset != nullptr, "Find factory preset selector");
    preset->setSelectedId (7, juce::sendNotificationSync);
    expectValues (processor, volt::factoryPresets[6].values, "Existing editor factory preset selection");
    preset->setSelectedId (8, juce::sendNotificationSync);
    expectValues (processor, volt::factoryPresets[7].values, "Editor selects the appended TS9 + Centaur preset");
    preset->setSelectedId (9, juce::sendNotificationSync);
    expectValues (processor, volt::factoryPresets[8].values, "Editor selects the three-pedal factory preset");
    require (processor.getCurrentPresetName() == "TS9 + Centaur + RAT",
             "The three-pedal preset is selected for native editor screenshots");
    for (const auto* name : { "Drive pedal on/off", "Centaur pedal on/off", "RAT pedal on/off" })
    {
        const auto* button = named (buttons, name);
        require (button != nullptr && button->getToggleState(),
                 "All three pedals are visibly enabled in the selected stack preset");
    }
    expectVisibleOrder (static_cast<int> (processor.parameters.getRawParameterValue ("pedalOrder")->load()));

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
    run ("Legacy 22/24-parameter state migration and schema validation", testLegacyStateMigration);
    run ("Native editor attachments and responsive layout", [&] { testEditorAttachments (screenshots); });
    std::cout << assertions << " assertions, " << failed << " failed sections\n";
    return failed == 0 ? 0 : 1;
}
