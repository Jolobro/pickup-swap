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

    juce::StringArray bodyNames()
    {
        juce::StringArray names;
        for (const auto& b : kBodies)
            names.add (juce::String (b.name.data(), b.name.size()));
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
    pPosShift   = apvts.getRawParameterValue (ParamID::posShift);
    pSourcePos  = apvts.getRawParameterValue (ParamID::sourcePos);
    pTargetPos  = apvts.getRawParameterValue (ParamID::targetPos);
    pSecondOn   = apvts.getRawParameterValue (ParamID::secondOn);
    pSecond     = apvts.getRawParameterValue (ParamID::second);
    pSecondPos  = apvts.getRawParameterValue (ParamID::secondPos);
    pBody       = apvts.getRawParameterValue (ParamID::body);
    pBodyAmount = apvts.getRawParameterValue (ParamID::bodyAmount);
    pSourceBody = apvts.getRawParameterValue (ParamID::sourceBody);
    pSourceTbx  = apvts.getRawParameterValue (ParamID::sourceTbx);
    pSourceKnob = apvts.getRawParameterValue (ParamID::sourceKnob);
    pTargetTbx  = apvts.getRawParameterValue (ParamID::targetTbx);
    pTargetKnob = apvts.getRawParameterValue (ParamID::targetKnob);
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

    // Percent of the scale length, measured from the bridge.
    const NormalisableRange<float> positionRange ((float) (kMinPosition * 100.0), (float) (kMaxPosition * 100.0), 0.1f);
    const auto positionText = decimals ("%", 1);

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

        // Added in v2. The version hint 2 keeps the v1 parameters in their old order for AU hosts.
        // Off by default, so sessions saved with v1 sound the same.
        std::make_unique<AudioParameterBool>   (ParameterID { ParamID::posShift, 2 }, "Position shift", false),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::sourcePos, 2 }, "Current position",
                                                positionRange, (float) (kBridgePosition * 100.0), positionText),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::targetPos, 2 }, "New position",
                                                positionRange, (float) (kNeckPosition * 100.0), positionText),

        // Added in v3, also off by default.
        std::make_unique<AudioParameterBool>   (ParameterID { ParamID::secondOn, 3 }, "Second pickup on", false),
        std::make_unique<AudioParameterChoice> (ParameterID { ParamID::second, 3 }, "Second pickup", names, kDefaultSecondIndex),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::secondPos, 3 }, "Second pickup position",
                                                positionRange, (float) (kMiddlePosition * 100.0), positionText),

        // Added in v4. Off by default: both bodies are solid.
        std::make_unique<AudioParameterChoice> (ParameterID { ParamID::body, 4 }, "Body", bodyNames(), 0),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::bodyAmount, 4 }, "Body strength",
                                                NormalisableRange<float> (0.0f, (float) (kMaxBodyStrength * 100.0)), 100.0f, percent),
        std::make_unique<AudioParameterChoice> (ParameterID { ParamID::sourceBody, 5 }, "Your body", bodyNames(), 0),

        // Added in v5, also off by default. Your own knob only goes down to the detent:
        // below it the treble is gone, and bringing it back would mostly bring up hiss.
        std::make_unique<AudioParameterBool>   (ParameterID { ParamID::sourceTbx, 6 }, "Your TBX on", false),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::sourceKnob, 6 }, "Your TBX knob",
                                                NormalisableRange<float> ((float) kTbxDetent, (float) kTbxMax, 0.1f), (float) kTbxDetent,
                                                decimals ("", 1)),
        std::make_unique<AudioParameterBool>   (ParameterID { ParamID::targetTbx, 6 }, "Target TBX on", false),
        std::make_unique<AudioParameterFloat>  (ParameterID { ParamID::targetKnob, 6 }, "Target TBX knob",
                                                NormalisableRange<float> (0.0f, (float) kTbxMax, 0.1f), (float) kTbxDetent,
                                                decimals ("", 1)),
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
    s.positionShift    = pPosShift->load() > 0.5f;
    s.sourcePosition   = pSourcePos->load() / 100.0;
    s.targetPosition   = pTargetPos->load() / 100.0;
    s.secondPickup     = pSecondOn->load() > 0.5f;
    s.secondIndex      = juce::roundToInt (pSecond->load());
    s.secondPosition   = pSecondPos->load() / 100.0;
    s.bodyIndex        = juce::roundToInt (pBody->load());
    s.bodyStrength     = pBodyAmount->load() / 100.0;
    s.sourceBodyIndex  = juce::roundToInt (pSourceBody->load());
    s.sourceTbx        = pSourceTbx->load() > 0.5f;
    s.sourceTbxKnob    = pSourceKnob->load();
    s.targetTbx        = pTargetTbx->load() > 0.5f;
    s.targetTbxKnob    = pTargetKnob->load();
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

void PickupSwapProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PickupSwapProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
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
