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

constexpr int kMargin = 18, kHeaderHeight = 62, kCardHeight = 258, kArrowWidth = 44, kPositionHeight = 124;

juce::String toString (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
}

// ------------------------------------------------------------------- card ---
PickupCard::PickupCard (juce::AudioProcessorValueTreeState& apvts, const char* paramID, const juce::String& h)
    : heading (h),
      attachment (*apvts.getParameter (paramID), [this] (float index)
      {
          box.setSelectedId (juce::roundToInt (index) + 1, juce::dontSendNotification);
          repaint();
      })
{
    // Item id = table index + 1. JUCE's ComboBoxAttachment goes by position in
    // the menu instead, which the folders make different from the table index.
    for (const auto& folder : kPickupFolders)
    {
        juce::PopupMenu menu;
        for (int i = 0; i < kNumPickups; ++i)
            if (kPickups[(size_t) i].type == folder.type)
                menu.addItem (i + 1, toString (kPickups[(size_t) i].name));
        box.getRootMenu()->addSubMenu (toString (folder.name), menu);
    }

    box.setTitle (heading);
    box.onChange = [this]
    {
        if (const int id = box.getSelectedId(); id > 0)
            attachment.setValueAsCompleteGesture ((float) (id - 1));
        repaint();
    };
    addAndMakeVisible (box);
    attachment.sendInitialUpdate();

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

    const int index = juce::jmax (0, box.getSelectedId() - 1);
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

// --------------------------------------------------------------- position ---
PositionPicker::PositionPicker (juce::AudioProcessorValueTreeState& apvts, const char* paramID, const juce::String& heading)
{
    addAndMakeVisible (label);
    label.setText (heading, juce::dontSendNotification);
    label.setFont (font (13));
    label.setJustificationType (juce::Justification::centredLeft);

    addAndMakeVisible (slider);
    slider.setTitle (heading);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    slider.setTextValueSuffix (" %");

    const std::pair<const char*, double> info[] = {
        { "Bridge", kBridgePosition }, { "Middle", kMiddlePosition }, { "Neck", kNeckPosition }
    };
    for (size_t i = 0; i < spots.size(); ++i)
    {
        auto& spot = spots[i];
        spot.percent = info[i].second * 100.0;
        spot.button.setButtonText (info[i].first);
        spot.button.setTitle (heading + " " + info[i].first);
        spot.button.onClick = [this, percent = spot.percent]
        {
            const juce::Slider::ScopedDragNotification gesture (slider);
            slider.setValue (percent, juce::sendNotificationSync);
        };
        addAndMakeVisible (spot.button);
    }

    slider.onValueChange = [this]
    {
        for (auto& spot : spots)
            spot.button.setToggleState (std::abs (slider.getValue() - spot.percent) < 0.05, juce::dontSendNotification);
    };
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramID, slider);
    slider.onValueChange();
}

void PositionPicker::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromTop (22));
    auto buttons = area.removeFromTop (24);
    slider.setBounds (area.removeFromTop (28));

    // Each button sits right above its spot on the slider.
    for (auto& spot : spots)
        spot.button.setBounds (buttons.withWidth (58).withX (
            juce::jmax (0, slider.getX() + juce::roundToInt (slider.getPositionOfValue (spot.percent)) - 29)));
}

PositionPanel::PositionPanel (juce::AudioProcessorValueTreeState& apvts)
    : from (apvts, ParamID::sourcePos, "Your pickup is at"),
      to (apvts, ParamID::targetPos, "Move it to"),
      attachment (apvts, ParamID::posShift, toggle)
{
    addAndMakeVisible (toggle);
    addAndMakeVisible (from);
    addAndMakeVisible (to);
    toggle.onStateChange = [this] { showState(); };
    showState();
}

void PositionPanel::showState()
{
    const bool on = toggle.getToggleState();
    for (auto* picker : { &from, &to })
    {
        picker->setEnabled (on);
        picker->setAlpha (on ? 1.0f : 0.4f);
    }
}

void PositionPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (kPanel);
    g.fillRoundedRectangle (bounds, 10);
    g.setColour (kOutline);
    g.drawRoundedRectangle (bounds, 10, 1);

    g.setColour (kDimText);
    g.setFont (font (12));
    g.drawText ("% of string length from the bridge", getLocalBounds().removeFromTop (36).reduced (14, 0),
                juce::Justification::centredRight);
}

void PositionPanel::resized()
{
    auto area = getLocalBounds().reduced (14, 0);
    toggle.setBounds (area.removeFromTop (36).removeFromLeft (150).withSizeKeepingCentre (150, 26));

    const int width = (getWidth() - kArrowWidth) / 2 - 28;  // lines up with the cards above
    from.setBounds (area.removeFromLeft (width));
    to.setBounds (area.removeFromRight (width));
}

// ----------------------------------------------------------------- editor ---
PickupSwapEditor::PickupSwapEditor (PickupSwapProcessor& p)
    : AudioProcessorEditor (p),
      sourceCard (p.apvts, ParamID::source, "YOUR GUITAR"),
      targetCard (p.apvts, ParamID::target, "SOUNDS LIKE"),
      positionPanel (p.apvts)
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
    look.setColour (juce::Slider::trackColourId, kAccent);
    look.setColour (juce::Slider::backgroundColourId, kOutline);
    look.setColour (juce::ToggleButton::textColourId, kText);
    look.setColour (juce::ToggleButton::tickColourId, kAccent);
    look.setColour (juce::ToggleButton::tickDisabledColourId, kDimText);
    look.setColour (juce::TextButton::buttonColourId, kBackground);
    look.setColour (juce::TextButton::buttonOnColourId, kAccent);
    look.setColour (juce::TextButton::textColourOffId, kText);
    look.setColour (juce::TextButton::textColourOnId, kBackground);
    setLookAndFeel (&look);

    addAndMakeVisible (sourceCard);
    addAndMakeVisible (targetCard);
    addAndMakeVisible (positionPanel);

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

    setSize (740, 468 + 12 + kPositionHeight);
}

PickupSwapEditor::~PickupSwapEditor()
{
    setLookAndFeel (nullptr);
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

    area.removeFromTop (kHeaderHeight);

    auto cards = area.removeFromTop (kCardHeight);
    const int cardWidth = (cards.getWidth() - kArrowWidth) / 2;
    sourceCard.setBounds (cards.removeFromLeft (cardWidth));
    targetCard.setBounds (cards.removeFromRight (cardWidth));

    area.removeFromTop (12);
    positionPanel.setBounds (area.removeFromTop (kPositionHeight));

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
