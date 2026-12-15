#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace pickupswap;

namespace
{
    juce::StringArray pickupNames()
    {
        juce::StringArray names;
        for (const auto& p : kPickups)
            names.add (juce::String (p.name.data(), p.name.size()));
        return names;
    }
}

PickupSwapProcessor::PickupSwapProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PickupSwap", createLayout())
{
    pSource     = apvts.getRawParameterValue (ParamID::source);
    pTarget     = apvts.getRawParameterValue (ParamID::target);
    pAmount     = apvts.getRawParameterValue (ParamID::amount);
    pResTrim    = apvts.getRawParameterValue (ParamID::resTrim);
    pQTrim      = apvts.getRawParameterValue (ParamID::qTrim);
    pCable      = apvts.getRawParameterValue (ParamID::cable);
    pLevelMatch = apvts.getRawParameterValue (ParamID::levelMatch);
    pOutput     = apvts.getRawParameterValue (ParamID::output);
}

juce::AudioProcessorValueTreeState::ParameterLayout PickupSwapProcessor::createLayout()
{
    using namespace juce;
    const auto names = pickupNames();

    auto percent = AudioParameterFloatAttributes().withLabel ("%")
        .withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v)); });

    auto decimals = [] (const char* label, int places)
    {
        return AudioParameterFloatAttributes().withLabel (label)
            .withStringFromValueFunction ([places] (float v, int) { return String (v, places); });
    };

    auto qRange = NormalisableRange<float> (0.5f, 2.0f);
    qRange.setSkewForCentre (1.0f);

    return {
        std::make_unique<AudioParameterChoice> (ParameterID { ParamID::source, 1 }, "Source pickup", names, kDefaultSourceIndex),
        std::make_unique<AudioParameterChoice> (ParameterID { ParamID::target, 1 }, "Target pickup", names, kDefaultTargetIndex),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::amount, 1 }, "Amount",
                                                NormalisableRange<float> (0.0f, 100.0f), 100.0f, percent),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::resTrim, 1 }, "Resonance trim",
                                                NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                                decimals ("oct", 2)),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::qTrim, 1 }, "Q trim", qRange, 1.0f,
                                                decimals ("x", 2)),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::cable, 1 }, "Cable",
                                                NormalisableRange<float> (300.0f, 1500.0f, 1.0f), 500.0f,
                                                AudioParameterFloatAttributes().withLabel ("pF")
                                                    .withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v)); })),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::levelMatch, 1 }, "Level match",
                                                NormalisableRange<float> (0.0f, 100.0f), 100.0f, percent),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::output, 1 }, "Output",
                                                NormalisableRange<float> (-12.0f, 12.0f), 0.0f,
                                                decimals ("dB", 1)),
    };
}

SwapSettings PickupSwapProcessor::readSettings() const
{
    SwapSettings s;
    s.sourceIndex      = juce::roundToInt (pSource->load());
    s.targetIndex      = juce::roundToInt (pTarget->load());
    s.amount           = pAmount->load() / 100.0;
    s.resonanceTrimOct = pResTrim->load();
    s.qTrim            = pQTrim->load();
    s.cablePf          = pCable->load();
    s.levelMatch       = pLevelMatch->load() / 100.0;
    s.outputDb         = pOutput->load();
    return s;
}

void PickupSwapProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setSettings (readSettings());
    engine.reset();
}

bool PickupSwapProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void PickupSwapProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    engine.setSettings (readSettings());
    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (numIn, buffer.getNumChannels()),
                    buffer.getNumSamples());
}

void PickupSwapProcessor::setParam (const char* id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

void PickupSwapProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, kNumPresets - 1, index);
    currentProgram = index;

    // Presets change the target and trims, never the source (that's your guitar).
    const auto& preset = kPresets[(size_t) index];
    setParam (ParamID::target,  (float) pickupIndex (preset.targetId));
    setParam (ParamID::resTrim, (float) preset.resonanceTrimOct);
    setParam (ParamID::qTrim,   (float) preset.qTrim);
    setParam (ParamID::cable,   (float) preset.cablePf);
}

const juce::String PickupSwapProcessor::getProgramName (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumPresets))
        return {};
    const auto name = kPresets[(size_t) index].name;
    return juce::String (name.data(), name.size());
}

void PickupSwapProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PickupSwapProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, kNumPresets - 1, (int) state.getProperty ("program", 0));
            apvts.replaceState (state);
        }
    }
}

juce::AudioProcessorEditor* PickupSwapProcessor::createEditor()
{
    return new PickupSwapEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PickupSwapProcessor();
}
