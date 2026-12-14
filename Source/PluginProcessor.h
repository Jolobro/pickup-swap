#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PickupSwapEngine.h"
#include "Presets.h"

namespace ParamID
{
    inline constexpr const char* source     = "source";
    inline constexpr const char* target     = "target";
    inline constexpr const char* amount     = "amount";
    inline constexpr const char* resTrim    = "resTrim";
    inline constexpr const char* qTrim      = "qTrim";
    inline constexpr const char* cable      = "cable";
    inline constexpr const char* levelMatch = "levelMatch";
    inline constexpr const char* output     = "output";
}

class PickupSwapProcessor final : public juce::AudioProcessor
{
public:
    PickupSwapProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return pickupswap::kNumPresets; }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    pickupswap::SwapSettings readSettings() const;
    void setParam (const char* id, float plainValue);

    pickupswap::PickupSwapEngine engine;
    std::atomic<int> currentProgram { 0 };

    std::atomic<float>* pSource = nullptr;
    std::atomic<float>* pTarget = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pResTrim = nullptr;
    std::atomic<float>* pQTrim = nullptr;
    std::atomic<float>* pCable = nullptr;
    std::atomic<float>* pLevelMatch = nullptr;
    std::atomic<float>* pOutput = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PickupSwapProcessor)
};
