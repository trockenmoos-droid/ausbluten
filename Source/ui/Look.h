// AUSBLUTEN — visual language: handmade paper, ink, moss
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace ab::ui
{
namespace col
{
    const juce::Colour moss     { 0xff1d261b };   // around the sheet
    const juce::Colour mossDeep { 0xff151c14 };
    const juce::Colour paper    { 0xffece5d5 };
    const juce::Colour paperDk  { 0xffddd4c0 };
    const juce::Colour ink      { 0xff1b1913 };
    const juce::Colour inkSoft  { 0xff5a554a };
    const juce::Colour inkFaint { 0xff9c9584 };
    const juce::Colour green    { 0xff4e6a2c };   // moss green accent (on paper)
    const juce::Colour lichen   { 0xffa9c46a };   // lichen green highlight
}

inline juce::Font font (float h, bool bold = false, float tracking = 0.0f)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain).withKerningFactor (tracking));
}

inline float jitter (int i, int seed)
{
    uint32_t h = (uint32_t) i * 2654435761u + (uint32_t) seed * 40503u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    return (float) (h & 0xffff) / 65535.0f;
}

// An ink brush ring with uneven thickness — the knob body
inline void brushArc (juce::Graphics& g, juce::Point<float> c, float r, float a0, float a1, float w, juce::Colour colour, int seed)
{
    const int n = juce::jmax (8, (int) (std::abs (a1 - a0) * r / 2.0f));
    for (int pass = 0; pass < 2; ++pass)
    {
        juce::Path p;
        for (int i = 0; i <= n; ++i)
        {
            const float t = (float) i / (float) n;
            const float a = a0 + (a1 - a0) * t;
            const float rr = r + (jitter (i / 3, seed + pass) - 0.5f) * w * 0.35f;
            const auto pt = c + juce::Point<float> (std::sin (a) * rr, -std::cos (a) * rr);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (colour.withMultipliedAlpha (pass == 0 ? 0.55f : 0.9f));
        g.strokePath (p, juce::PathStrokeType (pass == 0 ? w : w * 0.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// a short brush stroke, used under group titles
inline void brushStroke (juce::Graphics& g, float x0, float x1, float y, float w, juce::Colour c, int seed)
{
    juce::Path p;
    const int n = 24;
    for (int i = 0; i <= n; ++i)
    {
        const float t = (float) i / n;
        const auto pt = juce::Point<float> (x0 + (x1 - x0) * t, y + (jitter (i, seed) - 0.5f) * 1.2f);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    for (int k = 0; k < 3; ++k)
    {
        g.setColour (c.withMultipliedAlpha (0.35f + 0.2f * k));
        g.strokePath (p, juce::PathStrokeType (w * (1.0f - 0.25f * k), juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0, (k - 1) * 0.6f));
    }
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::paper);
        setColour (juce::PopupMenu::textColourId, col::ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::green);
        setColour (juce::PopupMenu::highlightedTextColourId, col::paper);
        setColour (juce::PopupMenu::headerTextColourId, col::inkSoft);
        setColour (juce::ComboBox::textColourId, col::ink);
        setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::outlineColourId, col::inkFaint);
        setColour (juce::ComboBox::arrowColourId, col::inkSoft);
        setColour (juce::TextButton::textColourOffId, col::ink);
        setColour (juce::TextButton::textColourOnId, col::paper);
        setColour (juce::Label::textColourId, col::ink);
        setColour (juce::TooltipWindow::backgroundColourId, col::ink);
        setColour (juce::TooltipWindow::textColourId, col::paper);
        setColour (juce::AlertWindow::backgroundColourId, col::paper);
        setColour (juce::AlertWindow::textColourId, col::ink);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 3.0f;
        const auto c = b.getCentre();
        const int seed = (int) (s.getName().hashCode() & 0x7fff);
        const bool hot = s.isMouseOverOrDragging();
        // faint full ring, then the value as green ink
        brushArc (g, c, r, a0, a1, 3.0f, col::inkFaint.withAlpha (0.55f), seed);
        const float av = a0 + pos * (a1 - a0);
        if (pos > 0.002f) brushArc (g, c, r, a0, av, hot ? 5.5f : 4.8f, col::green, seed + 1);
        // pointer: a small ink drop
        const auto tip = c + juce::Point<float> (std::sin (av) * (r - 9.0f), -std::cos (av) * (r - 9.0f));
        juce::Path drop; drop.startNewSubPath (c + juce::Point<float> (std::sin (av) * 3.0f, -std::cos (av) * 3.0f)); drop.lineTo (tip);
        g.setColour (col::ink);
        g.strokePath (drop, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (c));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto b = juce::Rectangle<int> (0, 0, w, h).toFloat();
        g.setColour (col::paperDk.withAlpha (box.isMouseOver() ? 0.9f : 0.55f));
        g.fillRoundedRectangle (b.reduced (0.5f), 3.0f);
        brushStroke (g, 4, (float) w - 4, (float) h - 2.0f, 1.6f, col::inkSoft, (int) (box.getName().hashCode() & 0xff));
        juce::Path tri;
        const float ax = (float) w - 12, ay = (float) h * 0.5f;
        tri.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (col::inkSoft); g.fillPath (tri);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override
    {
        l.setBounds (4, 0, box.getWidth() - 20, box.getHeight() - 2);
        l.setFont (getComboBoxFont (box));
        l.setJustificationType (juce::Justification::centredLeft);
    }
    juce::Font getPopupMenuFont() override { return font (14.0f); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        if (on)
        {
            g.setColour (col::green.withAlpha (down ? 1.0f : 0.92f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        }
        else
        {
            g.setColour (col::paperDk.withAlpha (over ? 0.95f : 0.6f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (col::inkSoft.withAlpha (0.7f));
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.1f);
        }
    }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (13.5f, h * 0.6f), true, 0.06f); }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (col::paper);
        g.setColour (col::inkFaint); g.drawRect (0, 0, w, h);
    }
};
}
