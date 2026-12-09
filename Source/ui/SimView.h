// AUSBLUTEN — the living sheet on screen
#pragma once
#include "../PluginProcessor.h"
#include "Look.h"

namespace ab::ui
{
class SimView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit SimView (Processor& p) : proc (p)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    std::function<void()> onLoadRequest;

    void tick()
    {
        if (proc.sim.copyFrame (frame, serial))
        {
            serial = frame.serial;
            render();
            repaint();
        }
    }

    void resized() override
    {
        paper = makePaper (getWidth(), getHeight(), 23, false);
        fibres = makeFibres (getWidth(), getHeight());
    }

    void paint (juce::Graphics& g) override
    {
        g.setOpacity (1.0f);
        g.drawImageAt (paper, 0, 0);
        g.setOpacity (1.0f);
        if (inkImg.isValid()) g.drawImageAt (inkImg, 0, 0);
        g.drawImageAt (fibres, 0, 0);

        // a soft shadow along the edge: the sheet lies on the bigger sheet
        g.setColour (col::ink.withAlpha (0.10f));
        g.drawRect (getLocalBounds(), 1);

        const bool frozen = proc.apvts.getRawParameterValue (pid::freeze)->load() > 0.5f;
        g.setFont (font (11.0f, false, 0.06f));
        g.setColour (col::inkSoft.withAlpha (0.8f));
        g.drawText (proc.getSheetName(), getLocalBounds().reduced (10, 8), juce::Justification::bottomLeft);
        if (frozen)
        {
            g.setColour (col::green);
            g.setFont (font (11.5f, true, 0.2f));
            g.drawText ("EINGEFROREN", getLocalBounds().reduced (10, 8), juce::Justification::topLeft);
        }
    }

    // click = a drop of ink, drag = a trail of drops, shift / right-click = clear water
    void mouseDown (const juce::MouseEvent& e) override
    {
        water = e.mods.isShiftDown() || e.mods.isPopupMenu();
        lastDrop = e.position;
        drop (e.position, water ? 0.07f : 0.045f, 1.0f);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.position.getDistanceFrom (lastDrop) < 7.0f) return;
        lastDrop = e.position;
        drop (e.position, water ? 0.04f : 0.022f, 0.8f);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files)
            if (f.endsWithIgnoreCase (".png") || f.endsWithIgnoreCase (".jpg") || f.endsWithIgnoreCase (".jpeg") || f.endsWithIgnoreCase (".gif"))
                return true;
        return false;
    }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        for (auto& f : files)
            if (proc.loadImageFile (juce::File (f))) return;
    }

private:
    void drop (juce::Point<float> p, float radius, float ink)
    {
        Drop d;
        d.x = juce::jlimit (0.0f, 1.0f, p.x / (float) juce::jmax (1, getWidth()));
        d.y = juce::jlimit (0.0f, 1.0f, p.y / (float) juce::jmax (1, getHeight()));
        d.radius = radius;
        d.ink = water ? 0.0f : ink;
        proc.sim.addDropFromGui (d);
    }

    // The simulation grid is coarse; the picture is not. Ink is resampled to the full sheet and
    // shaped like real ink: a dense body with a darker rim, feathered into the paper fibres.
    void render()
    {
        const int W = getWidth(), H = getHeight();
        if (W <= 0 || H <= 0 || frame.w <= 1 || frame.h <= 1) return;
        if (inkImg.getWidth() != W || inkImg.getHeight() != H)
            inkImg = juce::Image (juce::Image::ARGB, W, H, true);
        if ((int) tex.size() != W * H) makeTexture (W, H);

        // bilinear lookup tables
        std::vector<int> x0 ((size_t) W), y0 ((size_t) H);
        std::vector<float> fx ((size_t) W), fy ((size_t) H);
        for (int x = 0; x < W; ++x)
        {
            const float g = juce::jlimit (0.0f, (float) frame.w - 1.001f, ((float) x + 0.5f) * (float) frame.w / (float) W - 0.5f);
            x0[(size_t) x] = (int) g; fx[(size_t) x] = g - (float) (int) g;
        }
        for (int y = 0; y < H; ++y)
        {
            const float g = juce::jlimit (0.0f, (float) frame.h - 1.001f, ((float) y + 0.5f) * (float) frame.h / (float) H - 0.5f);
            y0[(size_t) y] = (int) g; fy[(size_t) y] = g - (float) (int) g;
        }
        auto lerp2 = [&] (const std::vector<juce::uint8>& f, int x, int y)
        {
            const int gx = x0[(size_t) x], gy = y0[(size_t) y];
            const auto* r0 = f.data() + gy * frame.w + gx;
            const auto* r1 = r0 + frame.w;
            const float tx = fx[(size_t) x], ty = fy[(size_t) y];
            const float a = (float) r0[0] + ((float) r0[1] - (float) r0[0]) * tx;
            const float b = (float) r1[0] + ((float) r1[1] - (float) r1[0]) * tx;
            return (a + (b - a) * ty) * (1.0f / 255.0f);
        };
        auto sstep = [] (float a, float b, float x) { const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); };

        const float inkR = 0.09f, inkG = 0.083f, inkB = 0.06f;        // deep sumi black
        const float dilR = 0.33f, dilG = 0.31f, dilB = 0.27f;         // dilute, warm grey
        const float wetR = 0.36f, wetG = 0.38f, wetB = 0.33f;         // wet paper, cooler
        const float gR = col::green.getFloatRed(), gG = col::green.getFloatGreen(), gB = col::green.getFloatBlue();

        juce::Image::BitmapData bd (inkImg, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
        {
            auto* line = bd.getLinePointer (y);
            for (int x = 0; x < W; ++x)
            {
                const float n = tex[(size_t) (y * W + x)];
                const float v = lerp2 (frame.ink, x, y);
                const float m = lerp2 (frame.motion, x, y);
                const float wt = lerp2 (frame.wet, x, y);
                // fibres pull the edge in and out
                const float t = juce::jlimit (0.0f, 1.0f, v + n * 0.12f * sstep (0.03f, 0.3f, v) * (1.0f - sstep (0.55f, 0.9f, v)));
                const float presence = sstep (0.06f, 0.3f, t);
                const float rim = sstep (0.18f, 0.3f, t) * (1.0f - sstep (0.3f, 0.5f, t));   // pigment piles up at the edge
                float a = juce::jlimit (0.0f, 1.0f, presence * (0.3f + 0.7f * std::sqrt (t)) + rim * 0.15f);
                const float dense = juce::jlimit (0.0f, 1.0f, std::pow (t, 0.8f) + rim * 0.35f);
                float r = dilR + (inkR - dilR) * dense, g = dilG + (inkG - dilG) * dense, b = dilB + (inkB - dilB) * dense;
                const float body = sstep (0.6f, 0.9f, t);
                // fresh, moving ink: a faint lichen sheen along the front
                const float sheen = juce::jmin (0.16f, m * 0.5f) * sstep (0.08f, 0.22f, t) * (1.0f - sstep (0.3f, 0.5f, t));
                r += (gR - r) * sheen; g += (gG - g) * sheen; b += (gB - b) * sheen;
                a = juce::jmax (a, sheen * 0.5f);
                // wet paper under it all
                const float wa = juce::jlimit (0.0f, 0.2f, wt * wt * 0.2f) * (1.0f - a);
                const float outA = a + wa;
                if (outA > 1.0e-4f)
                {
                    r = (r * a + wetR * wa) / outA; g = (g * a + wetG * wa) / outA; b = (b * a + wetB * wa) / outA;
                }
                auto* px = reinterpret_cast<juce::PixelARGB*> (line + x * bd.pixelStride);
                px->setARGB ((juce::uint8) (outA * 255.0f), (juce::uint8) (r * outA * 255.0f), (juce::uint8) (g * outA * 255.0f),
                             (juce::uint8) (b * outA * 255.0f));
            }
        }
    }

    void makeTexture (int W, int H)
    {
        tex.assign ((size_t) (W * H), 0.0f);
        juce::Random r (31);
        // fibre noise: a few octaves of blurred random values, stretched a little horizontally like a laid paper
        std::vector<float> a ((size_t) (W * H));
        for (auto& v : a) v = r.nextFloat() * 2.0f - 1.0f;
        for (int pass = 0; pass < 2; ++pass)
            for (int y = 0; y < H; ++y)
                for (int x = 1; x < W - 1; ++x)
                    a[(size_t) (y * W + x)] = (a[(size_t) (y * W + x - 1)] + a[(size_t) (y * W + x)] * 2.0f + a[(size_t) (y * W + x + 1)]) * 0.25f;
        std::vector<float> b ((size_t) (W * H));
        for (auto& v : b) v = r.nextFloat() * 2.0f - 1.0f;
        for (int pass = 0; pass < 6; ++pass)
        {
            for (int y = 0; y < H; ++y)
                for (int x = 1; x < W - 1; ++x)
                    b[(size_t) (y * W + x)] = (b[(size_t) (y * W + x - 1)] + b[(size_t) (y * W + x)] + b[(size_t) (y * W + x + 1)]) / 3.0f;
            for (int y = 1; y < H - 1; ++y)
                for (int x = 0; x < W; ++x)
                    b[(size_t) (y * W + x)] = (b[(size_t) ((y - 1) * W + x)] + b[(size_t) (y * W + x)] + b[(size_t) ((y + 1) * W + x)]) / 3.0f;
        }
        for (size_t i = 0; i < tex.size(); ++i) tex[i] = juce::jlimit (-1.0f, 1.0f, a[i] * 1.6f + b[i] * 6.0f);
    }

    static juce::Image makeFibres (int w, int h)
    {
        juce::Image img (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), true);
        juce::Graphics g (img);
        juce::Random r (77);
        for (int i = 0; i < (w * h) / 900; ++i)
        {
            juce::Path p;
            float x = r.nextFloat() * w, y = r.nextFloat() * h, a = r.nextFloat() * 6.283f;
            p.startNewSubPath (x, y);
            for (int k = 0; k < 3; ++k) { a += (r.nextFloat() - 0.5f) * 1.3f; x += std::cos (a) * 6; y += std::sin (a) * 6; p.lineTo (x, y); }
            g.setColour ((r.nextBool() ? juce::Colours::white : juce::Colour (0xff8f8676)).withAlpha (0.10f + 0.08f * r.nextFloat()));
            g.strokePath (p, juce::PathStrokeType (0.6f));
        }
        // speckled grain so the enlarged simulation does not look smooth like plastic
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < h; y += 1)
            for (int x = (y % 2); x < w; x += 2)
            {
                const float n = r.nextFloat();
                if (n < 0.08f) bd.setPixelColour (x, y, juce::Colours::white.withAlpha (0.10f));
                else if (n > 0.94f) bd.setPixelColour (x, y, juce::Colour (0xff3b372d).withAlpha (0.07f));
            }
        return img;
    }

    Processor& proc;
    Simulation::Frame frame;
    juce::uint32 serial = 0;
    juce::Image paper, fibres, inkImg;
    std::vector<float> tex;
    juce::Point<float> lastDrop;
    bool water = false;
};

// 24 small brush ticks beside the sheet: what each band is sounding right now
class BandMeter : public juce::Component
{
public:
    explicit BandMeter (Processor& p) : proc (p) {}
    void tick() { repaint(); }
    void paint (juce::Graphics& g) override
    {
        const int n = Engine::numBands;
        const float bh = (float) getHeight() / (float) n;
        for (int b = 0; b < n; ++b)
        {
            const float lv = juce::jlimit (0.0f, 1.0f, proc.engine.bandLevel (b) * 2.2f) * proc.engine.level();
            const float y = (float) getHeight() - ((float) b + 0.5f) * bh;
            g.setColour (col::inkFaint.withAlpha (0.35f));
            g.fillRect (0.0f, y - 0.5f, 4.0f, 1.0f);
            if (lv > 0.01f)
            {
                g.setColour (col::green.interpolatedWith (col::lichen, lv).withAlpha (0.5f + 0.5f * lv));
                g.fillRoundedRectangle (0.0f, y - bh * 0.28f, 3.0f + lv * ((float) getWidth() - 3.0f), bh * 0.56f, 1.5f);
            }
        }
    }
private:
    Processor& proc;
};
}
