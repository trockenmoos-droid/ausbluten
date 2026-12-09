// AUSBLUTEN — sheets: the drawings the ink starts from
#include "Sheets.h"
#include "BinaryData.h"
#include <cmath>

namespace ab
{
//==============================================================================
// small noise toolkit (deterministic)
namespace
{
inline float hash2 (int x, int y, int seed) noexcept
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float) (h & 0xffffff) / (float) 0xffffff;
}

inline float smooth (float t) noexcept { return t * t * (3.0f - 2.0f * t); }

float valueNoise (float x, float y, int seed) noexcept
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = smooth (x - (float) xi), fy = smooth (y - (float) yi);
    const float a = hash2 (xi, yi, seed), b = hash2 (xi + 1, yi, seed);
    const float c = hash2 (xi, yi + 1, seed), d = hash2 (xi + 1, yi + 1, seed);
    return juce::jmap (fy, juce::jmap (fx, a, b), juce::jmap (fx, c, d));
}

float fbm (float x, float y, int seed, int oct = 4) noexcept
{
    float s = 0, a = 0.5f, n = 0;
    for (int o = 0; o < oct; ++o) { s += a * valueNoise (x, y, seed + o * 31); n += a; x *= 2.03f; y *= 2.03f; a *= 0.5f; }
    return s / n;
}

inline float smoothstep (float a, float b, float x) noexcept
{
    const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

//==============================================================================
// An ink canvas: density 0..1 per pixel, composited onto paper at the end.
struct Canvas
{
    int w, h;
    std::vector<float> d;
    juce::Random rng;

    Canvas (int ww, int hh, int seed) : w (ww), h (hh), d ((size_t) ww * hh, 0.0f), rng (seed) {}

    void add (int x, int y, float a) noexcept
    {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0.0f) return;
        auto& v = d[(size_t) y * w + x];
        v += juce::jmin (1.0f, a) * (1.0f - v);
    }

    // soft-edged disc
    void dot (float cx, float cy, float r, float a) noexcept
    {
        const int x0 = (int) std::floor (cx - r - 1), x1 = (int) std::ceil (cx + r + 1);
        const int y0 = (int) std::floor (cy - r - 1), y1 = (int) std::ceil (cy + r + 1);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
            {
                const float dist = std::hypot ((float) x - cx, (float) y - cy);
                const float cov = juce::jlimit (0.0f, 1.0f, r + 0.5f - dist);
                if (cov > 0) add (x, y, a * cov);
            }
    }

    // Brush along a path. width(t) and ink(t) are sampled per step.
    // dryness > 0 lets single bristles run out of ink -> broken, textured strokes.
    template <typename WidthFn>
    void brush (const juce::Path& path, WidthFn widthAt, float ink, float dryness, int bristles = 0)
    {
        const float len = path.getLength();
        if (len <= 0) return;
        const float maxW = 40.0f;
        const int nb = bristles > 0 ? bristles : 9;
        std::vector<float> load ((size_t) nb), offs ((size_t) nb), wob ((size_t) nb);
        for (int i = 0; i < nb; ++i)
        {
            load[(size_t) i] = 0.8f + 0.4f * rng.nextFloat();
            offs[(size_t) i] = nb == 1 ? 0.0f : ((float) i / (float) (nb - 1)) * 2.0f - 1.0f;
            wob[(size_t) i] = rng.nextFloat() * 100.0f;
        }
        const float step = 0.7f;
        for (float s = 0; s <= len; s += step)
        {
            const float t = s / len;
            const auto p = path.getPointAlongPath (s);
            const auto p2 = path.getPointAlongPath (juce::jmin (len, s + 1.0f));
            auto dir = p2 - p;
            const float dl = std::hypot (dir.x, dir.y);
            if (dl < 1.0e-4f) dir = { 1, 0 }; else dir /= dl;
            const juce::Point<float> nrm { -dir.y, dir.x };
            const float wdt = juce::jlimit (0.6f, maxW, widthAt (t));
            const float br = juce::jmax (0.6f, wdt / (float) nb * 0.9f + 0.35f);
            for (int i = 0; i < nb; ++i)
            {
                auto& L = load[(size_t) i];
                L -= dryness * (0.0015f + 0.004f * rng.nextFloat()) * step;
                if (L < 0.35f && rng.nextFloat() < 0.04f) L += 0.25f;   // bristle catches ink again
                const float live = smoothstep (0.15f, 0.45f, L + 0.15f * (valueNoise (s * 0.08f, wob[(size_t) i], 3) - 0.5f));
                if (live <= 0.01f) continue;
                const float off = offs[(size_t) i] * (wdt * 0.5f - br * 0.5f) + (valueNoise (s * 0.05f, wob[(size_t) i], 9) - 0.5f) * 0.8f;
                dot (p.x + nrm.x * off, p.y + nrm.y * off, br, ink * live * 0.55f);
            }
        }
    }

    // fine pen line with slight pressure variation
    void pen (const juce::Path& path, float width, float ink)
    {
        const float len = path.getLength();
        const int seed = rng.nextInt (10000);
        for (float s = 0; s <= len; s += 0.5f)
        {
            const auto p = path.getPointAlongPath (s);
            const float pr = 0.75f + 0.5f * valueNoise (s * 0.03f, 0.5f, seed);
            const float taper = smoothstep (0.0f, 6.0f, s) * smoothstep (0.0f, 6.0f, len - s);
            dot (p.x, p.y, juce::jmax (0.45f, width * 0.5f * pr * (0.5f + 0.5f * taper)), ink * 0.6f);
        }
    }

    // watercolour wash: irregular blob with pigment granulation and darker edges
    void wash (float cx, float cy, float rx, float ry, float ink, int seed, float edge = 0.35f)
    {
        const int x0 = (int) (cx - rx * 1.4f), x1 = (int) (cx + rx * 1.4f);
        const int y0 = (int) (cy - ry * 1.4f), y1 = (int) (cy + ry * 1.4f);
        for (int y = juce::jmax (0, y0); y <= juce::jmin (h - 1, y1); ++y)
            for (int x = juce::jmax (0, x0); x <= juce::jmin (w - 1, x1); ++x)
            {
                const float dx = ((float) x - cx) / rx, dy = ((float) y - cy) / ry;
                const float r = std::sqrt (dx * dx + dy * dy);
                const float wobble = (fbm ((float) x * 0.012f, (float) y * 0.012f, seed, 4) - 0.5f) * 0.7f;
                const float inside = 1.0f - r + wobble;
                if (inside <= 0) continue;
                const float body = smoothstep (0.0f, 0.05f, inside);
                const float rim = std::exp (-inside * 14.0f) * edge;
                const float gran = 0.75f + 0.5f * hash2 (x / 2, y / 2, seed + 77);
                const float bloom = 0.8f + 0.4f * fbm ((float) x * 0.03f, (float) y * 0.03f, seed + 5, 3);
                add (x, y, ink * body * (bloom + rim) * gran);
            }
    }

    // horizontal soft band (fog, horizon)
    void band (float y, float thick, float ink, int seed, float x0 = 0, float x1 = -1)
    {
        if (x1 < 0) x1 = (float) w;
        for (int yy = juce::jmax (0, (int) (y - thick * 2)); yy < juce::jmin (h, (int) (y + thick * 2)); ++yy)
            for (int x = (int) x0; x < (int) x1; ++x)
            {
                const float off = (fbm ((float) x * 0.004f, 0.3f, seed, 3) - 0.5f) * thick * 1.6f;
                const float dist = std::abs ((float) yy - y - off) / thick;
                const float fade = smoothstep (x0, x0 + 80, (float) x) * smoothstep (x1, x1 - 80, (float) x);
                const float a = ink * std::exp (-dist * dist * 1.6f) * fade * (0.8f + 0.4f * fbm ((float) x * 0.02f, (float) yy * 0.05f, seed + 1, 3));
                add (x, yy, a);
            }
    }
};

juce::Path polyline (const std::vector<juce::Point<float>>& pts)
{
    juce::Path p;
    if (pts.empty()) return p;
    p.startNewSubPath (pts[0]);
    for (size_t i = 1; i + 1 < pts.size(); ++i)
        p.quadraticTo (pts[i], (pts[i] + pts[i + 1]) * 0.5f);
    if (pts.size() > 1) p.lineTo (pts.back());
    return p;
}

auto taper (float base, float in = 0.12f, float out = 0.2f)
{
    return [=] (float t) { return base * (0.25f + 0.75f * smoothstep (0.0f, in, t) * smoothstep (1.0f, 1.0f - out, t)); };
}

juce::Image composite (const Canvas& c, int seed)
{
    auto img = makePaper (c.w, c.h, seed, false);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
    const juce::Colour ink (0xff17150f);
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x)
        {
            const float v = juce::jlimit (0.0f, 1.0f, c.d[(size_t) y * c.w + x]);
            if (v <= 0.002f) continue;
            const auto p = bd.getPixelColour (x, y);
            // dilute ink leans warm grey, dense ink deep black
            const auto mid = ink.interpolatedWith (juce::Colour (0xff4a463c), 1.0f - v);
            bd.setPixelColour (x, y, p.interpolatedWith (mid, juce::jmin (1.0f, v * 1.08f)));
        }
    return img;
}


//==============================================================================
// The drawings generated in code (portrait, like the scans)
constexpr int SW = 600, SH = 800;

juce::Image drawTuschestudie()
{
    Canvas c (SW, SH, 21);
    // one broad, dry diagonal stroke, the spine of the sheet
    {
        juce::Path p; p.startNewSubPath (70, 700); p.cubicTo (180, 520, 330, 430, 540, 150);
        c.brush (p, taper (34.0f, 0.08f, 0.35f), 1.0f, 0.9f, 14);
    }
    // a heavy blot, half dissolved, and its satellites
    c.wash (215, 300, 70, 58, 1.0f, 5, 0.6f);
    c.wash (300, 240, 26, 20, 0.85f, 6, 0.5f);
    for (int i = 0; i < 14; ++i)
    {
        const float a = c.rng.nextFloat() * 6.283f, d = 90.0f + c.rng.nextFloat() * 110.0f;
        c.dot (215 + std::cos (a) * d, 300 + std::sin (a) * d, 2.0f + c.rng.nextFloat() * 5.0f, 0.9f);
    }
    // a pen spiral, lower right
    {
        std::vector<juce::Point<float>> pts;
        for (float t = 0; t < 22.0f; t += 0.12f)
        {
            const float r = 6.0f + t * 4.2f;
            pts.push_back ({ 420.0f + std::cos (t) * r * 1.15f, 590.0f + std::sin (t) * r * 0.8f });
        }
        c.pen (polyline (pts), 1.3f, 0.85f);
    }
    // thin ruled lines, like construction lines under an ink drawing
    for (int k = 0; k < 4; ++k)
    {
        juce::Path p; const float y = 120.0f + k * 190.0f + c.rng.nextFloat() * 40;
        p.startNewSubPath (20, y); p.lineTo (SW - 20, y + (c.rng.nextFloat() - 0.5f) * 160);
        c.pen (p, 0.9f, 0.55f);
    }
    // a pale wash over the lower left
    c.wash (150, 600, 130, 90, 0.28f, 9, 0.4f);
    return composite (c, 11);
}

juce::Image drawEnso()
{
    Canvas c (SW, SH, 33);
    juce::Path p;
    const float cx = 300, cy = 400, r = 205;
    for (float a = 0.35f; a < 6.0f; a += 0.02f)
    {
        const auto pt = juce::Point<float> (cx + std::sin (a) * r, cy - std::cos (a) * r * 1.02f);
        if (a < 0.36f) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    c.brush (p, [] (float t) { return 38.0f * (0.35f + 0.65f * smoothstep (0.0f, 0.06f, t)) * (1.0f - 0.55f * t); }, 1.0f, 1.3f, 16);
    c.dot (cx + 60, cy + 30, 9, 0.9f);
    return composite (c, 13);
}

juce::Image drawRegenfaeden()
{
    Canvas c (SW, SH, 44);
    for (int i = 0; i < 13; ++i)
    {
        const float x = 40.0f + i * 41.0f + c.rng.nextFloat() * 20.0f;
        const float y0 = c.rng.nextFloat() * 300.0f, y1 = y0 + 200.0f + c.rng.nextFloat() * 400.0f;
        juce::Path p; p.startNewSubPath (x, y0); p.quadraticTo (x + (c.rng.nextFloat() - 0.5f) * 30, (y0 + y1) * 0.5f, x + (c.rng.nextFloat() - 0.5f) * 20, y1);
        c.pen (p, 1.2f + c.rng.nextFloat() * 1.5f, 0.9f);
        c.wash (p.getCurrentPosition().x, y1 + 8, 7 + c.rng.nextFloat() * 8, 9 + c.rng.nextFloat() * 10, 0.95f, 500 + i, 0.4f);
    }
    return composite (c, 17);
}

juce::Image drawLeer()
{
    Canvas c (SW, SH, 55);
    c.wash (300, 400, 18, 16, 0.9f, 3, 0.5f);
    c.wash (180, 230, 9, 8, 0.9f, 4, 0.5f);
    c.wash (430, 610, 11, 10, 0.9f, 7, 0.5f);
    return composite (c, 19);
}

struct GenSheet { const char* id; const char* name; juce::Image (*draw)(); };
const GenSheet genSheets[] = { { "Tuschestudie", "Tuschestudie", drawTuschestudie },
                               { "Enso", "Ens\xc5\x8d", drawEnso },
                               { "Regen", "Regenf\xc3\xa4" "den", drawRegenfaeden },
                               { "Leer", "Leeres Blatt", drawLeer } };

// display names for Christoph's scans (file names stay ASCII)
juce::String scanName (const juce::String& file)
{
    auto nm = file.upToLastOccurrenceOf (".", false, false);
    if (nm.length() > 3 && juce::CharacterFunctions::isDigit (nm[0]) && juce::CharacterFunctions::isDigit (nm[1]) && nm[2] == '_')
        nm = nm.substring (3);
    static const std::pair<const char*, const char*> umlauts[] = { { "Glueck", "Gl\xc3\xbc" "ck" }, { "Molekuel", "Molek\xc3\xbcl" } };
    for (auto& [a, b] : umlauts)
        if (nm == a) return juce::String::fromUTF8 (b);
    return nm.replaceCharacter ('_', ' ');
}
} // namespace

//==============================================================================
juce::Image makePaper (int w, int h, int seed, bool forBackground)
{
    juce::Image img (juce::Image::RGB, w, h, false);
    const juce::Colour base = forBackground ? juce::Colour (0xffece5d5) : juce::Colour (0xfff0ebdf);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float mott = (fbm ((float) x * 0.006f, (float) y * 0.006f, seed, 4) - 0.5f) * 0.07f;
                const float cloud = (fbm ((float) x * 0.03f, (float) y * 0.03f, seed + 9, 3) - 0.5f) * 0.035f;
                const float grain = (hash2 (x, y, seed + 3) - 0.5f) * 0.035f;
                const float v = 1.0f + mott + cloud + grain;
                bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (base.getFloatRed() * v, base.getFloatGreen() * v,
                                                                       base.getFloatBlue() * (v - 0.004f), 1.0f));
            }
    }
    // fibres: short, curly, slightly darker or lighter than the sheet
    juce::Graphics g (img);
    juce::Random r (seed + 1);
    const int nf = (w * h) / 1400;
    for (int i = 0; i < nf; ++i)
    {
        juce::Path p;
        float x = r.nextFloat() * w, y = r.nextFloat() * h, a = r.nextFloat() * 6.283f;
        p.startNewSubPath (x, y);
        const int seg = 2 + r.nextInt (4);
        for (int k = 0; k < seg; ++k)
        {
            a += (r.nextFloat() - 0.5f) * 1.4f;
            const float l = 3 + r.nextFloat() * 9;
            x += std::cos (a) * l; y += std::sin (a) * l;
            p.lineTo (x, y);
        }
        const bool dark = r.nextFloat() < 0.6f;
        g.setColour ((dark ? juce::Colour (0xff8f8676) : juce::Colours::white).withAlpha (dark ? 0.10f + 0.1f * r.nextFloat() : 0.25f));
        g.strokePath (p, juce::PathStrokeType (0.5f + r.nextFloat() * 0.6f));
    }
    // a few inclusions (pressed plant bits), as in handmade paper
    for (int i = 0; i < nf / 60; ++i)
    {
        g.setColour (juce::Colour (0xff7c7258).withAlpha (0.12f + 0.12f * r.nextFloat()));
        const float s = 0.8f + r.nextFloat() * 1.6f;
        g.fillEllipse (r.nextFloat() * w, r.nextFloat() * h, s, s * (0.6f + r.nextFloat()));
    }
    return img;
}

//==============================================================================
std::vector<float> inkMap (const juce::Image& src, int w, int h)
{
    std::vector<float> out ((size_t) w * h, 0.0f);
    if (! src.isValid()) return out;
    // fill the grid (cover), working at 3x the grid resolution
    const int W = w * 3, H = h * 3;
    juce::Image img (juce::Image::ARGB, W, H, true);
    {
        juce::Graphics g (img);
        g.fillAll (juce::Colours::white);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (src, juce::Rectangle<float> (0, 0, (float) W, (float) H), juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
    }
    std::vector<float> lum ((size_t) W * H);
    int hist[256] = {};
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const auto c = bd.getPixelColour (x, y);
                // coloured pen (blue, green notes) counts a little darker than its luminance
                const float l = 0.2126f * c.getFloatRed() + 0.7152f * c.getFloatGreen() + 0.0722f * c.getFloatBlue();
                const float chroma = juce::jmax (c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue()) - juce::jmin (c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue());
                const float v = juce::jlimit (0.0f, 1.0f, l - chroma * 0.35f);
                lum[(size_t) y * W + x] = v;
                ++hist[juce::jlimit (0, 255, (int) (v * 255.0f))];
            }
    }
    auto percentile = [&] (double q)
    {
        const double target = q * (double) W * H;
        double acc = 0;
        for (int i = 0; i < 256; ++i) { acc += hist[i]; if (acc >= target) return (float) i / 255.0f; }
        return 1.0f;
    };
    const float paper = percentile (0.9);
    float black = percentile (0.01);
    if (paper - black < 0.3f) black = paper - 0.3f;
    const float span = juce::jmax (0.05f, paper - black);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            float s = 0;
            for (int yy = y * 3; yy < y * 3 + 3; ++yy)
                for (int xx = x * 3; xx < x * 3 + 3; ++xx)
                    s += juce::jlimit (0.0f, 1.0f, (paper - lum[(size_t) yy * W + xx]) / span);
            out[(size_t) y * w + x] = std::pow (s / 9.0f, 0.85f);
        }
    return out;
}

juce::Image makeDisplayImage (const juce::Image& img, int maxW, int maxH)
{
    if (! img.isValid()) return {};
    const double s = juce::jmin (1.0, (double) maxW / img.getWidth(), (double) maxH / img.getHeight());
    auto rgb = img.convertedToFormat (juce::Image::RGB);
    if (s >= 1.0) return rgb;
    return rgb.rescaled (juce::jmax (1, (int) (img.getWidth() * s)), juce::jmax (1, (int) (img.getHeight() * s)),
                         juce::Graphics::highResamplingQuality);
}

const std::vector<SheetInfo>& sheetLibrary()
{
    static const std::vector<SheetInfo> lib = []
    {
        std::vector<SheetInfo> v;
        for (int i = 0; i < AusblutenAssets::namedResourceListSize; ++i)
        {
            const juce::String file (AusblutenAssets::originalFilenames[i]);
            if (! (file.endsWithIgnoreCase (".jpg") || file.endsWithIgnoreCase (".jpeg") || file.endsWithIgnoreCase (".png"))) continue;
            v.push_back ({ "asset:" + file, scanName (file), true });
        }
        for (auto& s : genSheets) v.push_back ({ juce::String ("gen:") + s.id, juce::String::fromUTF8 (s.name), false });
        return v;
    }();
    return lib;
}

juce::String defaultSheetId() { return "gen:Tuschestudie"; }

juce::String sheetDisplayName (const juce::String& id)
{
    for (auto& s : sheetLibrary())
        if (s.id == id) return s.name;
    return {};
}

juce::Image renderSheet (const juce::String& id)
{
    if (id.startsWith ("gen:"))
    {
        const auto name = id.fromFirstOccurrenceOf ("gen:", false, false);
        for (auto& s : genSheets)
            if (name == s.id) return s.draw();
    }
    else if (id.startsWith ("asset:"))
    {
        const auto file = id.fromFirstOccurrenceOf ("asset:", false, false);
        for (int i = 0; i < AusblutenAssets::namedResourceListSize; ++i)
            if (file == AusblutenAssets::originalFilenames[i])
            {
                int size = 0;
                if (auto* data = AusblutenAssets::getNamedResource (AusblutenAssets::namedResourceList[i], size))
                    return juce::ImageFileFormat::loadFrom (data, (size_t) size);
            }
    }
    return {};
}
}
