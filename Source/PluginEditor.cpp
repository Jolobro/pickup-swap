#include "PluginEditor.h"

using namespace pickupswap;

PickupSwapEditor::PickupSwapEditor (PickupSwapProcessor& p)
    : AudioProcessorEditor (p), pickupProcessor (p), generic (p)
{
    for (int i = 0; i < kNumPresets; ++i)
        presetBox.addItem (pickupProcessor.getProgramName (i), i + 1);

    presetBox.onChange = [this]
    {
        const int index = presetBox.getSelectedItemIndex();
        if (index >= 0 && index != pickupProcessor.getCurrentProgram())
        {
            pickupProcessor.setCurrentProgram (index);
            pickupProcessor.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
        }
        syncPresetDisplay();
    };

    hintLabel.setJustificationType (juce::Justification::centredLeft);
    hintLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.75f));

    addAndMakeVisible (presetBox);
    addAndMakeVisible (hintLabel);
    addAndMakeVisible (generic);

    syncPresetDisplay();
    startTimerHz (10);

    setSize (juce::jmax (420, generic.getWidth()), kHeaderHeight + generic.getHeight());
}

void PickupSwapEditor::syncPresetDisplay()
{
    const int index = pickupProcessor.getCurrentProgram();
    presetBox.setSelectedItemIndex (index, juce::dontSendNotification);

    const auto position = kPresets[(size_t) juce::jlimit (0, kNumPresets - 1, index)].position;
    hintLabel.setText ("Les Paul pickup: " + juce::String (position.data(), position.size()),
                       juce::dontSendNotification);
}

void PickupSwapEditor::timerCallback()
{
    // The host can change programs too; keep the header in step.
    if (presetBox.getSelectedItemIndex() != pickupProcessor.getCurrentProgram())
        syncPresetDisplay();
}

void PickupSwapEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void PickupSwapEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (kHeaderHeight).reduced (10, 8);
    presetBox.setBounds (header.removeFromTop (28));
    hintLabel.setBounds (header);
    generic.setBounds (area);
}
