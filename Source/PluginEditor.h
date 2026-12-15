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
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PickupCard)
};

class PickupSwapEditor final : public juce::AudioProcessorEditor, private juce::Timer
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

    void timerCallback() override { syncPresetDisplay(); }
    void syncPresetDisplay();

    PickupSwapProcessor& pickupProcessor;
    juce::LookAndFeel_V4 look;
    juce::ComboBox presetBox;
    juce::Label hintLabel;
    PickupCard sourceCard, targetCard;
    std::array<Knob, 6> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PickupSwapEditor)
};
