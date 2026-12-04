#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Parameters.h"
#include "FactoryPresets.h"
#include "DspEngine.h"

class VoltAudioProcessor final : public juce::AudioProcessor,
                                 private juce::AudioProcessorValueTreeState::Listener
{
public:
    VoltAudioProcessor();
    ~VoltAudioProcessor() override;
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VOLT Guitar FX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 60.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override;
    int getNumPrograms() override { return static_cast<int>(volt::factoryPresets.size()); }
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::StringArray getFactoryPresetNames() const;
    void loadFactoryPreset (int index);
    juce::String getCurrentPresetName() const;
    bool savePresetToFile (const juce::File&);
    bool loadPresetFromFile (const juce::File&);

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, gateReductionDb { 0.0f };
    std::atomic<int> currentPreset { -1 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void parameterChanged (const juce::String&, float) override;
    void applyFactoryPreset (int preset, bool gestures);
    void process (juce::AudioBuffer<float>&, bool forceBypass);
    bool restoreState (const juce::ValueTree&);
    juce::ValueTree captureState();
    volt::DspEngine engine;
    std::array<std::atomic<float>*, volt::parameterCount> parameterPointers {};
    std::atomic<int> lastFactoryProgram { 1 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoltAudioProcessor)
};
