#include "PickupArt.h"

namespace pickupswap
{
namespace
{
using juce::Colour;
using juce::Graphics;
using Rect = juce::Rectangle<float>;

// Everything is drawn on a 320 x 170 canvas, then scaled to fit.
constexpr float kW = 320.0f, kH = 170.0f;
constexpr float kCx = kW / 2, kCy = kH / 2;
constexpr float kStringGap = 33.0f;

const Colour kSteel { 0xffc3c8cd };
const Colour kBlack { 0xff1d1d20 };

Rect centred (float w, float h, float cy = kCy) { return { kCx - w / 2, cy - h / 2, w, h }; }
float stringX (int i, float gap = kStringGap) { return kCx + ((float) i - 2.5f) * gap; }

void shadow (Graphics& g, Rect r, float corner)
{
    for (int i = 4; i > 0; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.09f));
        g.fillRoundedRectangle (r.translated (0, 3).expanded ((float) i * 1.3f), corner + (float) i);
    }
}

void plastic (Graphics& g, Rect r, float corner, Colour c)
{
    shadow (g, r, corner);
    g.setGradientFill ({ c.brighter (0.12f), 0, r.getY(), c.darker (0.18f), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::white.withAlpha (c.getBrightness() > 0.5f ? 0.55f : 0.16f));
    g.drawRoundedRectangle (r.reduced (1.5f), juce::jmax (0.0f, corner - 1.5f), 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawRoundedRectangle (r, corner, 1.0f);
}

void metal (Graphics& g, Rect r, float corner, Colour c)
{
    shadow (g, r, corner);
    juce::ColourGradient grad (c.brighter (0.5f), r.getX(), r.getY(),
                               c.darker (0.35f), r.getRight(), r.getBottom(), false);
    grad.addColour (0.35, c);
    grad.addColour (0.5,  c.brighter (0.7f));
    grad.addColour (0.62, c.darker (0.08f));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (1.5f), juce::jmax (0.0f, corner - 1.5f), 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, corner, 1.0f);
}

void pole (Graphics& g, float x, float y, float radius, bool slotted)
{
    const Rect r (x - radius, y - radius, radius * 2, radius * 2);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (r.expanded (1.2f).translated (0, 0.6f));
    g.setGradientFill ({ juce::Colour (0xfff2f4f6), r.getX(), r.getY(),
                         juce::Colour (0xff858b91), r.getRight(), r.getBottom(), false });
    g.fillEllipse (r);

    if (slotted)
    {
        g.setColour (juce::Colour (0xff3c4045));
        const float d = radius * 0.62f;
        g.drawLine (x - d, y + d * 0.5f, x + d, y - d * 0.5f, 1.7f);
    }
}

void poleRow (Graphics& g, float y, float radius, bool slotted, float gap = kStringGap)
{
    for (int i = 0; i < 6; ++i)
        pole (g, stringX (i, gap), y, radius, slotted);
}

void bassPoles (Graphics& g, float y, float radius, bool slotted, float gap = 58.0f)
{
    for (int i = 0; i < 4; ++i)
        pole (g, kCx + ((float) i - 1.5f) * gap, y, radius, slotted);
}

// Bass single coils have two poles per string, one either side of it.
void polePairs (Graphics& g, float centreX, float y, int strings, float gap)
{
    for (int i = 0; i < strings; ++i)
        for (float side : { -9.0f, 9.0f })
            pole (g, centreX + ((float) i - (float) (strings - 1) / 2) * gap + side, y, 6.0f, false);
}

void mountingRing (Graphics& g, Colour c)
{
    plastic (g, centred (310, 156), 10, c);
    for (float x : { 14.0f, kW - 14.0f })
        for (float y : { 16.0f, kH - 16.0f })
            pole (g, x, y, 4.5f, true);
}

void laceCover (Graphics& g, float cy, Colour body, Colour mark)
{
    const auto r = centred (268, 58, cy);
    plastic (g, r, 26, body);

    // No pole pieces: just the fine comb down the middle.
    const auto teeth = body.getBrightness() > 0.5f ? juce::Colours::black.withAlpha (0.4f)
                                                   : juce::Colours::white.withAlpha (0.35f);
    g.setColour (teeth);
    for (float x = r.getX() + 30; x <= r.getRight() - 30; x += 5.0f)
        g.fillRect (x, cy - 4.0f, 1.8f, 8.0f);

    g.setColour (mark);
    g.fillRoundedRectangle (r.getRight() - 58, cy + 12, 24, 6, 3);
}

void steelBlade (Graphics& g, Rect blade)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (blade.expanded (1.5f), 3);
    g.setGradientFill ({ kSteel.brighter (0.5f), 0, blade.getY(),
                         kSteel.darker (0.5f), 0, blade.getBottom(), false });
    g.fillRoundedRectangle (blade, 2);
}

void singleCoilScrews (Graphics& g)
{
    pole (g, 12, kCy, 5.0f, true);
    pole (g, kW - 12, kCy, 5.0f, true);
}

void drawShape (Graphics& g, const PickupArt& art)
{
    const Colour body (art.body), accent (art.accent);

    switch (art.shape)
    {
        case PickupShape::coveredHumbucker:
            mountingRing (g, accent);
            metal (g, centred (264, 124), 9, body);
            poleRow (g, kCy + 31, 6.5f, true);
            break;

        case PickupShape::openHumbucker:
            mountingRing (g, accent);
            g.setColour (juce::Colours::black);
            g.fillRoundedRectangle (centred (266, 126), 5);
            plastic (g, centred (260, 58, kCy - 31), 5, body);
            plastic (g, centred (260, 58, kCy + 31), 5, body);
            poleRow (g, kCy - 31, 6.5f, false);
            poleRow (g, kCy + 31, 6.5f, true);
            break;

        case PickupShape::wideRange:
        case PickupShape::regal:
            metal (g, centred (304, 146), 11, body);
            // Its signature: three screws on each coil, on opposite halves.
            // Lollar's photo of the Regal shows them the other way round.
            for (int i = 0; i < 6; ++i)
                pole (g, stringX (i, 40), (i < 3) == (art.shape == PickupShape::wideRange) ? kCy + 36 : kCy - 36, 7.5f, true);
            break;

        case PickupShape::filtertron:
            metal (g, centred (284, 126), 8, body);
            plastic (g, centred (240, 76), 4, kBlack);
            poleRow (g, kCy - 19, 7.5f, true);
            poleRow (g, kCy + 19, 7.5f, true);
            break;

        case PickupShape::toaster:
            metal (g, centred (284, 122), 12, body);
            plastic (g, centred (236, 27, kCy - 24), 4, kBlack);
            plastic (g, centred (236, 27, kCy + 24), 4, kBlack);
            break;

        case PickupShape::soapbar:
            plastic (g, centred (296, 124), 17, body);
            poleRow (g, kCy, 7.5f, true);
            // The two mounting screws sit between the pole pieces.
            pole (g, (stringX (1) + stringX (2)) / 2, kCy, 4.2f, true);
            pole (g, (stringX (3) + stringX (4)) / 2, kCy, 4.2f, true);
            break;

        case PickupShape::jazzmaster:
            plastic (g, centred (304, 136), 14, body);
            poleRow (g, kCy, 7.0f, false);
            break;

        case PickupShape::strat:
            singleCoilScrews (g);
            plastic (g, centred (268, 62), 28, body);
            poleRow (g, kCy, 7.0f, false);
            break;

        case PickupShape::plainCover:
            // Strat-sized, but the closed cover hides the poles.
            singleCoilScrews (g);
            plastic (g, centred (268, 62), 28, body);
            break;

        case PickupShape::teleBridge:
            metal (g, centred (312, 156), 6, accent);
            plastic (g, centred (284, 92), 34, body);
            poleRow (g, kCy, 7.5f, false);
            pole (g, 30, kCy - 56, 5.0f, true);
            pole (g, kW - 30, kCy - 56, 5.0f, true);
            pole (g, kCx, kCy + 62, 5.0f, true);
            break;

        case PickupShape::jaguar:
        {
            // Notched steel claw either side of a narrow single coil.
            metal (g, centred (286, 106), 12, accent);
            g.setColour (juce::Colour (0xff24262b));
            for (int i = 0; i < 6; ++i)
                for (float y : { kCy - 54.0f, kCy + 41.0f })
                    g.fillRoundedRectangle (stringX (i) - 8, y, 16, 13, 3);
            singleCoilScrews (g);
            plastic (g, centred (264, 60), 28, body);
            poleRow (g, kCy, 7.0f, false);
            break;
        }

        case PickupShape::lace:
            singleCoilScrews (g);
            laceCover (g, kCy, body, accent);
            break;

        case PickupShape::laceDual:
            laceCover (g, kCy - 32, body, accent);
            laceCover (g, kCy + 32, body, accent);
            break;

        case PickupShape::miniHumbucker:
            singleCoilScrews (g);
            plastic (g, centred (268, 66), 28, body);
            poleRow (g, kCy - 13, 5.0f, false);
            poleRow (g, kCy + 13, 5.0f, true);
            break;

        case PickupShape::lipstick:
        {
            // A plain chrome tube (a real lipstick case), lit from above.
            singleCoilScrews (g);
            const auto tube = centred (270, 54);
            shadow (g, tube, 20);
            juce::ColourGradient shine (body.darker (0.25f), 0, tube.getY(),
                                        body.darker (0.75f), 0, tube.getBottom(), false);
            shine.addColour (0.28, juce::Colours::white);
            shine.addColour (0.5,  body);
            shine.addColour (0.72, body.darker (0.5f));
            shine.addColour (0.88, body);
            g.setGradientFill (shine);
            g.fillRoundedRectangle (tube, 20);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawRoundedRectangle (tube, 20, 1.0f);
            g.drawLine (kCx, tube.getY(), kCx, tube.getBottom(), 1.2f);  // where the halves meet
            break;
        }

        case PickupShape::rails:
            singleCoilScrews (g);
            plastic (g, centred (268, 66), 28, body);
            for (float y : { kCy - 13.0f, kCy + 13.0f })
                steelBlade (g, centred (206, 7, y));
            break;

        case PickupShape::goldFoil:
        {
            // Textured foil showing through a window in a chrome frame.
            metal (g, centred (300, 118), 14, body);
            const auto foil = centred (250, 72);
            g.setGradientFill ({ accent.brighter (0.5f), foil.getX(), foil.getY(),
                                 accent.darker (0.3f), foil.getRight(), foil.getBottom(), false });
            g.fillRoundedRectangle (foil, 6);
            for (int row = 0; row < 8; ++row)
                for (int col = 0; col < 30; ++col)
                {
                    const float x = foil.getX() + 5 + (float) col * 8 + (row % 2 == 0 ? 0.0f : 4.0f);
                    const float y = foil.getY() + 5 + (float) row * 8.3f;
                    g.setColour (accent.darker (0.7f).withAlpha (0.6f));
                    g.fillEllipse (x, y, 3.6f, 3.6f);
                    g.setColour (juce::Colours::white.withAlpha (0.45f));
                    g.fillEllipse (x - 0.8f, y - 0.8f, 1.8f, 1.8f);
                }
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.drawRoundedRectangle (foil, 6, 1.6f);
            pole (g, 22, kCy, 4.5f, true);
            pole (g, kW - 22, kCy, 4.5f, true);
            break;
        }

        case PickupShape::barPickup:
        {
            // One long blade in a bound, six-sided plate; the magnets are inside the guitar.
            const auto r = centred (300, 92);
            juce::Path plate;
            plate.startNewSubPath (r.getX(), kCy);
            plate.lineTo (r.getX() + 24, r.getY());
            plate.lineTo (r.getRight() - 24, r.getY());
            plate.lineTo (r.getRight(), kCy);
            plate.lineTo (r.getRight() - 24, r.getBottom());
            plate.lineTo (r.getX() + 24, r.getBottom());
            plate.closeSubPath();
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            g.fillPath (plate, juce::AffineTransform::translation (0, 4));
            g.setGradientFill ({ body.brighter (0.15f), 0, r.getY(), body.darker (0.2f), 0, r.getBottom(), false });
            g.fillPath (plate);
            g.setColour (accent);
            g.strokePath (plate, juce::PathStrokeType (5.0f, juce::PathStrokeType::mitered));
            steelBlade (g, centred (214, 10));
            pole (g, 34, kCy, 4.5f, true);
            pole (g, kW - 34, kCy, 4.5f, true);
            break;
        }

        case PickupShape::horseshoe:
        case PickupShape::horseshoeBass:
            // Two magnets arch over the strings, leaving the poles in the gap.
            plastic (g, centred (270, 80), 6, kBlack);
            if (art.shape == PickupShape::horseshoeBass)
                bassPoles (g, kCy, 7.5f, true);
            else
                poleRow (g, kCy, 7.0f, true);
            metal (g, centred (296, 50, kCy - 42), 7, body);
            metal (g, centred (296, 50, kCy + 42), 7, body);
            break;

        case PickupShape::alumitone:
            // An open aluminium frame: the frame itself is the coil.
            metal (g, centred (284, 126), 12, body);
            for (float y : { kCy - 32.0f, kCy + 32.0f })
            {
                const auto slot = centred (244, 36, y);
                g.setColour (juce::Colour (0xff101114));
                g.fillRoundedRectangle (slot, 10);
                metal (g, slot.reduced (14, 12), 5, body.darker (0.25f));
            }
            break;

        case PickupShape::active:
            mountingRing (g, body);
            plastic (g, centred (264, 122), 9, body.brighter (0.06f));
            // Sealed: no poles, just a small badge.
            g.setColour (kSteel);
            g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
            g.drawText ("81", centred (50, 24, kCy + 40).translated (96, 0), juce::Justification::centred);
            break;

        case PickupShape::firebird:
            singleCoilScrews (g);
            metal (g, centred (268, 92), 7, body);
            break;

        case PickupShape::dynasonic:
            metal (g, centred (300, 128), 12, accent);
            plastic (g, centred (264, 96), 8, body);
            // Big magnets, each with its own height screw beside it.
            poleRow (g, kCy - 16, 10.5f, false, 38);
            poleRow (g, kCy + 26, 5.0f, true, 38);
            break;

        case PickupShape::splitCoil:
            // Two halves, two strings each, one nearer the neck.
            for (float side : { -1.0f, 1.0f })
            {
                const float x = kCx + side * 74, y = kCy + side * 34;
                plastic (g, Rect (144, 62).withCentre ({ x, y }), 8, body);
                polePairs (g, x, y, 2, 62);
            }
            break;

        case PickupShape::splitOval:
            // Split like a Precision, but smaller rounded covers that hide the poles.
            for (float side : { -1.0f, 1.0f })
                plastic (g, Rect (134, 56).withCentre ({ kCx + side * 70, kCy + side * 31 }), 27, body);
            break;

        case PickupShape::jazzBass:
            plastic (g, centred (306, 54), 8, body);
            polePairs (g, kCx, kCy, 4, 66);
            break;

        case PickupShape::stingray:
            plastic (g, centred (300, 122), 20, body);
            bassPoles (g, kCy - 26, 12.0f, false, 64);
            bassPoles (g, kCy + 26, 12.0f, false, 64);
            break;

        case PickupShape::mudbucker:
            // The biggest of the lot: a deep chrome box with a row of screws.
            metal (g, centred (314, 162), 14, body);
            bassPoles (g, kCy, 9.0f, true, 62);
            break;

        case PickupShape::staple:
            // Flat bar poles, like staples, with a height screw for each.
            metal (g, centred (284, 104), 8, body);
            for (int i = 0; i < 4; ++i)
            {
                g.setColour (kBlack);
                g.fillRoundedRectangle (Rect (36, 9).withCentre ({ kCx + ((float) i - 1.5f) * 58, kCy - 18 }), 3);
            }
            bassPoles (g, kCy + 22, 5.5f, true);
            break;

        case PickupShape::thunderbird:
            metal (g, centred (308, 124), 12, body.darker (0.2f));
            metal (g, centred (264, 84), 7, body);
            break;

        case PickupShape::hiGain:
            // The toaster without its cover: six big button-top poles on a black bobbin.
            metal (g, centred (300, 118), 10, accent);
            plastic (g, centred (256, 88), 10, body);
            poleRow (g, kCy, 13.0f, false, 38);
            pole (g, 21, kCy, 4.5f, true);
            pole (g, kW - 21, kCy, 4.5f, true);
            break;

        case PickupShape::metalCover:
            // Narrow closed metal cover, no visible poles.
            singleCoilScrews (g);
            metal (g, centred (262, 56), 26, body);
            break;

        case PickupShape::gibsonMini:
            // A small covered humbucker in a P-90-sized surround, screws near one edge.
            plastic (g, centred (300, 124), 14, accent);
            metal (g, centred (244, 84), 7, body);
            poleRow (g, kCy + 27, 5.0f, true);
            break;

        case PickupShape::triSonic:
            // Rounded chrome cover with a round hole over each string.
            singleCoilScrews (g);
            metal (g, centred (268, 82), 36, body);
            for (int i = 0; i < 6; ++i)
            {
                g.setColour (juce::Colour (0xff101114));
                g.fillEllipse (Rect (21, 21).withCentre ({ stringX (i), kCy }));
            }
            break;

        case PickupShape::bassSoapbar:
            // Sealed block: no poles, just the mounting screws in opposite corners.
            plastic (g, centred (312, 112), 12, body);
            pole (g, 18, kCy + 42, 5.0f, true);
            pole (g, kW - 18, kCy - 42, 5.0f, true);
            break;

        case PickupShape::bassSingle:
            // One big pole per string on a bare bobbin.
            singleCoilScrews (g);
            plastic (g, centred (268, 70), 30, body);
            bassPoles (g, kCy, 9.0f, false);
            break;

        case PickupShape::chromeFrame:
            // Chrome frame round a plastic insert with six slotted screws.
            singleCoilScrews (g);
            metal (g, centred (272, 92), 9, body);
            plastic (g, centred (236, 38), 2, accent);
            poleRow (g, kCy, 8.0f, true);
            break;

        case PickupShape::bigPoleStrat:
            // Quarter-inch magnets: nearly twice the usual width.
            singleCoilScrews (g);
            plastic (g, centred (268, 62), 28, body);
            poleRow (g, kCy, 12.0f, false);
            break;

        case PickupShape::domePoles:
            // Oversized dome-topped poles on both coils.
            mountingRing (g, accent);
            plastic (g, centred (262, 124), 5, body);
            poleRow (g, kCy - 29, 14.0f, false, 38);
            poleRow (g, kCy + 29, 14.0f, false, 38);
            break;

        case PickupShape::offKilter:
            // Two unlike coils in a Filter'Tron cover: rod magnets above, a bar below.
            metal (g, centred (290, 126), 14, body);
            plastic (g, centred (236, 26, kCy - 32), 5, kBlack);
            poleRow (g, kCy - 32, 9.5f, false, 40);
            g.setColour (kBlack);
            g.fillRect (centred (5, 40, kCy + 1));
            plastic (g, centred (236, 20, kCy + 31), 5, kBlack);
            steelBlade (g, centred (226, 10, kCy + 31));
            pole (g, 25, kCy, 4.5f, true);
            pole (g, kW - 25, kCy, 4.5f, true);
            break;

        case PickupShape::bladeJazzmaster:
            // A Jazzmaster cover with one long blade, wider than the strings, instead of poles.
            plastic (g, centred (304, 136), 14, body);
            steelBlade (g, centred (214, 9));
            break;
    }
}
} // namespace

void drawPickup (Graphics& g, Rect area, int index)
{
    const auto& model = kPickups[(size_t) juce::jlimit (0, kNumPickups - 1, index)];
    const float scale = juce::jmin (area.getWidth() / kW, area.getHeight() / kH);

    const Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::scale (scale)
                        .translated (area.getCentreX() - kCx * scale, area.getCentreY() - kCy * scale));
    drawShape (g, *findPickupArt (model.id));
}

} // namespace pickupswap
