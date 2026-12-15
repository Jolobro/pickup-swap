#include "PluginEditor.h"
#include "PickupArt.h"

using namespace pickupswap;

namespace
{
const juce::Colour kBackground { 0xff1a1b1f };
const juce::Colour kPanel      { 0xff2b2d33 };
const juce::Colour kOutline    { 0xff43464e };
const juce::Colour kText       { 0xffeceae4 };
const juce::Colour kDimText    { 0xffa9abb2 };
const juce::Colour kAccent     { 0xffe0a23c };

constexpr int kMargin = 18, kHeaderHeight = 62, kCardHeight = 258, kArrowWidth = 44;

juce::String toString (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
}

// ------------------------------------------------------------------- card ---
PickupCard::PickupCard (juce::AudioProcessorValueTreeState& apvts, const char* paramID, const juce::String& h)
    : heading (h)
{
    for (int i = 0; i < kNumPickups; ++i)
        box.addItem (toString (kPickups[(size_t) i].name), i + 1);

    box.setTitle (heading);
    box.onChange = [this] { repaint(); };
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, paramID, box);

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<int> PickupCard::artArea() const
{
    return getLocalBounds().withTrimmedTop (34).withTrimmedBottom (74).reduced (14, 0);
}

void PickupCard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (kPanel);
    g.fillRoundedRectangle (bounds, 10);
    g.setColour (kOutline);
    g.drawRoundedRectangle (bounds, 10, 1);

    g.setColour (kAccent);
    g.setFont (font (13, true));
    g.drawText (heading, getLocalBounds().removeFromTop (34), juce::Justification::centred);

    const int index = juce::jmax (0, box.getSelectedItemIndex());
    drawPickup (g, artArea().toFloat(), index);

    g.setColour (kDimText);
    g.setFont (font (13));
    g.drawText (toString (kPickups[(size_t) index].usedBy),
                getLocalBounds().removeFromBottom (30).reduced (12, 0), juce::Justification::centred);
}

void PickupCard::resized()
{
    box.setBounds (getLocalBounds().withTrimmedBottom (30).removeFromBottom (30).reduced (14, 0));
}

void PickupCard::mouseUp (const juce::MouseEvent& e)
{
    if (artArea().contains (e.getPosition()))
        box.showPopup();
}

// ----------------------------------------------------------------- editor ---
PickupSwapEditor::PickupSwapEditor (PickupSwapProcessor& p)
    : AudioProcessorEditor (p), pickupProcessor (p),
      sourceCard (p.apvts, ParamID::source, "YOUR GUITAR"),
      targetCard (p.apvts, ParamID::target, "SOUNDS LIKE")
{
    look.setColour (juce::ComboBox::backgroundColourId, kBackground);
    look.setColour (juce::ComboBox::outlineColourId, kOutline);
    look.setColour (juce::ComboBox::textColourId, kText);
    look.setColour (juce::ComboBox::arrowColourId, kAccent);
    look.setColour (juce::PopupMenu::backgroundColourId, kPanel);
    look.setColour (juce::PopupMenu::textColourId, kText);
    look.setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent);
    look.setColour (juce::PopupMenu::highlightedTextColourId, kBackground);
    look.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    look.setColour (juce::Slider::rotarySliderOutlineColourId, kOutline);
    look.setColour (juce::Slider::thumbColourId, kText);
    look.setColour (juce::Slider::textBoxTextColourId, kText);
    look.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    look.setColour (juce::Label::textColourId, kDimText);
    setLookAndFeel (&look);

    for (int i = 0; i < kNumPresets; ++i)
        presetBox.addItem (toString (kPresets[(size_t) i].name), i + 1);

    presetBox.setTitle ("Preset");
    presetBox.onChange = [this]
    {
        // Always apply: picking the current preset again restores its settings.
        const int index = presetBox.getSelectedItemIndex();
        if (index >= 0)
        {
            pickupProcessor.setCurrentProgram (index);
            pickupProcessor.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
        }
        syncPresetDisplay();
    };

    hintLabel.setFont (font (13));
    hintLabel.setJustificationType (juce::Justification::centredRight);

    addAndMakeVisible (presetBox);
    addAndMakeVisible (hintLabel);
    addAndMakeVisible (sourceCard);
    addAndMakeVisible (targetCard);

    struct KnobInfo { const char* id; const char* name; const char* suffix; };
    const KnobInfo infos[] = {
        { ParamID::amount,     "Amount",      " %" },
        { ParamID::resTrim,    "Resonance",   " oct" },
        { ParamID::qTrim,      "Q",           " x" },
        { ParamID::cable,      "Cable",       " pF" },
        { ParamID::levelMatch, "Level match", " %" },
        { ParamID::output,     "Output",      " dB" },
    };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        // Add first: the slider's text box picks up our colours when it is created.
        addAndMakeVisible (k.label);
        addAndMakeVisible (k.slider);
        k.label.setText (infos[i].name, juce::dontSendNotification);
        k.label.setFont (font (13));
        k.label.setJustificationType (juce::Justification::centred);
        k.slider.setTitle (infos[i].name);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 20);
        k.slider.setTextValueSuffix (infos[i].suffix);
        // Also sets double-click to return to the default value.
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            p.apvts, infos[i].id, k.slider);
    }

    syncPresetDisplay();
    startTimerHz (10);
    setSize (740, 468);
}

PickupSwapEditor::~PickupSwapEditor()
{
    setLookAndFeel (nullptr);
}

void PickupSwapEditor::syncPresetDisplay()
{
    const int index = juce::jlimit (0, kNumPresets - 1, pickupProcessor.getCurrentProgram());
    if (presetBox.getSelectedItemIndex() != index && ! presetBox.isPopupActive())
        presetBox.setSelectedItemIndex (index, juce::dontSendNotification);

    // The position advice belongs to the preset's own target pickup.
    const auto& preset = kPresets[(size_t) index];
    const int target = juce::roundToInt (pickupProcessor.apvts.getRawParameterValue (ParamID::target)->load());
    hintLabel.setText (target == pickupIndex (preset.targetId)
                           ? "Guitar pickup switch: " + toString (preset.position)
                           : juce::String(),
                       juce::dontSendNotification);
}

void PickupSwapEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBackground);

    g.setColour (kText);
    g.setFont (font (21, true));
    g.drawText ("Pickup Swap", kMargin, 0, 150, kHeaderHeight, juce::Justification::centredLeft);

    // Arrow from source to target.
    const float cx = (float) getWidth() / 2, cy = (float) kHeaderHeight + (float) kCardHeight / 2;
    g.setColour (kAccent);
    g.drawArrow ({ cx - 13, cy, cx + 13, cy }, 3.0f, 13.0f, 11.0f);
}

void PickupSwapEditor::resized()
{
    auto area = getLocalBounds().reduced (kMargin, 0);

    auto header = area.removeFromTop (kHeaderHeight);
    header.removeFromLeft (150);
    presetBox.setBounds (header.removeFromLeft (290).withSizeKeepingCentre (290, 30));
    hintLabel.setBounds (header);

    auto cards = area.removeFromTop (kCardHeight);
    const int cardWidth = (cards.getWidth() - kArrowWidth) / 2;
    sourceCard.setBounds (cards.removeFromLeft (cardWidth));
    targetCard.setBounds (cards.removeFromRight (cardWidth));

    area.removeFromTop (12);
    area.removeFromBottom (10);
    const int knobWidth = area.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto cell = area.removeFromLeft (knobWidth);
        k.label.setBounds (cell.removeFromTop (20));
        k.slider.setBounds (cell);
    }
}
