#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Parameters.h"

#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace
{
constexpr int designWidth = 1180;
constexpr int designHeight = 760;
#if defined(JucePlugin_VersionString)
constexpr const char* pluginVersion = JucePlugin_VersionString;
#else
constexpr const char* pluginVersion = "0.3.0";
#endif
const juce::Colour background { 0xff141619 };
const juce::Colour surface { 0xff1c1f23 };
const juce::Colour line { 0xff35373a };
const juce::Colour ivory { 0xffeee9df };
const juce::Colour muted { 0xff92969b };
const juce::Colour accent { 0xffedac68 };
const juce::Colour mint { 0xff9bbfad };

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

void text (juce::Graphics& g, const juce::String& content,
           juce::Rectangle<float> bounds, float size, juce::Colour colour,
           bool bold = false, int justification = juce::Justification::centredLeft)
{
    g.setColour (colour);
    g.setFont (font (size, bold));
    g.drawText (content, bounds, justification, false);
}

void tracked (juce::Graphics& g, const juce::String& content,
              juce::Rectangle<float> bounds, float size, juce::Colour colour)
{
    g.setColour (colour);
    auto f = font (size, true);
    f.setExtraKerningFactor (0.12f);
    g.setFont (f);
    g.drawText (content, bounds, juce::Justification::centredLeft, false);
}

class VoltLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    VoltLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, ivory);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.35f));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff24272b));
        setColour (juce::PopupMenu::textColourId, ivory);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff4b3d2f));
        setColour (juce::PopupMenu::highlightedTextColourId, ivory);
        setColour (juce::ComboBox::textColourId, ivory);
        setColour (juce::TextEditor::textColourId, ivory);
        setColour (juce::TextEditor::backgroundColourId, surface);
        setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.4f));
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff303338));
        setColour (juce::TooltipWindow::textColourId, ivory);
        setColour (juce::TooltipWindow::outlineColourId, line);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    juce::Font getPopupMenuFont() override { return font (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (12.0f, true); }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* label = juce::LookAndFeel_V4::createSliderTextBox (slider);
        label->setFont (font (12.0f));
        return label;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float value, float start, float end, juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                             static_cast<float> (width), static_cast<float> (height));
        const bool compact = juce::jmin (bounds.getWidth(), bounds.getHeight()) < 100.0f;
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - (compact ? 4.0f : 8.0f);
        const auto centre = bounds.getCentre();
        const auto angle = start + value * (end - start);
        const auto ringRadius = radius - 1.0f;

        juce::Path rail;
        rail.addCentredArc (centre.x, centre.y, ringRadius, ringRadius, 0.0f, start, end, true);
        g.setColour (juce::Colour (0xff3c3f43));
        g.strokePath (rail, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
        juce::Path fill;
        fill.addCentredArc (centre.x, centre.y, ringRadius, ringRadius, 0.0f, start, angle, true);
        g.setColour (slider.isEnabled() ? accent : muted);
        g.strokePath (fill, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

        const auto dialRadius = radius - (compact ? 5.0f : 8.0f);
        const auto dial = juce::Rectangle<float> (dialRadius * 2.0f, dialRadius * 2.0f)
                             .withCentre (centre);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillEllipse (dial.translated (0.0f, 3.0f).expanded (1.5f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff45494d), dial.getTopLeft(),
                                                juce::Colour (0xff25282c), dial.getBottomRight(), false));
        g.fillEllipse (dial);
        g.setColour (juce::Colour (0xff55595d));
        g.drawEllipse (dial.reduced (0.5f), 0.8f);
        g.setColour (juce::Colours::black.withAlpha (0.20f));
        g.drawEllipse (dial.reduced (3.5f), 0.6f);

        const auto point = centre + juce::Point<float> (std::sin (angle), -std::cos (angle))
                                        * (dialRadius - 4.0f);
        const auto inner = centre + juce::Point<float> (std::sin (angle), -std::cos (angle))
                                        * (dialRadius * 0.51f);
        g.setColour (ivory);
        g.drawLine ({ inner, point }, 2.5f);

        if (slider.hasKeyboardFocus (true))
        {
            g.setColour (accent.withAlpha (0.5f));
            g.drawEllipse (dial.expanded (6.0f), 1.0f);
        }
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float position, float, float, juce::Slider::SliderStyle,
                           juce::Slider& slider) override
    {
        const auto centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const auto xStart = static_cast<float> (x);
        const auto xEnd = static_cast<float> (x + width);
        g.setColour (line);
        g.drawLine (xStart, centreY, xEnd, centreY, 3.0f);
        g.setColour (accent.withAlpha (0.65f));
        g.drawLine (xStart, centreY, position, centreY, 3.0f);
        g.setColour (slider.hasKeyboardFocus (true) ? accent : ivory);
        g.fillRoundedRectangle (position - 3.0f, centreY - 7.0f, 6.0f, 14.0f, 2.0f);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float> (0, 0, static_cast<float> (width),
                                             static_cast<float> (height)).reduced (0.5f);
        g.setColour (juce::Colour (0xff24272b));
        g.fillRoundedRectangle (bounds, 6.0f);
        g.setColour (box.hasKeyboardFocus (true) ? accent : juce::Colour (0xff404246));
        g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
        juce::Path arrow;
        const auto arrowX = static_cast<float> (width) - 19.0f;
        const auto arrowY = static_cast<float> (height) * 0.5f;
        arrow.startNewSubPath (arrowX - 4.0f, arrowY - 2.0f);
        arrow.lineTo (arrowX, arrowY + 2.0f);
        arrow.lineTo (arrowX + 4.0f, arrowY - 2.0f);
        g.setColour (muted);
        g.strokePath (arrow, juce::PathStrokeType (1.4f));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (12, 0, box.getWidth() - 35, box.getHeight());
        label.setFont (getComboBoxFont (box));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour&, bool hover, bool down) override
    {
        const bool master = button.getProperties().getWithDefault ("master", false);
        const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto fill = master && ! button.getToggleState() ? accent : juce::Colour (0xff26292d);
        if (hover) fill = fill.brighter (0.12f);
        if (down) fill = fill.darker (0.10f);
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, master ? 8.0f : 6.0f);
        g.setColour (button.hasKeyboardFocus (true) ? ivory : (master ? fill.brighter (0.1f) : line));
        g.drawRoundedRectangle (bounds, master ? 8.0f : 6.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        const bool master = button.getProperties().getWithDefault ("master", false);
        text (g, button.getButtonText(), button.getLocalBounds().toFloat(),
              master ? 13.0f : 11.0f,
              master && ! button.getToggleState() ? background : ivory, true,
              juce::Justification::centred);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool hover, bool) override
    {
        auto area = button.getLocalBounds().toFloat().reduced (2.0f, 4.0f);
        const bool on = button.getToggleState();
        g.setColour (on ? accent.withAlpha (0.25f) : juce::Colour (0xff2b2f33));
        g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
        g.setColour (button.hasKeyboardFocus (true) ? ivory : (on ? accent : line));
        g.drawRoundedRectangle (area, area.getHeight() * 0.5f, 1.0f);
        const float diameter = area.getHeight() - 6.0f;
        const float x = on ? area.getRight() - diameter - 3.0f : area.getX() + 3.0f;
        g.setColour (on ? accent : (hover ? ivory : muted));
        g.fillEllipse (x, area.getY() + 3.0f, diameter, diameter);
    }
};

struct Canvas final : juce::Component
{
    std::function<void (juce::Graphics&)> painter;
    void paint (juce::Graphics& g) override { if (painter) painter (g); }
};

class BypassButton final : public juce::TextButton
{
public:
    BypassButton() : juce::TextButton ("EFFECTS ON") {}

    bool keyPressed (const juce::KeyPress& key) override
    {
        // Restrict Space to the focused control so that the plug-in does not
        // hijack a DAW's transport shortcut elsewhere in the editor.
        if (isEnabled() && key.isKeyCode (juce::KeyPress::spaceKey))
        {
            triggerClick();
            return true;
        }
        return juce::TextButton::keyPressed (key);
    }
};

class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, volt::Param param,
          juce::String label, juce::String help)
        : caption (std::move (label))
    {
        const auto& spec = volt::parameterSpecs[volt::index (param)];
        slider.setName (spec.name);
        slider.setTitle (spec.name);
        slider.setDescription (help);
        slider.setTooltip (help + "\nDouble-click to reset. Shift-drag for fine adjustment.");
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                    juce::MathConstants<float>::pi * 2.8f, true);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 22);
        slider.setRange (spec.minimum, spec.maximum, spec.step);
        slider.setDoubleClickReturnValue (true, spec.initial);
        slider.setVelocityBasedMode (false);
        slider.setMouseDragSensitivity (160);
        slider.setScrollWheelEnabled (false);
        addAndMakeVisible (slider);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
            (state, spec.id, slider);
        const juce::String unit (spec.unit);
        slider.textFromValueFunction = [unit] (double v)
        {
            auto formatted = juce::String (v, unit == "ms" ? 0 : 1);
            if (unit.isNotEmpty()) formatted += " " + unit;
            return formatted;
        };
        slider.valueFromTextFunction = [] (const juce::String& value) { return value.getDoubleValue(); };
        slider.updateText();
    }

    void paint (juce::Graphics& g) override
    {
        text (g, caption, { 0.0f, 0.0f, static_cast<float> (getWidth()), 18.0f },
              10.0f, muted, true, juce::Justification::centred);
    }

    void resized() override
    {
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (84, getWidth()), 22);
        slider.setBounds (getLocalBounds().withTrimmedTop (20));
    }

private:
    juce::String caption;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

void drawMeter (juce::Graphics& g, juce::Rectangle<float> bounds, float level,
                juce::Colour colour, bool clipping)
{
    const auto db = juce::Decibels::gainToDecibels (level, -60.0f);
    const auto fraction = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    constexpr int segments = 36;
    const auto width = bounds.getWidth() / static_cast<float> (segments);
    for (int i = 0; i < segments; ++i)
    {
        const auto lit = static_cast<float> (i) / static_cast<float> (segments) < fraction;
        auto tint = i > 32 ? juce::Colour (0xffe77967) : (i > 27 ? accent : colour);
        g.setColour (lit ? tint : juce::Colour (0xff33373a));
        g.fillRoundedRectangle (bounds.getX() + static_cast<float> (i) * width,
                                bounds.getY(), width - 2.0f, bounds.getHeight(), 1.0f);
    }
    if (clipping)
    {
        g.setColour (juce::Colour (0xfff08068));
        g.fillEllipse (bounds.getRight() + 6.0f, bounds.getY(), bounds.getHeight(), bounds.getHeight());
    }
}
}

struct VoltAudioProcessorEditor::Impl
{
    VoltAudioProcessorEditor& editor;
    VoltAudioProcessor& processor;
    VoltLookAndFeel look;
    Canvas canvas;
    juce::TooltipWindow tooltip { &editor, 700 };
    juce::ComboBox presets, ampModel, cabinet, driveModel, pedalOrder;
    juce::TextButton save { "SAVE" }, load { "LOAD" };
    juce::TextButton allPedalsOn { "ALL ON" }, allPedalsOff { "ALL OFF" };
    BypassButton bypass;
    juce::ToggleButton gateOn, driveOn, centaurOn, ratOn, cabinetOn, delayOn, reverbOn;
    juce::Slider input, gate, output;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> faders;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampAttachment, cabAttachment, driveAttachment, orderAttachment;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::String lastPresetName, statusMessage;
    int statusTicks = 0, inputClipTicks = 0, outputClipTicks = 0, ampIndex = 1, cabIndex = 1, orderIndex = 0;
    std::array<int, 3> pedalX { 24, 407, 790 };
    float inputLevel = 0.0f, outputLevel = 0.0f, reduction = 0.0f;

    Impl (VoltAudioProcessorEditor& parent, VoltAudioProcessor& p) : editor (parent), processor (p)
    {
        canvas.setLookAndFeel (&look);
        tooltip.setLookAndFeel (&look);
        canvas.setOpaque (true);
        canvas.painter = [this] (juce::Graphics& g) { paint (g); };
        editor.addAndMakeVisible (canvas);

        presets.setName ("Factory preset");
        presets.setTitle ("Factory preset");
        presets.setTooltip ("Choose a starting tone. SAVE and LOAD use .volt preset files.");
        presets.addItemList (processor.getFactoryPresetNames(), 1);
        presets.onChange = [this]
        {
            const int selected = presets.getSelectedId() - 1;
            if (selected >= 0) processor.loadFactoryPreset (selected);
        };
        canvas.addAndMakeVisible (presets);
        canvas.addAndMakeVisible (save);
        canvas.addAndMakeVisible (load);
        save.setTooltip ("Save all settings to a .volt preset file.");
        load.setTooltip ("Load a previously saved .volt preset file.");
        save.onClick = [this] { choosePresetFile (true); };
        load.onClick = [this] { choosePresetFile (false); };

        bypass.getProperties().set ("master", true);
        bypass.setClickingTogglesState (true);
        bypass.setTitle ("Master bypass");
        bypass.setDescription ("Toggle the entire effect chain. Focus this button and press Space or Return.");
        bypass.setTooltip ("Bypass the entire effect chain. The original input is passed through.");
        canvas.addAndMakeVisible (bypass);
        buttons.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>
                           (processor.parameters, "bypass", bypass));

        ampModel.setName ("Amplifier model");
        ampModel.setTitle ("Amplifier model");
        ampModel.setTooltip ("Choose a voicing inspired by Two-Rock Classic Reverb, Marshall JCM800 or Mesa/Boogie Dual Rectifier.");
        for (std::size_t i = 0; i < volt::ampNames.size(); ++i)
            ampModel.addItem (volt::ampNames[i], static_cast<int> (i + 1));
        canvas.addAndMakeVisible (ampModel);
        ampAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
            (processor.parameters, "ampModel", ampModel);

        driveModel.setName ("Drive model");
        driveModel.setTitle ("Drive model");
        driveModel.setTooltip ("Drive 1: choose TS9-, Centaur- or RAT-inspired voicing. Pedal order controls its position relative to the independent Centaur and RAT pedals.");
        for (std::size_t i = 0; i < volt::driveNames.size(); ++i)
            driveModel.addItem (volt::driveNames[i], static_cast<int> (i + 1));
        canvas.addAndMakeVisible (driveModel);
        driveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
            (processor.parameters, "driveModel", driveModel);

        pedalOrder.setName ("Pedal order");
        pedalOrder.setTitle ("Pedal order");
        pedalOrder.setTooltip ("Choose the left-to-right signal order of all three pedals before the amplifier. Each pedal keeps its own settings and on/off state.");
        for (std::size_t i = 0; i < volt::pedalOrderNames.size(); ++i)
            pedalOrder.addItem (volt::pedalOrderNames[i], static_cast<int> (i + 1));
        canvas.addAndMakeVisible (pedalOrder);
        orderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
            (processor.parameters, "pedalOrder", pedalOrder);
        allPedalsOn.setName ("All pedals on");
        allPedalsOn.setTitle ("All pedals on");
        allPedalsOn.setTooltip ("Turn Drive 1, Centaur and RAT on together. Their settings and order stay unchanged.");
        allPedalsOff.setName ("All pedals off");
        allPedalsOff.setTitle ("All pedals off");
        allPedalsOff.setTooltip ("Turn Drive 1, Centaur and RAT off together. Their settings and order stay unchanged.");
        allPedalsOn.onClick = [this] { setAllPedalsEnabled (true); };
        allPedalsOff.onClick = [this] { setAllPedalsEnabled (false); };
        canvas.addAndMakeVisible (allPedalsOn);
        canvas.addAndMakeVisible (allPedalsOff);

        cabinet.setName ("Cabinet model");
        cabinet.setTitle ("Cabinet model");
        cabinet.setTooltip ("Select the algorithmic cabinet filter. This version does not load IR files.");
        for (std::size_t i = 0; i < volt::cabNames.size(); ++i)
            cabinet.addItem (volt::cabNames[i], static_cast<int> (i + 1));
        canvas.addAndMakeVisible (cabinet);
        cabAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
            (processor.parameters, "cabModel", cabinet);

        addSwitch (gateOn, "gateEnabled", "Noise gate on/off");
        addSwitch (driveOn, "driveEnabled", "Drive pedal on/off");
        driveOn.setTooltip ("Drive 1 on/off. Stack this selectable drive with the independent Centaur and RAT pedals in the selected order.");
        addSwitch (centaurOn, "centaurEnabled", "Centaur pedal on/off");
        centaurOn.setTooltip ("Independent Centaur-inspired pedal on/off. Its position follows Pedal order; its Drive, Tone and Level settings stay with this pedal.");
        addSwitch (ratOn, "ratEnabled", "RAT pedal on/off");
        ratOn.setTooltip ("Independent RAT-inspired distortion on/off. Turn all three pedals on to stack them in the selected order.");
        addSwitch (cabinetOn, "cabEnabled", "Cabinet filter on/off");
        addSwitch (delayOn, "delayEnabled", "Delay on/off");
        addSwitch (reverbOn, "reverbEnabled", "Reverb on/off");

        addKnob (volt::Param::ampGain, "GAIN", "Amplifier saturation and gain.");
        addKnob (volt::Param::bass, "BASS", "Low-frequency tone control.");
        addKnob (volt::Param::mid, "MID", "Mid-frequency tone control.");
        addKnob (volt::Param::treble, "TREBLE", "High-frequency tone control.");
        addKnob (volt::Param::drive, "DRIVE", "Drive 1 gain and distortion at its selected position in the pedal chain.");
        addKnob (volt::Param::driveTone, "TONE", "Drive 1 brightness. Higher values add more high frequencies.");
        addKnob (volt::Param::delayTime, "TIME", "Delay time in milliseconds. Free-running; no tempo sync.");
        addKnob (volt::Param::delayFeedback, "FEEDBACK", "Amount of delayed sound fed back into the delay.");
        addKnob (volt::Param::delayMix, "MIX", "Balance of dry and delayed sound.");
        addKnob (volt::Param::reverbSize, "SIZE", "Reverberation space and decay character.");
        addKnob (volt::Param::reverbMix, "MIX", "Balance of dry and reverberated sound.");
        addKnob (volt::Param::driveLevel, "LEVEL", "Drive 1 output level in dB. Higher levels push the next enabled pedal or amplifier harder.");
        addKnob (volt::Param::centaurDrive, "DRIVE", "Independent Centaur pedal gain and distortion.");
        addKnob (volt::Param::centaurTone, "TONE", "Centaur brightness. Higher values add more high frequencies.");
        addKnob (volt::Param::centaurLevel, "LEVEL", "Centaur output level in dB, feeding the next enabled pedal or amplifier.");
        addKnob (volt::Param::ratDrive, "DRIVE", "Independent RAT pedal gain and distortion.");
        addKnob (volt::Param::ratTone, "TONE", "RAT brightness. Higher values add more high frequencies.");
        addKnob (volt::Param::ratLevel, "LEVEL", "RAT output level in dB, feeding the next enabled pedal or amplifier.");

        addFader (input, volt::Param::input, "Input gain before the gate and amplifier.");
        addFader (gate, volt::Param::gateThreshold, "Noise gate threshold. Lower values preserve quieter notes.");
        addFader (output, volt::Param::output, "Final output gain after all effects.");
        pedalOrder.onChange = [this]
        {
            orderIndex = juce::jlimit (0, 5, pedalOrder.getSelectedItemIndex());
            layoutPedals();
            canvas.repaint();
        };
        layout();
        tick();
    }

    ~Impl()
    {
        fileChooser.reset();
        tooltip.setLookAndFeel (nullptr);
        canvas.setLookAndFeel (nullptr);
    }

    void addKnob (volt::Param param, const juce::String& label, const juce::String& help)
    {
        auto knob = std::make_unique<Knob> (processor.parameters, param, label, help);
        canvas.addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }

    void setAllPedalsEnabled (bool enabled)
    {
        for (const auto* id : { "driveEnabled", "centaurEnabled", "ratEnabled" })
            if (auto* parameter = processor.parameters.getParameter (id))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost (enabled ? 1.0f : 0.0f);
                parameter->endChangeGesture();
            }
    }

    void addSwitch (juce::ToggleButton& button, const char* id, const juce::String& help)
    {
        button.setName (help);
        button.setTitle (help);
        button.setTooltip (help);
        button.setButtonText (help);
        canvas.addAndMakeVisible (button);
        buttons.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>
                           (processor.parameters, id, button));
    }

    void addFader (juce::Slider& slider, volt::Param param, const juce::String& help)
    {
        const auto& spec = volt::parameterSpecs[volt::index (param)];
        slider.setName (spec.name);
        slider.setTitle (spec.name);
        slider.setTooltip (help + " Double-click to reset.");
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 24);
        slider.setRange (spec.minimum, spec.maximum, spec.step);
        slider.setDoubleClickReturnValue (true, spec.initial);
        slider.setScrollWheelEnabled (false);
        canvas.addAndMakeVisible (slider);
        faders.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                         (processor.parameters, spec.id, slider));
        slider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " dB"; };
        slider.valueFromTextFunction = [] (const juce::String& v) { return v.getDoubleValue(); };
        slider.updateText();
    }

    void layout()
    {
        presets.setBounds (376, 38, 324, 38);
        load.setBounds (712, 38, 64, 38);
        save.setBounds (786, 38, 64, 38);
        bypass.setBounds (982, 29, 174, 47);
        ampModel.setBounds (48, 232, 307, 28);
        for (int i = 0; i < 4; ++i)
            knobs[static_cast<std::size_t> (i)]->setBounds (410 + i * 178, 139, 152, 125);
        pedalOrder.setBounds (174, 280, 400, 28);
        allPedalsOn.setBounds (966, 280, 90, 28);
        allPedalsOff.setBounds (1066, 280, 90, 28);
        layoutPedals();
        cabinetOn.setBounds (339, 510, 35, 28);
        delayOn.setBounds (722, 510, 35, 28);
        reverbOn.setBounds (1105, 510, 35, 28);
        cabinet.setBounds (129, 510, 205, 28);
        knobs[6]->setBounds (421, 536, 108, 108);
        knobs[7]->setBounds (536, 536, 108, 108);
        knobs[8]->setBounds (651, 536, 108, 108);
        knobs[9]->setBounds (818, 536, 144, 108);
        knobs[10]->setBounds (984, 536, 144, 108);
        input.setBounds (101, 666, 244, 30);
        gateOn.setBounds (399, 670, 39, 26);
        gate.setBounds (511, 666, 231, 30);
        output.setBounds (860, 666, 277, 30);
    }

    void layoutPedals()
    {
        const auto& order = volt::pedalOrders[static_cast<std::size_t> (orderIndex)];
        for (std::size_t slot = 0; slot < order.size(); ++slot)
            pedalX[static_cast<std::size_t> (order[slot])] = 24 + static_cast<int> (slot) * 383;

        const std::array<juce::ToggleButton*, 3> switches { &driveOn, &centaurOn, &ratOn };
        constexpr std::array<std::array<std::size_t, 3>, 3> pedalKnobs {{
            { 4, 5, 11 }, { 12, 13, 14 }, { 15, 16, 17 }
        }};
        for (std::size_t pedal = 0; pedal < pedalX.size(); ++pedal)
        {
            switches[pedal]->setBounds (pedalX[pedal] + 315, 330, 35, 28);
            for (std::size_t knob = 0; knob < pedalKnobs[pedal].size(); ++knob)
                knobs[pedalKnobs[pedal][knob]]->setBounds
                    (pedalX[pedal] + 14 + static_cast<int> (knob) * 115, 362, 108, 119);
        }
        driveModel.setBounds (pedalX[0] + 104, 330, 205, 28);
    }

    void choosePresetFile (bool saving)
    {
        if (fileChooser != nullptr) return;
        auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        auto initial = saving ? folder.getChildFile ("My VOLT Tone.volt") : folder;
        fileChooser = std::make_unique<juce::FileChooser>
            (saving ? "Save VOLT preset" : "Load VOLT preset", initial, "*.volt", true);
        const auto flags = saving ? (juce::FileBrowserComponent::saveMode
                                    | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting)
                                  : (juce::FileBrowserComponent::openMode
                                    | juce::FileBrowserComponent::canSelectFiles);
        juce::Component::SafePointer<VoltAudioProcessorEditor> safeEditor (&editor);
        fileChooser->launchAsync (flags, [safeEditor, saving] (const juce::FileChooser& chooser)
        {
            if (safeEditor == nullptr) return;
            auto& state = *safeEditor->impl;
            const auto chosen = chooser.getResult();
            if (chosen != juce::File {})
            {
                const auto selected = saving ? chosen.withFileExtension ("volt") : chosen;
                // The native chooser confirms replacement of its selected path, but adding
                // the .volt suffix may name a different existing file. Confirm that exact
                // destination before writing it; never overwrite it silently.
                if (saving && selected != chosen && selected.existsAsFile())
                {
                    juce::AlertWindow::showAsync (
                        juce::MessageBoxOptions()
                            .withIconType (juce::MessageBoxIconType::WarningIcon)
                            .withTitle ("Replace preset?")
                            .withMessage ("A preset named \"" + selected.getFileName()
                                          + "\" already exists. Replace this file?")
                            .withButton ("Replace")
                            .withButton ("Cancel")
                            .withAssociatedComponent (safeEditor.getComponent()),
                        [safeEditor, selected] (int result)
                        {
                            if (safeEditor != nullptr && result == 1)
                                safeEditor->impl->readOrWritePreset (selected, true);
                        });
                }
                else
                {
                    state.readOrWritePreset (selected, saving);
                }
            }
            // Destroy on the next message-loop turn, after the callback unwinds.
            juce::MessageManager::callAsync ([safeEditor]
            {
                if (safeEditor != nullptr) safeEditor->impl->fileChooser.reset();
            });
        });
    }

    void readOrWritePreset (const juce::File& selected, bool saving)
    {
        const bool succeeded = saving ? processor.savePresetToFile (selected)
                                      : processor.loadPresetFromFile (selected);
        statusMessage = succeeded ? (saving ? "PRESET SAVED" : "PRESET LOADED")
                                  : (saving ? "PRESET COULD NOT BE SAVED" : "INVALID PRESET FILE");
        statusTicks = 150;
    }

    void tick()
    {
        const auto in = processor.inputPeak.load (std::memory_order_relaxed);
        const auto out = processor.outputPeak.load (std::memory_order_relaxed);
        inputLevel = juce::jmax (in, inputLevel * 0.84f);
        outputLevel = juce::jmax (out, outputLevel * 0.84f);
        reduction = processor.gateReductionDb.load (std::memory_order_relaxed);
        if (in >= 0.999f) inputClipTicks = 45;
        if (out >= 0.999f) outputClipTicks = 45;
        if (inputClipTicks > 0) --inputClipTicks;
        if (outputClipTicks > 0) --outputClipTicks;
        ampIndex = juce::jlimit (0, 2, static_cast<int> (processor.parameters.getRawParameterValue ("ampModel")->load()));
        cabIndex = juce::jlimit (0, 2, static_cast<int> (processor.parameters.getRawParameterValue ("cabModel")->load()));
        const auto selectedOrder = juce::jlimit (0, 5, static_cast<int> (processor.parameters.getRawParameterValue ("pedalOrder")->load()));
        if (selectedOrder != orderIndex)
        {
            orderIndex = selectedOrder;
            layoutPedals();
        }
        bypass.setButtonText (bypass.getToggleState() ? "BYPASSED" : "EFFECTS ON");
        const auto current = processor.getCurrentPresetName();
        if (current != lastPresetName)
        {
            lastPresetName = current;
            const auto factory = processor.getFactoryPresetNames();
            const auto item = factory.indexOf (current);
            if (item >= 0) presets.setSelectedId (item + 1, juce::dontSendNotification);
            else presets.setText (current, juce::dontSendNotification);
        }
        if (statusTicks > 0 && --statusTicks == 0) statusMessage.clear();
        canvas.repaint();
    }

    void card (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& number,
               const juce::String& heading, const juce::String& detail, bool enabled)
    {
        g.setColour (surface);
        g.fillRoundedRectangle (area, 12.0f);
        g.setColour (enabled ? juce::Colour (0xff494238) : line);
        g.drawRoundedRectangle (area.reduced (0.5f), 12.0f, 1.0f);
        tracked (g, (number.isEmpty() ? juce::String {} : number + " / ") + heading,
                 area.withPosition (area.getX() + 18.0f, area.getY() + 17.0f)
                        .withSize (area.getWidth() - 90.0f, 18.0f), 10.0f, enabled ? accent : muted);
        text (g, detail, { area.getX() + 18.0f, area.getY() + 42.0f, area.getWidth() - 36.0f, 22.0f },
              19.0f, ivory, true);
    }

    void paint (juce::Graphics& g)
    {
        g.fillAll (background);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff252426).withAlpha (0.8f), 0, 0,
                                                background, 900, 760, false));
        g.fillAll();
        // Restrained horizontal grain, drawn as vectors and scaled with the editor.
        g.setColour (juce::Colours::white.withAlpha (0.009f));
        for (int y = 0; y < designHeight; y += 4) g.drawHorizontalLine (y, 0, designWidth);

        juce::Path bolt;
        bolt.startNewSubPath (47.0f, 25.0f);
        bolt.lineTo (28.0f, 51.0f);
        bolt.lineTo (42.0f, 51.0f);
        bolt.lineTo (34.0f, 74.0f);
        bolt.lineTo (60.0f, 43.0f);
        bolt.lineTo (45.0f, 43.0f);
        bolt.closeSubPath();
        g.setColour (accent);
        g.fillPath (bolt);
        auto logoFont = font (43.0f, true);
        logoFont.setExtraKerningFactor (-0.025f);
        g.setFont (logoFont);
        g.setColour (ivory);
        g.drawText ("VOLT", 75, 20, 183, 49, juce::Justification::centredLeft, false);
        tracked (g, "GUITAR FX / 01", { 78, 68, 230, 16 }, 9.0f, muted);
        tracked (g, "YOUR SIGNAL. YOUR SIGNATURE.", { 376, 16, 430, 16 }, 9.0f, muted);
        text (g, "V " + juce::String (pluginVersion), { 877, 48, 74, 16 }, 10.0f, muted,
              false, juce::Justification::centred);
        g.setColour (line);
        g.drawHorizontalLine (98, 24.0f, 1156.0f);

        const juce::Rectangle<float> ampArea { 24, 108, 1132, 162 };
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2826), 24, 108,
                                                juce::Colour (0xff1c1f23), 750, 270, false));
        g.fillRoundedRectangle (ampArea, 14.0f);
        g.setColour (juce::Colour (0xff4b443a));
        g.drawRoundedRectangle (ampArea.reduced (0.5f), 14.0f, 1.0f);
        tracked (g, "AMPLIFIER / AFTER PEDALS", { 48, 120, 300, 18 }, 10.0f, accent);
        tracked (g, "PREAMP & TONE", { 420, 120, 500, 18 }, 10.0f, muted);
        g.setColour (line);
        g.drawVerticalLine (381, 128.0f, 258.0f);

        const std::array<juce::String, 3> first { "TWO-ROCK", "MARSHALL", "MESA/BOOGIE" };
        const std::array<juce::String, 3> second { "CLASSIC REVERB", "JCM800", "DUAL RECTIFIER" };
        const std::array<juce::String, 3> descriptions {
            "Classic Reverb-inspired clean.",
            "JCM800-inspired crunch.",
            "Dual Rectifier-inspired high gain."
        };
        const auto idx = static_cast<std::size_t> (ampIndex);
        text (g, first[idx], { 48, 142, 310, 31 }, 28.0f, ivory, true);
        text (g, second[idx], { 48, 174, 310, 30 }, ampIndex == 1 ? 26.0f : 24.0f, accent, true);
        text (g, descriptions[idx], { 50, 207, 308, 16 }, 10.8f, muted);

        tracked (g, "PEDAL ORDER", { 24, 280, 140, 28 }, 10.0f, accent);
        text (g, "Left to right. Independent pedal switches.",
              { 598, 280, 344, 28 }, 11.0f, muted);
        const std::array<juce::String, 3> pedalHeadings { "DRIVE 1", "CENTAUR", "RAT" };
        const std::array<bool, 3> pedalEnabled {
            driveOn.getToggleState(), centaurOn.getToggleState(), ratOn.getToggleState()
        };
        for (std::size_t pedal = 0; pedal < pedalX.size(); ++pedal)
        {
            const auto x = static_cast<float> (pedalX[pedal]);
            card (g, { x, 320, 366, 170 }, {}, pedalHeadings[pedal], {}, pedalEnabled[pedal]);
            if (pedal > 0)
            {
                const juce::Rectangle<float> modelArea { x + 104.0f, 330, 205, 28 };
                g.setColour (juce::Colour (0xff24272b));
                g.fillRoundedRectangle (modelArea, 6.0f);
                text (g, pedal == 1 ? "Centaur Style" : "RAT Style",
                      modelArea.reduced (12.0f, 0.0f), 13.0f, ivory);
            }
        }
        for (const float x : { 394.0f, 777.0f })
        {
            juce::Path arrow;
            arrow.startNewSubPath (x, 397.0f);
            arrow.lineTo (x + 6.0f, 403.0f);
            arrow.lineTo (x, 409.0f);
            g.setColour (accent.withAlpha (0.7f));
            g.strokePath (arrow, juce::PathStrokeType (1.6f));
        }
        card (g, { 24, 500, 366, 150 }, {}, "CABINET", {}, cabinetOn.getToggleState());
        card (g, { 407, 500, 366, 150 }, {}, "DELAY", {}, delayOn.getToggleState());
        card (g, { 790, 500, 366, 150 }, {}, "REVERB", {}, reverbOn.getToggleState());
        tracked (g, "FREE TIME / STEREO", { 517, 517, 190, 18 }, 8.0f, muted);
        tracked (g, "DIFFUSED / STEREO", { 900, 517, 190, 18 }, 8.0f, muted);

        // Cabinet illustration changes between one, two and four speakers.
        auto grille = juce::Rectangle<float> (80, 550, 254, 80);
        g.setColour (juce::Colour (0xff131619));
        g.fillRoundedRectangle (grille, 5.0f);
        g.setColour (line);
        g.drawRoundedRectangle (grille, 5.0f, 1.0f);
        g.setColour (juce::Colour (0xff333330));
        for (int x = 85; x < 331; x += 5) g.drawVerticalLine (x, 555.0f, 625.0f);
        const int speakerCount = cabIndex == 0 ? 1 : (cabIndex == 1 ? 2 : 4);
        for (int i = 0; i < speakerCount; ++i)
        {
            float cx = 207.0f, cy = 590.0f, radius = 30.0f;
            if (speakerCount == 2) cx += i == 0 ? -52.0f : 52.0f;
            if (speakerCount == 4)
            {
                cx += i % 2 == 0 ? -40.0f : 40.0f;
                cy += i < 2 ? -19.0f : 19.0f;
                radius = 17.0f;
            }
            const auto circle = juce::Rectangle<float> (radius * 2, radius * 2).withCentre ({ cx, cy });
            g.setColour (juce::Colour (0xff202226));
            g.fillEllipse (circle);
            g.setColour (cabinetOn.getToggleState() ? accent.withAlpha (0.60f) : muted.withAlpha (0.35f));
            g.drawEllipse (circle, 1.0f);
            g.setColour (juce::Colour (0xff4c4d4c));
            g.drawEllipse (circle.reduced (radius * 0.2f), 0.8f);
            g.setColour (juce::Colour (0xff34373a));
            g.fillEllipse (circle.reduced (radius * 0.6f));
        }
        text (g, "ALGORITHMIC CABINET", { 80, 635, 254, 10 }, 8.0f, muted,
              true, juce::Justification::centred);

        const juce::Rectangle<float> io { 24, 660, 1132, 58 };
        g.setColour (juce::Colour (0xff191c1f));
        g.fillRoundedRectangle (io, 10.0f);
        g.setColour (line);
        g.drawRoundedRectangle (io.reduced (0.5f), 10.0f, 1.0f);
        g.drawVerticalLine (376, 672.0f, 708.0f);
        g.drawVerticalLine (772, 672.0f, 708.0f);
        tracked (g, "INPUT", { 44, 674, 55, 14 }, 9.0f, muted);
        tracked (g, "GATE", { 445, 674, 62, 14 }, 9.0f, muted);
        tracked (g, "OUTPUT", { 794, 674, 63, 14 }, 9.0f, muted);
        drawMeter (g, { 44, 701, 292, 5 }, inputLevel, mint, inputClipTicks > 0);
        drawMeter (g, { 794, 701, 330, 5 }, outputLevel, mint, outputClipTicks > 0);
        text (g, "-60", { 44, 708, 34, 9 }, 7.5f, muted);
        text (g, "-24", { 181, 708, 34, 9 }, 7.5f, muted);
        text (g, "0 dB", { 310, 708, 36, 9 }, 7.5f, muted);
        text (g, "-60", { 794, 708, 34, 9 }, 7.5f, muted);
        text (g, "-24", { 952, 708, 34, 9 }, 7.5f, muted);
        text (g, "0 dB", { 1105, 708, 36, 9 }, 7.5f, muted);
        tracked (g, "REDUCTION", { 416, 701, 89, 10 }, 8.0f, muted);
        const auto red = juce::jlimit (0.0f, 60.0f, std::abs (reduction));
        g.setColour (line);
        g.fillRoundedRectangle (517, 704, 177, 4, 2);
        g.setColour (gateOn.getToggleState() ? accent : line);
        g.fillRoundedRectangle (517, 704, 177 * red / 60.0f, 4, 2);
        text (g, juce::String (gateOn.getToggleState() ? red : 0.0f, 0) + " dB",
              { 703, 699, 42, 12 }, 9.0f, muted);

        tracked (g, statusMessage.isEmpty() ? "VOLT / GUITAR EFFECTS" : statusMessage,
                 { 25, 733, 295, 14 }, 8.0f, statusMessage.isEmpty() ? muted : accent);
        text (g, "IN / GATE / " + juce::String (volt::pedalOrderNames[static_cast<std::size_t> (orderIndex)]).toUpperCase()
                    + " / AMP / CAB / DELAY / REVERB / OUT",
              { 322, 733, 572, 14 }, 8.5f, muted, false, juce::Justification::centred);
        const auto rate = processor.getSampleRate();
        const auto hostInfo = rate > 0.0 ? juce::String (rate / 1000.0, 1) + " kHz  /  "
                                             + juce::String (processor.getLatencySamples()) + " spl"
                                         : juce::String ("AUDIO READY");
        text (g, hostInfo, { 925, 732, 230, 15 }, 9.0f, muted, false, juce::Justification::centredRight);
    }
};

VoltAudioProcessorEditor::VoltAudioProcessorEditor (VoltAudioProcessor& ownerProcessor)
    : AudioProcessorEditor (&ownerProcessor), impl (std::make_unique<Impl> (*this, ownerProcessor))
{
    setName ("VOLT Guitar FX");
    setOpaque (true);
    setResizable (true, true);
    setResizeLimits (944, 608, 1770, 1140);
    if (auto* limits = getConstrainer()) limits->setFixedAspectRatio (static_cast<double> (designWidth) / designHeight);
    setSize (designWidth, designHeight);
    startTimerHz (30);
}

VoltAudioProcessorEditor::~VoltAudioProcessorEditor()
{
    stopTimer();
    impl.reset();
}

void VoltAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (background); }

void VoltAudioProcessorEditor::resized()
{
    if (impl == nullptr) return;
    impl->canvas.setBounds (0, 0, designWidth, designHeight);
    impl->canvas.setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / designWidth,
                                                           static_cast<float> (getHeight()) / designHeight));
}

void VoltAudioProcessorEditor::timerCallback()
{
    if (impl != nullptr) impl->tick();
}
