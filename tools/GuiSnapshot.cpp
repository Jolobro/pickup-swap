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
}

int main (int argc, char* argv[])
{
    if (argc < 2)
        return 1;

    const juce::ScopedJuceInitialiser_GUI init;
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    folder.createDirectory();
    bool ok = true;

    PickupSwapProcessor processor;
    for (int preset : { 0, 6 })
    {
        processor.setCurrentProgram (preset);
        const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok = writePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f),
                       folder.getChildFile ("editor-" + juce::String (preset) + ".png")) && ok;
    }

    constexpr int cols = 4, w = 360, h = 230;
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
