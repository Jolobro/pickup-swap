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

constexpr int kMargin = 18, kHeaderHeight = 52, kCardHeight = 288, kArrowWidth = 44, kPositionHeight = 116, kSecondHeight = 116,
              kBodyHeight = 80, kKnobsHeight = 126, kGap = 12;

juce::String toString (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

void drawPanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto bounds = area.toFloat().reduced (0.5f);
    g.setColour (kPanel);
    g.fillRoundedRectangle (bounds, 10);
    g.setColour (kOutline);
    g.drawRoundedRectangle (bounds, 10, 1);
}

// One pickup in the menu: its picture next to its name.
class PickupMenuItem final : public juce::PopupMenu::CustomComponent
{
public:
    explicit PickupMenuItem (int pickupIndex) : index (pickupIndex) {}

    void getIdealSize (int& width, int& height) override
    {
        width = 262;
        height = 66;
    }

    void paint (juce::Graphics& g) override
    {
        const bool highlighted = isItemHighlighted();
        const bool chosen = getItem() != nullptr && getItem()->isTicked;
        auto area = getLocalBounds().reduced (3, 2);

        // The highlight is an outline, not a fill, so the picture keeps its colours.
        const auto frame = area.toFloat().reduced (1);
        g.setColour (highlighted ? kOutline : kBackground);
        g.fillRoundedRectangle (frame, 6);
        if (highlighted || chosen)
        {
            g.setColour (kAccent);
            g.drawRoundedRectangle (frame, 6, highlighted ? 2.0f : 1.0f);
        }

        drawPickup (g, area.removeFromLeft (106).reduced (8, 5).toFloat(), index);

        g.setColour (chosen ? kAccent : kText);
        g.setFont (font (14, chosen));
        g.drawFittedText (toString (kPickups[(size_t) index].name), area.withTrimmedRight (8),
                          juce::Justification::centredLeft, 2, 1.0f);
    }

private:
    int index;
};

// Item id = table index + 1. JUCE's ComboBoxAttachment goes by position in
// the menu instead, which the folders make different from the table index.
void fillPickupMenu (juce::ComboBox& box)
{
    for (const auto& folder : kPickupFolders)
    {
        const auto count = std::count_if (kPickups.begin(), kPickups.end(),
                                          [&folder] (const auto& p) { return p.type == folder.type && ! p.retired; });
        const auto perColumn = count > 6 ? (count + 1) / 2 : count;  // keeps big folders on the screen

        juce::PopupMenu menu;
        for (int i = 0, added = 0; i < kNumPickups; ++i)
        {
            const auto& pickup = kPickups[(size_t) i];
            if (pickup.type != folder.type || pickup.retired)
                continue;
            if (added > 0 && added % perColumn == 0)
                menu.addColumnBreak();
            menu.addCustomItem (i + 1, std::make_unique<PickupMenuItem> (i), nullptr, toString (pickup.name));
            ++added;
        }
        box.getRootMenu()->addSubMenu (toString (folder.name), menu);
    }
}

// A retired pickup isn't in the menu, but an old session can still use one: show its name.
void showPickup (juce::ComboBox& box, int index)
{
    const auto& pickup = kPickups[(size_t) index];
    if (pickup.retired)
        box.setText (toString (pickup.name), juce::dontSendNotification);
    else
        box.setSelectedId (index + 1, juce::dontSendNotification);
}
}

// ------------------------------------------------------------------- card ---
PickupCard::PickupCard (juce::AudioProcessorValueTreeState& apvts, const char* paramID, const char* tbxID, const char* knobID,
                        const juce::String& h)
    : heading (h),
      attachment (*apvts.getParameter (paramID), [this] (float index)
      {
          pickup = juce::roundToInt (index);
          showPickup (box, pickup);
          repaint();
      }),
      tbxAttachment (apvts, tbxID, tbx),
      knobAttachment (apvts, knobID, knob)
{
    fillPickupMenu (box);

    box.setTitle (heading);
    box.onChange = [this]
    {
        if (const int id = box.getSelectedId(); id > 0)
            attachment.setValueAsCompleteGesture ((float) (id - 1));
        repaint();
    };
    addAndMakeVisible (box);
    attachment.sendInitialUpdate();

    addAndMakeVisible (tbx);
    tbx.setTitle (heading + " TBX");
    addAndMakeVisible (knob);
    knob.setTitle (heading + " TBX knob");
    knob.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 20);
    tbx.onStateChange = [this]
    {
        knob.setEnabled (tbx.getToggleState());
        knob.setAlpha (tbx.getToggleState() ? 1.0f : 0.4f);
    };
    tbx.onStateChange();

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<int> PickupCard::artArea() const
{
    return getLocalBounds().withTrimmedTop (34).withTrimmedBottom (104).reduced (14, 0);
}

void PickupCard::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());

    g.setColour (kAccent);
    g.setFont (font (13, true));
    g.drawText (heading, getLocalBounds().removeFromTop (34), juce::Justification::centred);

    drawPickup (g, artArea().toFloat(), pickup);

    g.setColour (kDimText);
    g.setFont (font (13));
    g.drawText (toString (kPickups[(size_t) pickup].usedBy),
                getLocalBounds().withTrimmedBottom (32).removeFromBottom (28).reduced (12, 0), juce::Justification::centred);
}

void PickupCard::resized()
{
    auto area = getLocalBounds().reduced (14, 0);
    area.removeFromBottom (6);
    auto tone = area.removeFromBottom (26);
    tbx.setBounds (tone.removeFromLeft (98));
    knob.setBounds (tone);
    area.removeFromBottom (28);
    box.setBounds (area.removeFromBottom (30));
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
      attachment (apvts, ParamID::posShift, toggle),
      sourceAttachment (*apvts.getParameter (ParamID::source), [this] (float index)
      {
          playingBass = isBass (kPickups[(size_t) juce::roundToInt (index)]);
          repaint();
      })
{
    addAndMakeVisible (toggle);
    addAndMakeVisible (from);
    addAndMakeVisible (to);
    toggle.onStateChange = [this] { showState(); };
    showState();
    sourceAttachment.sendInitialUpdate();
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
    drawPanel (g, getLocalBounds());

    g.setColour (kDimText);
    g.setFont (font (12));
    g.drawText (juce::String (playingBass ? "Bass strings, " : "Guitar strings, ") + "% of string length from the bridge", getLocalBounds().removeFromTop (36).reduced (14, 0),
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

// ---------------------------------------------------------- second pickup ---
SecondPickupPanel::SecondPickupPanel (juce::AudioProcessorValueTreeState& apvts)
    : state (apvts),
      position (apvts, ParamID::secondPos, "Second pickup is at"),
      toggleAttachment (apvts, ParamID::secondOn, toggle),
      boxAttachment (*apvts.getParameter (ParamID::second), [this] (float index)
      {
          showPickup (box, juce::roundToInt (index));
      })
{
    addAndMakeVisible (toggle);
    addAndMakeVisible (box);
    addAndMakeVisible (position);

    fillPickupMenu (box);
    box.setTitle ("SECOND PICKUP");
    box.onChange = [this]
    {
        if (const int id = box.getSelectedId(); id > 0)
            boxAttachment.setValueAsCompleteGesture ((float) (id - 1));
    };
    boxAttachment.sendInitialUpdate();

    for (const char* id : { ParamID::secondOn, ParamID::second, ParamID::secondPos,
                            ParamID::target, ParamID::targetPos, ParamID::posShift })
        watched.push_back (std::make_unique<juce::ParameterAttachment> (*apvts.getParameter (id),
                                                                        [this] (float) { showState(); }));
    showState();
}

void SecondPickupPanel::showState()
{
    auto value = [this] (const char* id)
    {
        const auto* p = state.getParameter (id);
        return (double) p->convertFrom0to1 (p->getValue());
    };
    const bool on = value (ParamID::secondOn) > 0.5, shifting = value (ParamID::posShift) > 0.5;

    box.setEnabled (on);
    box.setAlpha (on ? 1.0f : 0.4f);
    position.setEnabled (on && shifting);
    position.setAlpha (on && shifting ? 1.0f : 0.4f);

    summary = {};
    if (on)
    {
        const auto both = combine (kPickups[(size_t) juce::roundToInt (value (ParamID::target))], value (ParamID::targetPos),
                                   kPickups[(size_t) juce::roundToInt (value (ParamID::second))], value (ParamID::secondPos));
        summary = "Together: " + juce::String (both.f0Hz / 1000.0, 1) + " kHz peak, "
                + (shifting ? "at " + juce::String (both.position, 1) + " %"
                            : juce::String ("turn on Position shift to place them"));
    }
    repaint();
}

void SecondPickupPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());
    g.setColour (kDimText);
    g.setFont (font (12));
    g.drawText (summary, getLocalBounds().removeFromTop (36).reduced (14, 0), juce::Justification::centredRight);
}

void SecondPickupPanel::resized()
{
    auto area = getLocalBounds().reduced (14, 0);
    toggle.setBounds (area.removeFromTop (36).removeFromLeft (190).withSizeKeepingCentre (190, 26));

    const int width = (getWidth() - kArrowWidth) / 2 - 28;  // lines up with the panel above
    position.setBounds (area.removeFromRight (width));
    box.setBounds (area.removeFromLeft (width).withTrimmedTop (22).removeFromTop (30));
}

// ------------------------------------------------------------------- body ---
BodyPicker::BodyPicker (juce::AudioProcessorValueTreeState& apvts, const char* paramID, const juce::String& heading)
    : attachment (*apvts.getParameter (paramID), [this] (float index)
      {
          for (size_t i = 0; i < buttons.size(); ++i)
              buttons[i].setToggleState ((int) i == juce::roundToInt (index), juce::dontSendNotification);
      })
{
    addAndMakeVisible (label);
    label.setText (heading, juce::dontSendNotification);
    label.setFont (font (13));

    for (size_t i = 0; i < buttons.size(); ++i)
    {
        auto& b = buttons[i];
        b.setButtonText (toString (kBodies[i].name));
        b.setTitle (heading + " " + b.getButtonText());
        b.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0)
                             | (i + 1 < buttons.size() ? juce::Button::ConnectedOnRight : 0));
        // On release, a click would be lost whenever the mouse had already left the button.
        b.setTriggeredOnMouseDown (true);
        b.onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attachment.sendInitialUpdate();
}

void BodyPicker::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromLeft (86));
    for (auto& b : buttons)
        b.setBounds (area.removeFromLeft (88));
}

BodyPanel::BodyPanel (juce::AudioProcessorValueTreeState& apvts)
    : state (apvts),
      from (apvts, ParamID::sourceBody, "Your body is"),
      to (apvts, ParamID::body, "Make it"),
      strengthAttachment (apvts, ParamID::bodyAmount, strength)
{
    addAndMakeVisible (from);
    addAndMakeVisible (to);

    addAndMakeVisible (strengthLabel);
    strengthLabel.setText ("Strength", juce::dontSendNotification);
    strengthLabel.setFont (font (13));
    addAndMakeVisible (strength);
    strength.setTitle ("Body strength");
    strength.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    strength.setTextValueSuffix (" %");

    watched[0] = std::make_unique<juce::ParameterAttachment> (*apvts.getParameter (ParamID::sourceBody), [this] (float) { showState(); });
    watched[1] = std::make_unique<juce::ParameterAttachment> (*apvts.getParameter (ParamID::body), [this] (float) { showState(); });
    showState();
}

void BodyPanel::showState()
{
    // Not getRawParameterValue(): while a change is being announced, that still has the old value.
    auto value = [this] (const char* id)
    {
        const auto* p = state.getParameter (id);
        return juce::roundToInt (p->convertFrom0to1 (p->getValue()));
    };
    const bool on = value (ParamID::sourceBody) != value (ParamID::body);
    for (juce::Component* c : { (juce::Component*) &strength, (juce::Component*) &strengthLabel })
    {
        c->setEnabled (on);
        c->setAlpha (on ? 1.0f : 0.4f);
    }
}

void BodyPanel::paint (juce::Graphics& g) { drawPanel (g, getLocalBounds()); }

void BodyPanel::resized()
{
    auto area = getLocalBounds().reduced (14, 10);
    auto pickers = area.removeFromLeft (86 + 88 * kNumBodies);
    from.setBounds (pickers.removeFromTop (26));
    to.setBounds (pickers.removeFromBottom (26));

    area.removeFromLeft (22);
    strengthLabel.setBounds (area.removeFromTop (26));
    strength.setBounds (area.removeFromBottom (26));
}

// ----------------------------------------------------------------- editor ---
PickupSwapEditor::PickupSwapEditor (PickupSwapProcessor& p)
    : AudioProcessorEditor (p),
      sourceCard (p.apvts, ParamID::source, ParamID::sourceTbx, ParamID::sourceKnob, "YOUR INSTRUMENT"),
      targetCard (p.apvts, ParamID::target, ParamID::targetTbx, ParamID::targetKnob, "SOUNDS LIKE"),
      positionPanel (p.apvts),
      secondPanel (p.apvts),
      bodyPanel (p.apvts)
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
    addAndMakeVisible (secondPanel);
    addAndMakeVisible (bodyPanel);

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

    setSize (740, kHeaderHeight + kCardHeight + kPositionHeight + kSecondHeight + kBodyHeight + 4 * kGap + kKnobsHeight + 10);

   #if JUCE_WINDOWS
    // Windows laptops often enlarge everything to 125 or 150 %, which leaves less room
    // than the window needs. Shrink it to fit, with some space for the host's title bar.
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        setScaleFactor (juce::jlimit (0.5f, 1.0f, (display->userBounds.getHeight() - 90.0f) / (float) getHeight()));
   #endif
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

    area.removeFromTop (kGap);
    positionPanel.setBounds (area.removeFromTop (kPositionHeight));

    area.removeFromTop (kGap);
    secondPanel.setBounds (area.removeFromTop (kSecondHeight));

    area.removeFromTop (kGap);
    bodyPanel.setBounds (area.removeFromTop (kBodyHeight));

    area.removeFromTop (kGap);
    area.removeFromBottom (10);
    const int knobWidth = area.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto cell = area.removeFromLeft (knobWidth);
        k.label.setBounds (cell.removeFromTop (20));
        k.slider.setBounds (cell);
    }
}
