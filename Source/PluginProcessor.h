#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PickupSwapEngine.h"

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
    inline constexpr const char* posShift   = "posShift";
    inline constexpr const char* sourcePos  = "sourcePos";
    inline constexpr const char* targetPos  = "targetPos";
    inline constexpr const char* secondOn   = "secondOn";
    inline constexpr const char* second     = "second";
    inline constexpr const char* secondPos  = "secondPos";
    inline constexpr const char* body       = "body";
    inline constexpr const char* bodyAmount = "bodyAmount";
    inline constexpr const char* sourceBody = "sourceBody";
    inline constexpr const char* sourceTbx  = "sourceTbx";
    inline constexpr const char* sourceKnob = "sourceTbxKnob";
    inline constexpr const char* targetTbx  = "targetTbx";
    inline constexpr const char* targetKnob = "targetTbxKnob";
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

    // No built-in presets: the host saves and loads them. 0 is fine for AU, VST3
    // and Standalone, and 1 would list a do-nothing "Untitled" preset. Other plugin
    // formats may need at least 1.
    int getNumPrograms() override { return 0; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    pickupswap::SwapSettings readSettings() const;

    pickupswap::PickupSwapEngine engine;

    std::atomic<float>* pSource = nullptr;
    std::atomic<float>* pTarget = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pResTrim = nullptr;
    std::atomic<float>* pQTrim = nullptr;
    std::atomic<float>* pCable = nullptr;
    std::atomic<float>* pLevelMatch = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pPosShift = nullptr;
    std::atomic<float>* pSourcePos = nullptr;
    std::atomic<float>* pTargetPos = nullptr;
    std::atomic<float>* pSecondOn = nullptr;
    std::atomic<float>* pSecond = nullptr;
    std::atomic<float>* pSecondPos = nullptr;
    std::atomic<float>* pBody = nullptr;
    std::atomic<float>* pBodyAmount = nullptr;
    std::atomic<float>* pSourceBody = nullptr;
    std::atomic<float>* pSourceTbx = nullptr;
    std::atomic<float>* pSourceKnob = nullptr;
    std::atomic<float>* pTargetTbx = nullptr;
    std::atomic<float>* pTargetKnob = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PickupSwapProcessor)
};
