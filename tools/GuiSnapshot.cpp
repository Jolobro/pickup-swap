// Renders the plugin window and every pickup drawing to PNG files, so the GUI
// can be checked without opening a DAW.   Usage: GuiSnapshot <output folder>

#include "PickupArt.h"
#include "PluginEditor.h"

namespace
{
bool writePng (const juce::Image& image, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
}

juce::ComboBox* findBox (juce::Component& parent, const juce::String& title)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* box = dynamic_cast<juce::ComboBox*> (child); box != nullptr && box->getTitle() == title)
            return box;
        if (auto* found = findBox (*child, title))
            return found;
    }
    return nullptr;
}

// Every pickup must be in a folder, and menu and parameter must always agree.
bool checkPickupMenu (PickupSwapProcessor& processor, const char* paramID, const juce::String& title)
{
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* box = findBox (*editor, title);
    auto* param = processor.apvts.getParameter (paramID);
    if (box == nullptr || box->getNumItems() != pickupswap::kNumPickups)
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
        box->setSelectedId (i + 1, juce::sendNotificationSync);
        if (juce::roundToInt (param->convertFrom0to1 (param->getValue())) != i)
            return false;
    }
    return true;
}
}

int main (int argc, char* argv[])
{
    if (argc < 2)
        return 1;

    const juce::ScopedJuceInitialiser_GUI init;
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    folder.createDirectory();
    bool ok = true;

    {
        PickupSwapProcessor p;
        const bool menusOk = checkPickupMenu (p, ParamID::source, "YOUR GUITAR")
                          && checkPickupMenu (p, ParamID::target, "SOUNDS LIKE")
                          && checkPickupMenu (p, ParamID::second, "SECOND PICKUP");
        std::printf ("Pickup menus: %s\n", menusOk ? "ok" : "FAIL");
        ok = menusOk;
    }

    {
        // A v1 session has no position or second-pickup parameters: loading one must switch both off.
        PickupSwapProcessor old, p;
        auto state = old.apvts.copyState();
        for (const char* id : { ParamID::posShift, ParamID::sourcePos, ParamID::targetPos,
                                ParamID::secondOn, ParamID::second, ParamID::secondPos })
            state.removeChild (state.getChildWithProperty ("id", id), nullptr);
        juce::MemoryBlock data;
        juce::AudioProcessor::copyXmlToBinary (*state.createXml(), data);

        auto* shift = p.apvts.getParameter (ParamID::posShift);
        shift->setValueNotifyingHost (1.0f);
        auto* second = p.apvts.getParameter (ParamID::secondOn);
        second->setValueNotifyingHost (1.0f);
        const bool wasOn = shift->getValue() > 0.5f && second->getValue() > 0.5f;
        p.setStateInformation (data.getData(), (int) data.getSize());
        const bool v1Ok = wasOn && state.getNumChildren() == 8 && shift->getValue() < 0.5f && second->getValue() < 0.5f;
        std::printf ("v1 session loads with position shift and second pickup off: %s\n", v1Ok ? "ok" : "FAIL");
        ok = ok && v1Ok;

        shift->setValueNotifyingHost (1.0f);
        p.prepareToPlay (48000.0, 512);
        std::printf ("Reported latency with position shift on: %d samples\n", p.getLatencySamples());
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

    PickupSwapProcessor processor;
    auto* target = processor.apvts.getParameter (ParamID::target);
    for (const char* id : { "jazzmaster", "jb_jr", "lace_silver" })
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
