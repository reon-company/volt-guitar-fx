#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <locale>
#include <sstream>

namespace
{
constexpr std::size_t legacyParameterCount = 22;
constexpr std::size_t version2ParameterCount = 24;
constexpr int currentStateSchema = 3;
}

juce::AudioProcessorValueTreeState::ParameterLayout VoltAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (std::size_t i = 0; i < volt::parameterSpecs.size(); ++i)
    {
        const auto& spec = volt::parameterSpecs[i];
        // AU orders parameters by version hint: each release appends controls
        // after the existing parameters without changing their identifiers.
        const auto versionHint = i < legacyParameterCount ? 1 : (i < version2ParameterCount ? 2 : 3);
        const juce::ParameterID id { spec.id, versionHint };
        if (spec.kind == volt::ParameterSpec::boolean)
            layout.add (std::make_unique<juce::AudioParameterBool> (id, spec.name, spec.initial > 0.5f));
        else if (spec.kind == volt::ParameterSpec::ampChoice || spec.kind == volt::ParameterSpec::cabChoice
                 || spec.kind == volt::ParameterSpec::driveChoice || spec.kind == volt::ParameterSpec::orderChoice)
        {
            juce::StringArray choices;
            if (spec.kind == volt::ParameterSpec::orderChoice)
            {
                for (const auto* name : volt::pedalOrderNames) choices.add (name);
            }
            else
            {
                const auto& names = spec.kind == volt::ParameterSpec::ampChoice ? volt::ampNames
                                  : spec.kind == volt::ParameterSpec::cabChoice ? volt::cabNames : volt::driveNames;
                for (const auto* name : names) choices.add (name);
            }
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, spec.name, choices, static_cast<int>(spec.initial)));
        }
        else
        {
            juce::NormalisableRange<float> range { spec.minimum, spec.maximum, spec.step };
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                id, spec.name, range, spec.initial,
                juce::AudioParameterFloatAttributes().withLabel (spec.unit)));
        }
    }
    return layout;
}

VoltAudioProcessor::VoltAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "VOLT_STATE", createParameterLayout())
{
    // JUCE sets wrapperType in AudioProcessor's constructor before this body runs.
    // A guitar uses one selected hardware input in the standalone app; plug-in
    // hosts keep their existing stereo default and negotiate supported layouts.
    if (wrapperType == wrapperType_Standalone)
    {
        auto standaloneLayout = getBusesLayout();
        standaloneLayout.inputBuses.set (0, juce::AudioChannelSet::mono());
        const auto layoutApplied = setBusesLayout (standaloneLayout);
        jassert (layoutApplied);
        juce::ignoreUnused (layoutApplied);
    }

    for (std::size_t i = 0; i < volt::parameterCount; ++i)
    {
        parameterPointers[i] = parameters.getRawParameterValue (volt::parameterSpecs[i].id);
        parameters.addParameterListener (volt::parameterSpecs[i].id, this);
    }
    // FIR latency is fixed, so hosts can query the correct value even before prepareToPlay.
    setLatencySamples (engine.getLatencySamples());
    loadFactoryPreset (1);
}

VoltAudioProcessor::~VoltAudioProcessor()
{
    for (const auto& spec : volt::parameterSpecs) parameters.removeParameterListener (spec.id, this);
}

void VoltAudioProcessor::parameterChanged (const juce::String&, float)
{
    currentPreset.store (-1, std::memory_order_relaxed);
}

void VoltAudioProcessor::prepareToPlay (double sampleRate, int maximumBlockSamples)
{
    volt::ParameterValues values {};
    for (std::size_t i = 0; i < values.size(); ++i) values[i] = parameterPointers[i]->load (std::memory_order_relaxed);
    engine.setParameters (values);
    engine.prepare (sampleRate, maximumBlockSamples);
    setLatencySamples (engine.getLatencySamples());
}

void VoltAudioProcessor::releaseResources() { engine.reset(); }
void VoltAudioProcessor::reset() { engine.reset(); }

bool VoltAudioProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto in = layout.getMainInputChannelSet();
    const auto out = layout.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()))
        || (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::stereo());
}

void VoltAudioProcessor::process (juce::AudioBuffer<float>& buffer, bool forceBypass)
{
    const juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumSamples() == 0) return;
    const auto inputs = getTotalNumInputChannels();
    const auto outputs = getTotalNumOutputChannels();
    if (inputs == 1 && outputs == 2 && buffer.getNumChannels() >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    for (int channel = juce::jmax (inputs, 2); channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());
    volt::ParameterValues values {};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = parameterPointers[i]->load (std::memory_order_relaxed);
    if (forceBypass) values[volt::index(volt::Param::bypass)] = 1.0f;
    engine.setParameters (values);
    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (outputs, buffer.getNumChannels()), buffer.getNumSamples());
    inputPeak.store (engine.getInputPeak(), std::memory_order_relaxed);
    outputPeak.store (engine.getOutputPeak(), std::memory_order_relaxed);
    gateReductionDb.store (engine.getGateReductionDb(), std::memory_order_relaxed);
}

void VoltAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    midi.clear();
    process (buffer, false);
}

void VoltAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    midi.clear();
    process (buffer, true);
}

juce::AudioProcessorParameter* VoltAudioProcessor::getBypassParameter() const
{
    return parameters.getParameter ("bypass");
}

juce::AudioProcessorEditor* VoltAudioProcessor::createEditor() { return new VoltAudioProcessorEditor (*this); }

int VoltAudioProcessor::getCurrentProgram() { return lastFactoryProgram.load (std::memory_order_relaxed); }
void VoltAudioProcessor::setCurrentProgram (int preset) { applyFactoryPreset (preset, false); }
const juce::String VoltAudioProcessor::getProgramName (int preset)
{
    return juce::isPositiveAndBelow (preset, static_cast<int>(volt::factoryPresets.size()))
        ? volt::factoryPresets[static_cast<std::size_t>(preset)].name : juce::String();
}

juce::StringArray VoltAudioProcessor::getFactoryPresetNames() const
{
    juce::StringArray names;
    for (const auto& preset : volt::factoryPresets) names.add (preset.name);
    return names;
}

void VoltAudioProcessor::loadFactoryPreset (int preset)
{
    applyFactoryPreset (preset, true);
}

void VoltAudioProcessor::applyFactoryPreset (int preset, bool gestures)
{
    if (! juce::isPositiveAndBelow (preset, static_cast<int>(volt::factoryPresets.size()))) return;
    const auto& values = volt::factoryPresets[static_cast<std::size_t>(preset)].values;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        auto* parameter = parameters.getParameter (volt::parameterSpecs[i].id);
        if (gestures) parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (values[i]));
        if (gestures) parameter->endChangeGesture();
    }
    lastFactoryProgram.store (preset, std::memory_order_relaxed);
    currentPreset.store (preset, std::memory_order_relaxed);
}

juce::String VoltAudioProcessor::getCurrentPresetName() const
{
    const int preset = currentPreset.load (std::memory_order_relaxed);
    return juce::isPositiveAndBelow (preset, static_cast<int>(volt::factoryPresets.size()))
        ? juce::String (volt::factoryPresets[static_cast<std::size_t>(preset)].name) : juce::String ("Custom");
}

juce::ValueTree VoltAudioProcessor::captureState()
{
    auto state = parameters.copyState();
    state.setProperty ("schemaVersion", currentStateSchema, nullptr);
    state.setProperty ("factoryPreset", currentPreset.load (std::memory_order_relaxed), nullptr);
    state.setProperty ("lastFactoryProgram", lastFactoryProgram.load (std::memory_order_relaxed), nullptr);
    return state;
}

bool VoltAudioProcessor::restoreState (const juce::ValueTree& state)
{
    if (! state.isValid() || ! state.hasType ("VOLT_STATE") || ! state.hasProperty ("schemaVersion")) return false;
    const auto schemaText = state.getProperty ("schemaVersion").toString();
    std::size_t expectedParameters = 0;
    if (schemaText == "1") expectedParameters = legacyParameterCount;
    else if (schemaText == "2") expectedParameters = version2ParameterCount;
    else if (schemaText == juce::String (currentStateSchema)) expectedParameters = volt::parameterCount;
    else return false;
    if (state.getNumChildren() != static_cast<int> (expectedParameters)) return false;
    std::array<bool, volt::parameterCount> seen {};
    auto clean = juce::ValueTree ("VOLT_STATE");
    for (const auto& child : state)
    {
        if (! child.hasType ("PARAM") || child.getNumChildren() != 0) return false;
        const auto id = child.getProperty ("id").toString();
        std::size_t i = 0;
        while (i < volt::parameterCount && id != volt::parameterSpecs[i].id) ++i;
        if (i >= expectedParameters || seen[i] || ! child.hasProperty ("value")) return false;
        const auto text = child.getProperty ("value").toString();
        std::istringstream numeric (text.toStdString());
        numeric.imbue (std::locale::classic());
        double value = 0;
        if (! (numeric >> value) || ! (numeric >> std::ws).eof()) return false;
        const auto& spec = volt::parameterSpecs[i];
        if (! std::isfinite(value)
            || value < static_cast<double>(spec.minimum) - 0.001 || value > static_cast<double>(spec.maximum) + 0.001)
            return false;
        if (spec.kind != volt::ParameterSpec::continuous && std::abs (value - std::round (value)) > 0.001) return false;
        juce::ValueTree parameter ("PARAM");
        parameter.setProperty ("id", id, nullptr);
        parameter.setProperty ("value", juce::jlimit (spec.minimum, spec.maximum, static_cast<float>(value)), nullptr);
        clean.addChild (parameter, -1, nullptr);
        seen[i] = true;
    }
    if (! std::all_of (seen.begin(), seen.begin() + static_cast<std::ptrdiff_t> (expectedParameters),
                      [] (bool present) { return present; })) return false;
    // Schemas 1 and 2 contain exactly their original 22 and 24 controls. Add
    // only absent controls with their defaults, leaving Centaur and RAT off
    // and keeping the original pedal order.
    // Never overwrite a validated legacy value with a current factory preset.
    for (std::size_t i = expectedParameters; i < volt::parameterCount; ++i)
    {
        juce::ValueTree parameter ("PARAM");
        parameter.setProperty ("id", volt::parameterSpecs[i].id, nullptr);
        parameter.setProperty ("value", volt::parameterSpecs[i].initial, nullptr);
        clean.addChild (parameter, -1, nullptr);
    }
    parameters.replaceState (clean);
    const int preset = static_cast<int>(state.getProperty ("factoryPreset", -1));
    bool matches = juce::isPositiveAndBelow (preset, static_cast<int>(volt::factoryPresets.size()));
    if (matches)
        for (std::size_t i = 0; i < volt::parameterCount; ++i)
            matches = matches && std::abs (parameterPointers[i]->load (std::memory_order_relaxed)
                - volt::factoryPresets[static_cast<std::size_t>(preset)].values[i]) < 0.02f;
    currentPreset.store (matches ? preset : -1, std::memory_order_relaxed);
    lastFactoryProgram.store (juce::jlimit (0, static_cast<int>(volt::factoryPresets.size()) - 1,
        static_cast<int>(state.getProperty ("lastFactoryProgram", matches ? preset : 0))), std::memory_order_relaxed);
    return true;
}

void VoltAudioProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (const auto xml = captureState().createXml()) copyXmlToBinary (*xml, data);
}

void VoltAudioProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0 || size > 65536) return;
    if (const auto xml = getXmlFromBinary (data, size)) restoreState (juce::ValueTree::fromXml (*xml));
}

bool VoltAudioProcessor::savePresetToFile (const juce::File& file)
{
    if (const auto xml = captureState().createXml()) return file.replaceWithText (xml->toString());
    return false;
}

bool VoltAudioProcessor::loadPresetFromFile (const juce::File& file)
{
    if (! file.existsAsFile() || file.getSize() <= 0 || file.getSize() > 65536) return false;
    const auto xml = juce::XmlDocument::parse (file);
    return xml != nullptr && restoreState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoltAudioProcessor(); }
