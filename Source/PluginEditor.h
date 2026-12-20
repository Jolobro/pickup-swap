#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "PluginProcessor.h"

// One pickup: its picture, its name menu and who used it.
// Clicking the picture opens the menu.
class PickupCard final : public juce::Component
{
public:
    PickupCard (juce::AudioProcessorValueTreeState&, const char* paramID, const juce::String& heading);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<int> artArea() const;

    juce::String heading;
    juce::ComboBox box;
    juce::ParameterAttachment attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PickupCard)
};

// One end of the position shift: a string from bridge to neck, with the usual
// pickup spots marked. Click a spot, or drag for anything in between.
class PositionPicker final : public juce::Component
{
public:
    PositionPicker (juce::AudioProcessorValueTreeState&, const char* paramID, const juce::String& heading);

    void resized() override;

private:
    struct Spot
    {
        juce::TextButton button;
        double percent;
    };

    juce::Label label;
    juce::Slider slider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::array<Spot, 3> spots;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PositionPicker)
};

// The on/off switch and the two positions. Off leaves the v1 sound.
class PositionPanel final : public juce::Component
{
public:
    explicit PositionPanel (juce::AudioProcessorValueTreeState&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showState();

    juce::ToggleButton toggle { "Position shift" };
    PositionPicker from, to;
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PositionPanel)
};

// An optional second pickup, switched on together with the target, as on a
// guitar's in-between switch positions.
class SecondPickupPanel final : public juce::Component
{
public:
    explicit SecondPickupPanel (juce::AudioProcessorValueTreeState&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showState();

    juce::AudioProcessorValueTreeState& state;
    juce::ToggleButton toggle { "Add a second pickup" };
    juce::ComboBox box;
    PositionPicker position;
    juce::String summary;
    juce::AudioProcessorValueTreeState::ButtonAttachment toggleAttachment;
    juce::ParameterAttachment boxAttachment;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> watched;  // everything the summary depends on

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SecondPickupPanel)
};

class PickupSwapEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PickupSwapEditor (PickupSwapProcessor&);
    ~PickupSwapEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Label label;
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    juce::LookAndFeel_V4 look;
    PickupCard sourceCard, targetCard;
    PositionPanel positionPanel;
    SecondPickupPanel secondPanel;
    std::array<Knob, 6> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PickupSwapEditor)
};
