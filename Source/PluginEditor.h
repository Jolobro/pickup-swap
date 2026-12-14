#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "PluginProcessor.h"

// v1 UI: a preset menu with a pickup-position hint, above JUCE's generic
// parameter controls. Function first; a custom look can come later.
class PickupSwapEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PickupSwapEditor (PickupSwapProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncPresetDisplay();

    PickupSwapProcessor& pickupProcessor;
    juce::ComboBox presetBox;
    juce::Label hintLabel;
    juce::GenericAudioProcessorEditor generic;

    static constexpr int kHeaderHeight = 72;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PickupSwapEditor)
};
