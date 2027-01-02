// Renders the plugin window and every pickup drawing to PNG files, so the GUI
// can be checked without opening a DAW.   Usage: GuiSnapshot <output folder> [font]
// The font "Verdana" shows on a Mac how the text comes out on Windows.

#include "PickupArt.h"
#include "PluginEditor.h"

#if JUCE_WINDOWS
 #define NOMINMAX
 #include <windows.h>
#else
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace
{
bool writePng (const juce::Image& image, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
}

template <typename Type>
Type* find (juce::Component& parent, const juce::String& title)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* match = dynamic_cast<Type*> (child); match != nullptr && match->getTitle() == title)
            return match;
        if (auto* found = find<Type> (*child, title))
            return found;
    }
    return nullptr;
}

// Every pickup but the retired ones must be in a folder, and menu and parameter must always agree.
bool checkPickupMenu (PickupSwapProcessor& processor, const char* paramID, const juce::String& title)
{
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* box = find<juce::ComboBox> (*editor, title);
    auto* param = processor.apvts.getParameter (paramID);
    const auto inMenu = std::count_if (pickupswap::kPickups.begin(), pickupswap::kPickups.end(),
                                       [] (const auto& p) { return ! p.retired; });
    if (box == nullptr || box->getNumItems() != (int) inMenu)
        return false;

    for (int i = 0; i < pickupswap::kNumPickups; ++i)
    {
        const auto name = pickupswap::kPickups[(size_t) i].name;
        param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
        if (box->getText() != juce::String (name.data(), name.size()))
            return false;
    }
    for (int i = 0; i < pickupswap::kNumPickups; ++i)
    {
        if (pickupswap::kPickups[(size_t) i].retired)
            continue;
        box->setSelectedId (i + 1, juce::sendNotificationSync);
        if (juce::roundToInt (param->convertFrom0to1 (param->getValue())) != i)
            return false;
    }
    return true;
}

// Exactly the chosen body's button is lit, and clicking a button chooses its body.
bool checkBodyButtons (const char* paramID, const juce::String& heading)
{
    PickupSwapProcessor p;
    const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    auto* param = p.apvts.getParameter (paramID);
    auto button = [&] (int i)
    {
        const auto name = pickupswap::kBodies[(size_t) i].name;
        return find<juce::Button> (*editor, heading + " " + juce::String (name.data(), name.size()));
    };
    for (int chosen = pickupswap::kNumBodies - 1; chosen >= 0; --chosen)
    {
        if (button (chosen) == nullptr)
            return false;
        button (chosen)->onClick();
        if (juce::roundToInt (param->convertFrom0to1 (param->getValue())) != chosen)
            return false;
        for (int i = 0; i < pickupswap::kNumBodies; ++i)
            if (button (i)->getToggleState() != (i == chosen))
                return false;
    }
    return true;
}

// Clicks a button. For a mouse JUCE asks the system where the pointer is as soon as it moves, and here
// that is never on the button: slipping is a click that has left the button before it is released.
void clickMouse (juce::Component& button, bool slip)
{
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const auto spot = button.getLocalBounds().toFloat().getCentre();
    const juce::MouseEvent event (source, spot, juce::ModifierKeys::leftButtonModifier, juce::MouseInputSource::defaultPressure,
                                  juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                  juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                  &button, &button, now, spot, now, 1, slip);
    button.mouseDown (event);
    if (slip)
        button.mouseDrag (event);
    button.mouseUp (event);
}

// Goes from every pair of bodies to every other with the mouse. Every click must arrive, also when
// the mouse slips off the button before it is released, and the strength slider must be on exactly
// when the two bodies differ.
bool checkBodyClicks (bool slip)
{
    using namespace pickupswap;
    PickupSwapProcessor p;
    const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    auto* strength = find<juce::Slider> (*editor, "Body strength");
    int missed = 0, wrongSlider = 0, clicks = 0;
    auto choose = [&] (const char* paramID, const juce::String& heading, int i)
    {
        const auto name = kBodies[(size_t) i].name;
        auto* button = find<juce::Button> (*editor, heading + " " + juce::String (name.data(), name.size()));
        clickMouse (*button, slip);

        auto value = [&p] (const char* id)
        {
            auto* param = p.apvts.getParameter (id);
            return juce::roundToInt (param->convertFrom0to1 (param->getValue()));
        };
        ++clicks;
        missed += value (paramID) != i || ! button->getToggleState();
        wrongSlider += strength->isEnabled() != (value (ParamID::sourceBody) != value (ParamID::body));
    };
    for (int step = 1; step < kNumBodies; ++step)
        for (int i = 0; i < kNumBodies * kNumBodies; ++i)
        {
            choose (ParamID::sourceBody, "Your body is", (i * step + i / kNumBodies) % kNumBodies);
            choose (ParamID::body, "Make it", i % kNumBodies);
        }
    const bool ok = missed == 0 && wrongSlider == 0;
    std::printf ("Body clicks%s: %d of %d missed, strength slider wrong after %d: %s\n",
                 slip ? ", mouse slipping" : "", missed, clicks, wrongSlider, ok ? "ok" : "FAIL");
    return ok;
}

// Clicks the TBX switches in the window and measures what the whole plugin does to a sine.
bool checkTbxSwitches()
{
    PickupSwapProcessor p;
    const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    for (const char* id : { ParamID::source, ParamID::target })
    {
        auto* param = p.apvts.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 ((float) pickupswap::pickupIndex ("lace_red_dually")));
    }
    auto level = [&p] (double hz)
    {
        p.prepareToPlay (48000.0, 48000);
        juce::AudioBuffer<float> audio (2, 48000);
        for (int i = 0; i < 48000; ++i)
            for (int ch = 0; ch < 2; ++ch)
                audio.setSample (ch, i, (float) (0.1 * std::sin (juce::MathConstants<double>::twoPi * hz * i / 48000.0)));
        juce::MidiBuffer midi;
        p.processBlock (audio, midi);
        return juce::Decibels::gainToDecibels (audio.getRMSLevel (0, 24000, 24000) / (0.1f / std::sqrt (2.0f)));
    };
    bool ok = true;
    for (const juce::String card : { "YOUR INSTRUMENT", "SOUNDS LIKE" })
    {
        auto* button = find<juce::Button> (*editor, card + " TBX");
        auto* knob = find<juce::Slider> (*editor, card + " TBX knob");
        if (button == nullptr || knob == nullptr)
            return false;
        const auto off = level (1600.0);
        button->setToggleState (true, juce::sendNotificationSync);
        for (const double at : { 5.0, 7.5, 10.0 })
        {
            knob->setValue (at, juce::sendNotificationSync);
            std::printf ("  %s, TBX on at %.1f: %+.1f dB @ 200, %+.1f @ 800, %+.1f @ 1600, %+.1f @ 3000\n", card.toRawUTF8(), at,
                         level (200.0), level (800.0), level (1600.0), level (3000.0));
            const bool taken = card == "YOUR INSTRUMENT";
            const auto change = level (1600.0) - off;
            ok = ok && (at < 6.0 ? (taken ? change > 5.0f : change < -5.0f) : at < 9.0 || (taken ? change < -1.0f : change > 1.0f));
        }
        button->setToggleState (false, juce::sendNotificationSync);
        ok = ok && std::abs (off) < 0.01f && std::abs (level (1600.0) - off) < 0.01f;
    }
    std::printf ("TBX switches reach the sound: %s\n", ok ? "ok" : "FAIL");
    return ok;
}

// JUCE's own dispatch loop can only run once per process, so use the system's.
void runMessagesFor (int ms)
{
   #if JUCE_WINDOWS
    for (const auto start = GetTickCount64(); GetTickCount64() - start < (ULONGLONG) ms; Sleep (5))
        for (MSG m; PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE);)
        {
            TranslateMessage (&m);
            DispatchMessageW (&m);
        }
   #else
    CFRunLoopRunInMode (kCFRunLoopDefaultMode, ms / 1000.0, false);
   #endif
}

// Opens the real menu, steps into each folder with the keyboard and saves a
// picture of it, then picks a pickup and checks that the choice arrives.
bool snapshotPickupMenu (const juce::File& folder)
{
    using namespace pickupswap;
    PickupSwapProcessor p;
    const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    editor->addToDesktop (0);
    editor->setVisible (true);
    auto* box = find<juce::ComboBox> (*editor, "SOUNDS LIKE");
    auto& desktop = juce::Desktop::getInstance();
    // The open windows, front one last. On Windows a menu's shadow is four more windows, which are empty.
    auto windows = [&desktop]
    {
        std::vector<juce::Component*> list;
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (auto* c = desktop.getComponent (i); c->getNumChildComponents() > 0)
                list.push_back (c);
        return list;
    };
    bool ok = true;

    for (int f = 0; f < (int) kPickupFolders.size(); ++f)
    {
        // Start on the folder's last pickup, so the picture shows how the current one is marked.
        int first = -1, last = -1;
        for (int i = 0; i < kNumPickups; ++i)
            if (kPickups[(size_t) i].type == kPickupFolders[(size_t) f].type && ! kPickups[(size_t) i].retired)
            {
                first = first < 0 ? i : first;
                last = i;
            }
        auto* param = p.apvts.getParameter (ParamID::target);
        param->setValueNotifyingHost (param->convertTo0to1 ((float) last));

        const auto before = windows().size();
        box->showPopup();
        auto* root = windows().back();
        if (windows().size() != before + 1)
        {
            std::printf ("Folder %d: the menu did not open: FAIL\n", f);
            return false;
        }
        for (int i = 0; i <= f; ++i)
            root->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
        root->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
        auto* sub = windows().back();
        if (sub == root)
        {
            std::printf ("Folder %d: the folder did not open: FAIL\n", f);
            return false;
        }
        // The folder opens on the current pickup, its last: one step down wraps to the first.
        sub->keyPressed (juce::KeyPress (juce::KeyPress::downKey));

        // Don't run the message loop while the menu is open: JUCE closes menus
        // when the program isn't the frontmost app.
        const auto screen = desktop.getDisplays().getPrimaryDisplay()->userBounds.toNearestInt();
        std::printf ("Folder %d: %d x %d, on screen: %s\n", f, sub->getWidth(), sub->getHeight(),
                     screen.contains (sub->getScreenBounds()) ? "yes" : "NO");
        ok = screen.contains (sub->getScreenBounds()) && ok;
        for (auto* item : sub->getChildren())
            if (! sub->getLocalBounds().contains (item->getBounds()))
            {
                std::printf ("  a pickup is scrolled out of sight: FAIL\n");
                ok = false;
            }
        ok = writePng (sub->createComponentSnapshot (sub->getLocalBounds(), true, 2.0f),
                       folder.getChildFile ("menu-" + juce::String (f) + ".png")) && ok;
        if (f == 0)
            ok = writePng (root->createComponentSnapshot (root->getLocalBounds(), true, 2.0f),
                           folder.getChildFile ("menu-root.png")) && ok;

        // Return picks the highlighted item: the first pickup in this folder.
        sub->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
        runMessagesFor (300);
        const int chosen = juce::roundToInt (param->convertFrom0to1 (param->getValue()));
        std::printf ("  picked %s: %s\n", kPickups[(size_t) chosen].id.data(), chosen == first ? "ok" : "FAIL");
        ok = ok && chosen == first;
    }
    return ok;
}
}

int main (int argc, char* argv[])
{
    if (argc < 2)
        return 1;

    const juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2)
        juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypefaceName (juce::String::fromUTF8 (argv[2]));
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    folder.createDirectory();
    bool ok = true;

    {
        PickupSwapProcessor p;
        const bool menusOk = checkPickupMenu (p, ParamID::source, "YOUR INSTRUMENT")
                          && checkPickupMenu (p, ParamID::target, "SOUNDS LIKE")
                          && checkPickupMenu (p, ParamID::second, "SECOND PICKUP");
        std::printf ("Pickup menus: %s\n", menusOk ? "ok" : "FAIL");
        ok = menusOk;

        const bool bodyOk = checkBodyButtons (ParamID::sourceBody, "Your body is") && checkBodyButtons (ParamID::body, "Make it");
        std::printf ("Body buttons: %s\n", bodyOk ? "ok" : "FAIL");
        ok = ok && bodyOk;
        ok = checkBodyClicks (false) && ok;
        ok = checkBodyClicks (true) && ok;
        ok = checkTbxSwitches() && ok;
    }

    ok = snapshotPickupMenu (folder) && ok;

    {
        // A v1 session has no position, second-pickup, body or TBX parameters: loading one must switch them off.
        PickupSwapProcessor old, p;
        auto state = old.apvts.copyState();
        for (const char* id : { ParamID::posShift, ParamID::sourcePos, ParamID::targetPos,
                                ParamID::secondOn, ParamID::second, ParamID::secondPos,
                                ParamID::body, ParamID::bodyAmount, ParamID::sourceBody,
                                ParamID::sourceTbx, ParamID::sourceKnob, ParamID::targetTbx, ParamID::targetKnob })
            state.removeChild (state.getChildWithProperty ("id", id), nullptr);
        juce::MemoryBlock data;
        juce::AudioProcessor::copyXmlToBinary (*state.createXml(), data);

        auto* shift = p.apvts.getParameter (ParamID::posShift);
        shift->setValueNotifyingHost (1.0f);
        auto* second = p.apvts.getParameter (ParamID::secondOn);
        second->setValueNotifyingHost (1.0f);
        auto* body = p.apvts.getParameter (ParamID::body);
        body->setValueNotifyingHost (1.0f);
        auto* ownBody = p.apvts.getParameter (ParamID::sourceBody);
        ownBody->setValueNotifyingHost (1.0f);
        auto* ownTbx = p.apvts.getParameter (ParamID::sourceTbx);
        ownTbx->setValueNotifyingHost (1.0f);
        auto* tbx = p.apvts.getParameter (ParamID::targetTbx);
        tbx->setValueNotifyingHost (1.0f);
        const bool wasOn = ownTbx->getValue() > 0.5f && tbx->getValue() > 0.5f && ownBody->getValue() > 0.5f && shift->getValue() > 0.5f && second->getValue() > 0.5f && body->getValue() > 0.5f;
        p.setStateInformation (data.getData(), (int) data.getSize());
        const bool v1Ok = wasOn && state.getNumChildren() == 8 && shift->getValue() < 0.5f && second->getValue() < 0.5f
                          && body->getValue() == 0.0f && ownBody->getValue() == 0.0f
                          && ownTbx->getValue() < 0.5f && tbx->getValue() < 0.5f;
        std::printf ("v1 session loads with position shift, second pickup, body and TBX off: %s\n", v1Ok ? "ok" : "FAIL");
        ok = ok && v1Ok;

        shift->setValueNotifyingHost (1.0f);
        body->setValueNotifyingHost (body->convertTo0to1 (2.0f));  // hollow
        p.prepareToPlay (48000.0, 512);
        std::printf ("Reported latency with position shift and body on: %d samples\n", p.getLatencySamples());
        ok = ok && p.getLatencySamples() == 0;
        const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        ok = writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f),
                       folder.getChildFile ("editor-position-on.png")) && ok;
    }

    {
        // Red Lace at the bridge plus Silver in the middle.
        PickupSwapProcessor p;
        auto set = [&p] (const char* id, double v)
        {
            auto* param = p.apvts.getParameter (id);
            param->setValueNotifyingHost (param->convertTo0to1 ((float) v));
        };
        set (ParamID::target, pickupswap::pickupIndex ("lace_red"));
        set (ParamID::posShift, 1);
        set (ParamID::targetPos, pickupswap::kBridgePosition * 100.0);
        set (ParamID::secondOn, 1);
        const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        ok = writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f),
                       folder.getChildFile ("editor-second-pickup.png")) && ok;
    }

    {
        // A Red Dually with a TBX at 10, made into a Strat with its TBX at 3.
        PickupSwapProcessor p;
        auto set = [&p] (const char* id, double v)
        {
            auto* param = p.apvts.getParameter (id);
            param->setValueNotifyingHost (param->convertTo0to1 ((float) v));
        };
        set (ParamID::source, pickupswap::pickupIndex ("lace_red_dually"));
        set (ParamID::target, pickupswap::pickupIndex ("strat_vintage"));
        set (ParamID::sourceTbx, 1);
        set (ParamID::sourceKnob, 10);
        set (ParamID::targetTbx, 1);
        set (ParamID::targetKnob, 3);
        const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        ok = writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f),
                       folder.getChildFile ("editor-tbx.png")) && ok;
    }

    {
        // A bass: Jazz Bass to mudbucker, with position shift on.
        PickupSwapProcessor p;
        auto set = [&p] (const char* id, double v)
        {
            auto* param = p.apvts.getParameter (id);
            param->setValueNotifyingHost (param->convertTo0to1 ((float) v));
        };
        set (ParamID::source, pickupswap::pickupIndex ("jazz_bass"));
        set (ParamID::target, pickupswap::pickupIndex ("mudbucker"));
        set (ParamID::posShift, 1);
        const std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        ok = writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f),
                       folder.getChildFile ("editor-bass.png")) && ok;
    }

    PickupSwapProcessor processor;
    auto* target = processor.apvts.getParameter (ParamID::target);
    for (const char* id : { "jazzmaster", "jb_jr", "lace_silver", "mustang", "mustang_bass", "rockfield_mafia", "teisco_top20", "off_kiltertron", "lollar_blademaster", "lollar_regal", "lollar_mini", "rockfield_fat_ass" })
    {
        target->setValueNotifyingHost (target->convertTo0to1 ((float) pickupswap::pickupIndex (id)));
        const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok = writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f),
                       folder.getChildFile ("editor-" + juce::String (id) + ".png")) && ok;
    }

    constexpr int cols = 5, w = 360, h = 230;
    const int rows = (pickupswap::kNumPickups + cols - 1) / cols;
    juce::Image sheet (juce::Image::ARGB, cols * w, rows * h, true);
    {
        juce::Graphics g (sheet);
        g.fillAll (juce::Colour (0xff2b2d33));
        for (int i = 0; i < pickupswap::kNumPickups; ++i)
        {
            juce::Rectangle<int> cell ((i % cols) * w, (i / cols) * h, w, h);
            const auto id = pickupswap::kPickups[(size_t) i].id;
            g.setColour (juce::Colours::white);
            g.setFont (juce::Font (juce::FontOptions (18.0f)));
            g.drawText (juce::String (id.data(), id.size()), cell.removeFromBottom (36), juce::Justification::centred);
            pickupswap::drawPickup (g, cell.reduced (16).toFloat(), i);
        }
    }
    ok = writePng (sheet, folder.getChildFile ("pickups.png")) && ok;
    return ok ? 0 : 1;
}
