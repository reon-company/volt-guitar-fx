#include "PluginProcessor.h"
#include "Tuner.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <cmath>
#include <memory>

namespace
{
constexpr int toolbarHeight = 92;
const juce::Colour panelColour { 0xff171b21 };
const juce::Colour accentColour { 0xffffbd59 };

class AudioSettingsWindow final : public juce::DocumentWindow
{
public:
    AudioSettingsWindow (juce::AudioDeviceManager& manager, juce::Component* parent)
        : DocumentWindow ("Audio Settings", panelColour, closeButton)
    {
        setUsingNativeTitleBar (true);
        auto selector = std::make_unique<juce::AudioDeviceSelectorComponent> (
            manager, 1, 1, 2, 2, false, false, false, false);
        selector->setSize (540, 560);
        setContentOwned (selector.release(), true);
        setResizable (false, false);
        centreAroundComponent (parent, getWidth(), getHeight());
    }
    void closeButtonPressed() override { setVisible (false); }
};

// The tuner always receives raw input, even when audible monitoring is stopped.
class InputCallback final : public juce::AudioIODeviceCallback
{
public:
    InputCallback (juce::AudioProcessorPlayer& audioPlayer, volt::Tuner& pitchTuner)
        : player (audioPlayer), tuner (pitchTuner) {}

    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                           float* const* outputs, int numOutputs, int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override
    {
        const float* selectedInput = nullptr;
        for (int channel = 0; inputs != nullptr && channel < numInputs && selectedInput == nullptr; ++channel)
            selectedInput = inputs[channel];
        tuner.pushMono (selectedInput, numSamples);
        player.audioDeviceIOCallbackWithContext (inputs, numInputs, outputs, numOutputs, numSamples, context);
    }

    void audioDeviceAboutToStart (juce::AudioIODevice* device) override
    {
        tuner.setSampleRate (device != nullptr ? device->getCurrentSampleRate() : 48000.0);
        player.audioDeviceAboutToStart (device);
    }
    void audioDeviceStopped() override
    {
        player.audioDeviceStopped();
        tuner.setSampleRate (48000.0); // Also clears the previous pitch after device removal.
    }
    void audioDeviceError (const juce::String& message) override { player.audioDeviceError (message); }

private:
    juce::AudioProcessorPlayer& player;
    volt::Tuner& tuner;
};

class MainComponent final : public juce::Component,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    explicit MainComponent (juce::ApplicationProperties& applicationProperties)
        : properties (applicationProperties), inputCallback (player, tuner)
    {
        struct WrapperTypeScope
        {
            WrapperTypeScope() { juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone); }
            ~WrapperTypeScope() { juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined); }
        };
        {
            const WrapperTypeScope scope;
            processor = std::make_unique<VoltAudioProcessor>();
        }
        if (auto* settings = properties.getUserSettings())
        {
            juce::MemoryBlock state;
            if (state.fromBase64Encoding (settings->getValue ("processorState")) && state.getSize() > 0)
                processor->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        }
        editor.reset (processor->createEditorAndMakeActive());
        editor->setResizable (true, false);
        addAndMakeVisible (*editor);
        juce::Component* controls[] { &settingsButton, &monitorButton, &deviceLabel, &tunerLabel, &tunerDetail };
        for (auto* component : controls)
            addAndMakeVisible (component);
        settingsButton.setButtonText ("Audio Settings");
        monitorButton.setButtonText ("Start Monitoring");
        settingsButton.onClick = [this] { showSettings(); };
        monitorButton.onClick = [this] { setMonitoring (! monitoring); };
        deviceLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
        deviceLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
        tunerLabel.setColour (juce::Label::textColourId, accentColour);
        tunerLabel.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
        tunerLabel.setJustificationType (juce::Justification::centredLeft);
        tunerDetail.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
        tunerDetail.setFont (juce::Font (juce::FontOptions (12.0f)));
        tunerLabel.setText ("TUNER  --", juce::dontSendNotification);
        tunerDetail.setText ("Play a single note  /  A = 440 Hz", juce::dontSendNotification);
        setSize (1180, 760 + toolbarHeight);
        deviceManager.addChangeListener (this);
        deviceManager.addAudioCallback (&inputCallback);
        startTimerHz (20);

        if (juce::RuntimePermissions::isRequired (juce::RuntimePermissions::recordAudio)
            && ! juce::RuntimePermissions::isGranted (juce::RuntimePermissions::recordAudio))
        {
            const juce::Component::SafePointer<MainComponent> safeThis (this);
            juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio, [safeThis] (bool granted)
            {
                if (safeThis != nullptr)
                {
                    if (granted) safeThis->initialiseAudio();
                    else safeThis->deviceLabel.setText ("Allow audio input access in macOS Privacy & Security.", juce::dontSendNotification);
                }
            });
        }
        else
            initialiseAudio();
    }

    ~MainComponent() override
    {
        stopTimer();
        settingsWindow.reset();
        deviceManager.removeChangeListener (this);
        player.setProcessor (nullptr);
        deviceManager.removeAudioCallback (&inputCallback); // Stops tuner producers before destruction.
        saveState();
        deviceManager.closeAudioDevice();
        editor.reset();
        processor.reset();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (panelColour);
        const auto meter = juce::Rectangle<float> (static_cast<float> (getWidth() - 250), 68.0f, 225.0f, 6.0f);
        g.setColour (juce::Colour (0xff414852));
        g.fillRoundedRectangle (meter, 3.0f);
        g.setColour (juce::Colours::lightgrey);
        g.fillRect (meter.getCentreX() - 1.0f, meter.getY() - 3.0f, 2.0f, 12.0f);
        if (validPitch)
        {
            g.setColour (std::abs (cents) <= 5.0f ? juce::Colour (0xff80d6a5) : accentColour);
            const auto x = meter.getCentreX() + juce::jlimit (-50.0f, 50.0f, cents) / 50.0f * meter.getWidth() * 0.5f;
            g.fillEllipse (x - 4.0f, meter.getY() - 1.0f, 8.0f, 8.0f);
        }
    }

    void resized() override
    {
        settingsButton.setBounds (16, 12, 140, 30);
        monitorButton.setBounds (168, 12, 170, 30);
        deviceLabel.setBounds (16, 49, getWidth() - 310, 28);
        tunerLabel.setBounds (getWidth() - 280, 8, 260, 28);
        tunerDetail.setBounds (getWidth() - 280, 37, 260, 22);
        editor->setBounds (0, toolbarHeight, getWidth(), getHeight() - toolbarHeight);
    }

private:
    void initialiseAudio()
    {
        std::unique_ptr<juce::XmlElement> saved;
        if (auto* settings = properties.getUserSettings()) saved = settings->getXmlValue ("audioSetup");
        const auto error = deviceManager.initialise (1, 2, saved.get(), true);
        if (error.isNotEmpty())
            deviceLabel.setText (error + " — open Audio Settings.", juce::dontSendNotification);
        else
            deviceChanged();
    }

    bool enforceChannels()
    {
        auto* device = deviceManager.getCurrentAudioDevice();
        if (device == nullptr) return false;
        auto setup = deviceManager.getAudioDeviceSetup();
        const int availableInputs = device->getInputChannelNames().size();
        const int availableOutputs = device->getOutputChannelNames().size();
        if (availableInputs < 1 || availableOutputs < 2) return false;
        auto normalise = [] (juce::BigInteger& mask, int available, int required)
        {
            juce::BigInteger result;
            for (int i = 0; i < available && result.countNumberOfSetBits() < required; ++i)
                if (mask[i]) result.setBit (i);
            for (int i = 0; i < available && result.countNumberOfSetBits() < required; ++i)
                result.setBit (i);
            mask = result;
        };
        normalise (setup.inputChannels, availableInputs, 1);
        normalise (setup.outputChannels, availableOutputs, 2);
        setup.useDefaultInputChannels = false;
        setup.useDefaultOutputChannels = false;
        if (setup != deviceManager.getAudioDeviceSetup())
        {
            const auto error = deviceManager.setAudioDeviceSetup (setup, true);
            if (error.isNotEmpty())
            {
                deviceLabel.setText (error, juce::dontSendNotification);
                return false;
            }
        }
        device = deviceManager.getCurrentAudioDevice();
        return device != nullptr && device->getActiveInputChannels().countNumberOfSetBits() == 1
                                 && device->getActiveOutputChannels().countNumberOfSetBits() == 2;
    }

    void deviceChanged()
    {
        const bool wasMonitoring = monitoring;
        setMonitoring (false);
        if (! enforceChannels())
        {
            deviceLabel.setText ("Choose one guitar input and two output channels in Audio Settings.", juce::dontSendNotification);
            return;
        }
        if (wasMonitoring) setMonitoring (true);
        updateDeviceLabel();
    }

    void setMonitoring (bool shouldMonitor)
    {
        if (shouldMonitor && ! enforceChannels())
        {
            deviceLabel.setText ("Select an audio interface with one input and two outputs first.", juce::dontSendNotification);
            return;
        }
        player.setProcessor (shouldMonitor ? processor.get() : nullptr);
        monitoring = shouldMonitor;
        monitorButton.setButtonText (monitoring ? "Stop Monitoring" : "Start Monitoring");
        if (! monitoring)
        {
            processor->inputPeak.store (0.0f);
            processor->outputPeak.store (0.0f);
            processor->gateReductionDb.store (0.0f);
        }
        updateDeviceLabel();
    }

    void updateDeviceLabel()
    {
        auto* device = deviceManager.getCurrentAudioDevice();
        if (device == nullptr)
        {
            deviceLabel.setText ("Open Audio Settings and choose your audio interface.", juce::dontSendNotification);
            return;
        }
        const int channel = device->getActiveInputChannels().findNextSetBit (0);
        deviceLabel.setText (device->getName() + "  /  Input " + juce::String (channel + 1)
                            + " > Stereo  /  " + (monitoring ? "Monitoring on" : "Monitoring off; tuner active"),
                            juce::dontSendNotification);
    }

    void showSettings()
    {
        if (settingsWindow == nullptr)
            settingsWindow = std::make_unique<AudioSettingsWindow> (deviceManager, this);
        settingsWindow->setVisible (true);
        settingsWindow->toFront (true);
    }

    void saveState()
    {
        if (auto* settings = properties.getUserSettings())
        {
            if (auto xml = deviceManager.createStateXml()) settings->setValue ("audioSetup", xml.get());
            juce::MemoryBlock state;
            processor->getStateInformation (state);
            settings->setValue ("processorState", state.toBase64Encoding());
            settings->saveIfNeeded();
        }
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { deviceChanged(); }
    void timerCallback() override
    {
        const auto hz = tuner.getFrequencyHz();
        validPitch = std::isfinite (hz) && hz > 0.0;
        if (validPitch)
        {
            const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0);
            const int nearest = static_cast<int> (std::lround (midi));
            static constexpr const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const int note = ((nearest % 12) + 12) % 12;
            const int octave = static_cast<int> (std::floor (nearest / 12.0)) - 1;
            cents = static_cast<float> ((midi - nearest) * 100.0);
            tunerLabel.setText ("TUNER  " + juce::String (names[note]) + juce::String (octave), juce::dontSendNotification);
            tunerDetail.setText ((cents >= 0.0f ? "+" : "") + juce::String (cents, 1) + " cents  /  "
                                 + juce::String (hz, 1) + " Hz", juce::dontSendNotification);
        }
        else
        {
            tunerLabel.setText ("TUNER  --", juce::dontSendNotification);
            tunerDetail.setText ("Play a single note  /  A = 440 Hz", juce::dontSendNotification);
        }
        repaint (getWidth() - 290, 0, 290, toolbarHeight);
    }

    juce::ApplicationProperties& properties;
    std::unique_ptr<VoltAudioProcessor> processor;
    juce::AudioDeviceManager deviceManager;
    juce::AudioProcessorPlayer player;
    volt::Tuner tuner;
    InputCallback inputCallback;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::TextButton settingsButton, monitorButton;
    juce::Label deviceLabel, tunerLabel, tunerDetail;
    std::unique_ptr<AudioSettingsWindow> settingsWindow;
    bool monitoring = false, validPitch = false;
    float cents = 0.0f;
};

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow (juce::ApplicationProperties& applicationProperties)
        : DocumentWindow ("VOLT Guitar FX", panelColour, allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainComponent (applicationProperties), true);
        setResizable (true, false);
        setResizeLimits (944, 608 + toolbarHeight, 1770, 1140 + toolbarHeight);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }
    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class VoltStandaloneApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "VOLT Guitar FX"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return false; }
    void initialise (const juce::String&) override
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Standalone";
        options.filenameSuffix = ".settings";
        options.folderName = "VOLT Guitar FX";
        options.osxLibrarySubFolder = "Application Support";
        properties.setStorageParameters (options);
        mainWindow = std::make_unique<MainWindow> (properties);
    }
    void shutdown() override
    {
        mainWindow.reset();
        properties.saveIfNeeded();
    }
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override
    {
        if (mainWindow != nullptr) mainWindow->toFront (true);
    }
private:
    juce::ApplicationProperties properties;
    std::unique_ptr<MainWindow> mainWindow;
};
} // namespace

JUCE_CREATE_APPLICATION_DEFINE (VoltStandaloneApplication)
