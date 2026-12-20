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
            metal (g, centred (304, 146), 11, body);
            // Its signature: three screws on each coil, on opposite halves.
            for (int i = 0; i < 6; ++i)
                pole (g, stringX (i, 40), i < 3 ? kCy + 36 : kCy - 36, 7.5f, true);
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
            {
                const auto blade = centred (206, 7, y);
                g.setColour (juce::Colours::black.withAlpha (0.45f));
                g.fillRoundedRectangle (blade.expanded (1.5f), 3);
                g.setGradientFill ({ kSteel.brighter (0.5f), 0, blade.getY(),
                                     kSteel.darker (0.5f), 0, blade.getBottom(), false });
                g.fillRoundedRectangle (blade, 2);
            }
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
