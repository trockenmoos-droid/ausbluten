#include "Simulation.h"
#include "Sheets.h"
#include "Params.h"
#include <cmath>

namespace ab
{
namespace
{
// Gray-Scott feed/kill along the "Form" control: drops -> corals -> fibres -> labyrinth -> waves
struct FK { float f, k; };
constexpr FK formPath[] = { { 0.0367f, 0.0649f },   // Tropfen: spots that divide
                            { 0.0545f, 0.0620f },   // Korallen: branching coral
                            { 0.0580f, 0.0650f },   // Fasern: worms, fibres
                            { 0.0290f, 0.0570f },   // Labyrinth
                            { 0.0260f, 0.0510f } }; // Wellen: travelling, never settling fronts

FK feedKill (float form)
{
    const float x = juce::jlimit (0.0f, 1.0f, form) * 4.0f;
    const int i = juce::jmin (3, (int) x);
    const float t = x - (float) i;
    return { formPath[i].f + (formPath[i + 1].f - formPath[i].f) * t, formPath[i].k + (formPath[i + 1].k - formPath[i].k) * t };
}

constexpr float inkScale = 2.8f;
constexpr float ghost = 0.55f;     // old, soaked-in ink shows as a lighter stain

inline float hashf (int x, int y, int seed) noexcept
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float) (h & 0xffffff) / (float) 0xffffff;
}
inline float vnoise (float x, float y, int seed) noexcept
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    float fx = x - (float) xi, fy = y - (float) yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    const float a = hashf (xi, yi, seed), b = hashf (xi + 1, yi, seed), c = hashf (xi, yi + 1, seed), d = hashf (xi + 1, yi + 1, seed);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}   // living ink (v, about 0..0.4) -> visible ink 0..1
}

Simulation::Simulation() : rng (0x5eed)
{
    for (auto& a : bandInk) a = 0.0f;
    for (auto& a : bandMotion) a = 0.0f;
    for (auto& a : bandPan) a = 0.0f;
    const auto g = gridForResolution (1);
    allocate (g.w, g.h);
}

//==============================================================================
void Simulation::setSourceImage (const juce::Image& img, bool resetToDrawing)
{
    {
        const juce::ScopedLock sl (sourceLock);
        sourceImage = img.isValid() ? img.createCopy() : juce::Image();
    }
    sourceDirty = true;
    if (resetToDrawing) resetRequested = true;
}

void Simulation::addDropFromAudio (const Drop& d) noexcept
{
    const auto scope = audioFifo.write (1);
    if (scope.blockSize1 > 0) audioDrops[(size_t) scope.startIndex1] = d;
}

void Simulation::addDropFromGui (const Drop& d) noexcept
{
    const auto scope = guiFifo.write (1);
    if (scope.blockSize1 > 0) guiDrops[(size_t) scope.startIndex1] = d;
}

void Simulation::setControls (const SimControls& c) noexcept
{
    cWet = c.wet; cAbsorb = c.absorb; cPigment = c.pigment; cForm = c.form; cSpeed = c.speed;
    cFreeze = c.freeze; cRes = c.resolution;
}

//==============================================================================
void Simulation::allocate (int nw, int nh)
{
    w = nw; h = nh; pw = w + 2;
    const size_t n = (size_t) (w + 2) * (h + 2);
    for (auto* f : { &u, &v, &u2, &v2, &wet, &dry, &src, &grain, &puddle, &prevInk, &shown })
        f->assign (n, 0.0f);
    std::fill (u.begin(), u.end(), 1.0f);
    // paper grain: uneven sizing makes some spots soak more than others
    juce::Random r (17 + w);
    std::vector<float> tmp (n);
    for (auto& g : grain) g = r.nextFloat();
    for (int pass = 0; pass < 4; ++pass)
    {
        for (int y = 1; y <= h; ++y)
            for (int x = 1; x <= w; ++x)
            {
                const int i = y * pw + x;
                float s = 0; int c = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 1 || yy < 1 || xx > w || yy > h) continue;
                        s += grain[(size_t) (yy * pw + xx)]; ++c;
                    }
                tmp[(size_t) i] = s / (float) c;
            }
        std::swap (grain, tmp);
    }
    float lo = 1, hi = 0;
    for (int y = 1; y <= h; ++y) for (int x = 1; x <= w; ++x) { const float g = grain[(size_t) (y * pw + x)]; lo = juce::jmin (lo, g); hi = juce::jmax (hi, g); }
    for (auto& g : grain) g = 0.7f + 0.6f * juce::jlimit (0.0f, 1.0f, (g - lo) / juce::jmax (1.0e-4f, hi - lo));
    updatePuddles();
}

void Simulation::resample (int nw, int nh)
{
    const int ow = w, oh = h, opw = pw;
    auto ou = u, ov = v, owet = wet, odry = dry;
    allocate (nw, nh);
    auto sample = [&] (const std::vector<float>& f, float fx, float fy)
    {
        fx = juce::jlimit (0.0f, (float) ow - 1.001f, fx); fy = juce::jlimit (0.0f, (float) oh - 1.001f, fy);
        const int x0 = (int) fx, y0 = (int) fy;
        const float tx = fx - (float) x0, ty = fy - (float) y0;
        auto at = [&] (int x, int y) { return f[(size_t) ((y + 1) * opw + x + 1)]; };
        return (at (x0, y0) * (1 - tx) + at (x0 + 1, y0) * tx) * (1 - ty) + (at (x0, y0 + 1) * (1 - tx) + at (x0 + 1, y0 + 1) * tx) * ty;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float fx = ((float) x + 0.5f) * (float) ow / (float) w - 0.5f, fy = ((float) y + 0.5f) * (float) oh / (float) h - 0.5f;
            const auto i = (size_t) ((y + 1) * pw + x + 1);
            u[i] = sample (ou, fx, fy); v[i] = sample (ov, fx, fy);
            wet[i] = sample (owet, fx, fy); dry[i] = sample (odry, fx, fy);
        }
    sourceDirty = true;
}

// where the paper holds water: large, slowly wandering puddles (so the ink never runs the same way twice)
void Simulation::updatePuddles()
{
    const float t = (float) puddleTime;
    const float sc = 3.2f / (float) w;
    for (int y = 1; y <= h; ++y)
        for (int x = 1; x <= w; ++x)
        {
            const float fx = (float) x * sc, fy = (float) y * sc;
            float n = 0.6f * vnoise (fx + t * 0.011f, fy - t * 0.007f, 3) + 0.4f * vnoise (fx * 2.1f - t * 0.017f, fy * 2.1f + t * 0.013f, 9);
            n = juce::jlimit (0.0f, 1.0f, (n - 0.5f) * 2.2f + 0.5f);
            puddle[(size_t) (y * pw + x)] = 0.15f + 1.1f * n * n * (3.0f - 2.0f * n);
        }
}

void Simulation::rebuildSource()
{
    juce::Image img;
    {
        const juce::ScopedLock sl (sourceLock);
        img = sourceImage;
    }
    const auto m = inkMap (img, w, h);
    std::fill (src.begin(), src.end(), 0.0f);
    if (! m.empty())
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                src[(size_t) ((y + 1) * pw + x + 1)] = m[(size_t) (y * w + x)];
    sourceDirty = false;
}

void Simulation::resetFields()
{
    const float base = cWet.load();
    for (int y = 1; y <= h; ++y)
        for (int x = 1; x <= w; ++x)
        {
            const auto i = (size_t) (y * pw + x);
            const float s = src[i];
            u[i] = 1.0f - 0.5f * s;
            v[i] = s > 0.1f ? juce::jmin (0.36f, 0.36f * s * (0.85f + 0.3f * rng.nextFloat())) : 0.0f;
            wet[i] = juce::jlimit (0.0f, 1.0f, base * grain[i] * puddle[i] + 0.35f * s);
            dry[i] = s;
            shown[i] = prevInk[i] = juce::jmax (ghost * dry[i], juce::jlimit (0.0f, 1.0f, v[i] * inkScale));
        }
    motionPeak = 1.0e-3f;
    motionSm.fill (0.0f);
    resetRequested = false;
}

void Simulation::applyDrop (const Drop& d)
{
    const float cx = d.x * (float) w, cy = d.y * (float) h;
    const float R = juce::jmax (1.2f, d.radius * (float) w);
    const float reach = R * 1.8f;
    for (int y = juce::jmax (0, (int) (cy - reach)); y <= juce::jmin (h - 1, (int) (cy + reach)); ++y)
        for (int x = juce::jmax (0, (int) (cx - reach)); x <= juce::jmin (w - 1, (int) (cx + reach)); ++x)
        {
            const auto i = (size_t) ((y + 1) * pw + x + 1);
            const float dist = std::hypot ((float) x + 0.5f - cx, (float) y + 0.5f - cy);
            // a slightly ragged rim, like a real drop on fibrous paper
            const float rag = 1.0f + 0.25f * (grain[i] - 1.0f) * 2.0f;
            const float f = std::exp (-2.2f * juce::square (dist / (R * rag)));
            const float fw = std::exp (-1.2f * juce::square (dist / (R * 1.5f)));
            wet[i] = juce::jmax (wet[i], fw);
            if (d.ink > 0.0f)
            {
                u[i] += (0.5f - u[i]) * f * d.ink;
                v[i] += (0.22f + 0.18f * d.ink - v[i]) * f * d.ink;
                dry[i] = juce::jmax (dry[i], f * d.ink * 0.9f);
            }
            else
            {
                // clear water lifts the stain and thins the living ink
                dry[i] *= 1.0f - 0.45f * fw;
                v[i] *= 1.0f - 0.25f * fw;
            }
        }
}

//==============================================================================
void Simulation::iterate (float F, float k, float diff, float seep)
{
    // paper edges: copy the border (no flow across the edge)
    for (int x = 1; x <= w; ++x)
    {
        u[(size_t) x] = u[(size_t) (pw + x)]; v[(size_t) x] = v[(size_t) (pw + x)];
        u[(size_t) ((h + 1) * pw + x)] = u[(size_t) (h * pw + x)]; v[(size_t) ((h + 1) * pw + x)] = v[(size_t) (h * pw + x)];
    }
    for (int y = 0; y <= h + 1; ++y)
    {
        const size_t r = (size_t) (y * pw);
        u[r] = u[r + 1]; v[r] = v[r + 1];
        u[r + (size_t) w + 1] = u[r + (size_t) w]; v[r + (size_t) w + 1] = v[r + (size_t) w];
    }
    const float* U = u.data();
    const float* V = v.data();
    float* U2 = u2.data();
    float* V2 = v2.data();
    const float* M = wet.data();
    const float* S = src.data();
    const int P = pw;
    const float Dv = diff * 0.5f, FK = F + k;
    for (int y = 1; y <= h; ++y)
    {
        int i = y * P + 1;
        for (int x = 1; x <= w; ++x, ++i)
        {
            const float uc = U[i], vc = V[i];
            const float lu = 0.2f * (U[i - 1] + U[i + 1] + U[i - P] + U[i + P])
                           + 0.05f * (U[i - P - 1] + U[i - P + 1] + U[i + P - 1] + U[i + P + 1]) - uc;
            const float lv = 0.2f * (V[i - 1] + V[i + 1] + V[i - P] + V[i + P])
                           + 0.05f * (V[i - P - 1] + V[i - P + 1] + V[i + P - 1] + V[i + P + 1]) - vc;
            const float rate = 0.015f + 0.985f * M[i] * M[i];   // dry paper: (almost) nothing moves
            const float uvv = uc * vc * vc;
            const float du = diff * lu - uvv + F * (1.0f - uc);
            const float dv = Dv * lv + uvv - FK * vc + seep * S[i] * (1.0f - vc);
            U2[i] = juce::jlimit (0.0f, 1.0f, uc + rate * du);
            V2[i] = juce::jlimit (0.0f, 1.0f, vc + rate * dv);
        }
    }
    std::swap (u, u2);
    std::swap (v, v2);
}

void Simulation::relaxPaper (double seconds, float wetBase, float absorb, float pigment)
{
    const float s = (float) seconds;
    // the paper dries back to its overall wetness; absorbent paper drinks the water faster
    const float aWet = 1.0f - std::exp (-(0.04f + 0.7f * absorb) * s);
    // the living ink soaks in and stays as a stain; stains fade only slowly (less on absorbent paper)
    const float upBase = (0.06f + 1.4f * absorb) * s;
    const float aDown = 1.0f - std::exp (-(0.004f + 0.07f * (1.0f - absorb)) * s);
    juce::ignoreUnused (pigment);
    for (int y = 1; y <= h; ++y)
        for (int x = 1; x <= w; ++x)
        {
            const auto i = (size_t) (y * pw + x);
            const float target = juce::jlimit (0.0f, 1.0f, wetBase * 1.15f * grain[i] * puddle[i]);
            // a little water creeps sideways
            const float nb = 0.25f * (wet[i - 1] + wet[i + 1] + wet[i - (size_t) pw] + wet[i + (size_t) pw]);
            float m = wet[i] + (nb - wet[i]) * juce::jmin (1.0f, 2.0f * s);
            m += (target - m) * aWet;
            wet[i] = juce::jlimit (0.0f, 1.0f, m);
            const float live = juce::jlimit (0.0f, 1.0f, v[i] * inkScale);
            const float aUp = 1.0f - std::exp (-upBase * (1.0f - 0.7f * m));
            dry[i] += (live - dry[i]) * (live > dry[i] ? aUp : aDown);
        }
}

void Simulation::publish (double seconds, float pigment)
{
    const float contrast = 0.8f + 0.45f * pigment;
    std::array<float, numBands> ink {}, mot {}, cx {};
    std::array<int, numBands> cnt {};
    for (int y = 1; y <= h; ++y)
    {
        // band 0 is the bottom of the sheet (low notes), like a score
        const int band = juce::jlimit (0, numBands - 1, (h - y) * numBands / h);
        for (int x = 1; x <= w; ++x)
        {
            const auto i = (size_t) (y * pw + x);
            const float live = juce::jlimit (0.0f, 1.0f, v[i] * inkScale);
            // ink on very wet paper is diluted: lighter, a wash rather than a stroke
            const float m = wet[i];
            const float s = juce::jlimit (0.0f, 1.0f, juce::jmax (dry[i] * ghost, live * (1.0f - 0.5f * m * m)) * contrast);
            const float d = std::abs (s - prevInk[i]);
            prevInk[i] = s;
            shown[i] = s;
            ink[(size_t) band] += s;
            mot[(size_t) band] += d;
            cx[(size_t) band] += s * ((float) x - 0.5f) / (float) w;
            ++cnt[(size_t) band];
        }
    }
    // movement as a rate, smoothed over a fifth of a second: independent of how often the sheet is ticked
    const float aSm = seconds > 0 ? 1.0f - (float) std::exp (-seconds / 0.2) : 0.0f;
    float tot = 0, totM = 0, peak = 0;
    for (int b = 0; b < numBands; ++b)
    {
        const float n = (float) juce::jmax (1, cnt[(size_t) b]);
        const float rate = seconds > 1.0e-5 ? mot[(size_t) b] / n / (float) seconds : 0.0f;
        motionSm[(size_t) b] += (rate - motionSm[(size_t) b]) * aSm;
        if (seconds <= 0) motionSm[(size_t) b] *= 0.9f;
        peak = juce::jmax (peak, motionSm[(size_t) b]);
    }
    // normalised against its recent peak, so it reads the same at any tempo,
    // but a nearly still sheet stays nearly silent
    motionPeak = juce::jmax (0.004f, juce::jmax (peak, motionPeak * (float) std::exp (-0.1 * seconds)));
    for (int b = 0; b < numBands; ++b)
    {
        const float n = (float) juce::jmax (1, cnt[(size_t) b]);
        const float in = ink[(size_t) b] / n;
        bandInk[(size_t) b].store (in, std::memory_order_relaxed);
        const float m = juce::jlimit (0.0f, 1.0f, motionSm[(size_t) b] / motionPeak);
        bandMotion[(size_t) b].store (m, std::memory_order_relaxed);
        bandPan[(size_t) b].store (in > 1.0e-4f ? juce::jlimit (-1.0f, 1.0f, (cx[(size_t) b] / ink[(size_t) b]) * 2.0f - 1.0f) : 0.0f,
                                   std::memory_order_relaxed);
        tot += in; totM += m;
    }
    totalInk = tot / numBands;
    totalMotion = totM / numBands;

    // frame for the editor
    const juce::SpinLock::ScopedLockType sl (frameLock);
    frame.w = w; frame.h = h;
    frame.ink.resize ((size_t) (w * h)); frame.wet.resize ((size_t) (w * h)); frame.motion.resize ((size_t) (w * h));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto i = (size_t) ((y + 1) * pw + x + 1);
            const auto o = (size_t) (y * w + x);
            frame.ink[o] = (juce::uint8) juce::jlimit (0, 255, (int) (shown[i] * 255.0f));
            frame.wet[o] = (juce::uint8) juce::jlimit (0, 255, (int) (wet[i] * 255.0f));
            const float live = juce::jlimit (0.0f, 1.0f, v[i] * inkScale);
            frame.motion[o] = (juce::uint8) juce::jlimit (0, 255, (int) (std::abs (live - dry[i]) * 255.0f));
        }
    ++frame.serial;
}

bool Simulation::copyFrame (Frame& dest, juce::uint32 lastSerial) const
{
    const juce::SpinLock::ScopedLockType sl (frameLock);
    if (frame.serial == lastSerial || frame.w == 0) return false;
    dest = frame;
    return true;
}

//==============================================================================
void Simulation::tick (double seconds)
{
    const juce::ScopedLock sl (fieldLock);
    seconds = juce::jlimit (0.0, 0.25, seconds);

    const auto g = gridForResolution (cRes.load());
    if (g.w != w || g.h != h) resample (g.w, g.h);
    if (sourceDirty) rebuildSource();
    if (resetRequested) resetFields();

    {
        const auto scope = audioFifo.read (audioFifo.getNumReady());
        for (int k = 0; k < scope.blockSize1; ++k) applyDrop (audioDrops[(size_t) (scope.startIndex1 + k)]);
        for (int k = 0; k < scope.blockSize2; ++k) applyDrop (audioDrops[(size_t) (scope.startIndex2 + k)]);
    }
    {
        const auto scope = guiFifo.read (guiFifo.getNumReady());
        for (int k = 0; k < scope.blockSize1; ++k) applyDrop (guiDrops[(size_t) (scope.startIndex1 + k)]);
        for (int k = 0; k < scope.blockSize2; ++k) applyDrop (guiDrops[(size_t) (scope.startIndex2 + k)]);
    }

    const float wetP = cWet.load(), absorb = cAbsorb.load(), pigment = cPigment.load();
    if (! cFreeze.load())
    {
        puddleTime += seconds;
        puddleTimer += seconds;
        if (puddleTimer > 0.5) { puddleTimer = 0.0; updatePuddles(); }
        relaxPaper (seconds, wetP, absorb, pigment);

        auto fk = feedKill (cForm.load());
        fk.f *= 0.93f + 0.12f * pigment;
        const float diff = (0.3f + 0.7f * wetP) * (1.0f - 0.45f * absorb);
        const float seep = 0.0002f + 0.006f * pigment * pigment;

        const double mult = 0.05 * std::pow (80.0, (double) cSpeed.load());
        pendingIterations += seconds * 120.0 * mult;
        // never take more than about 40 % of one core
        const double budget = juce::jmax (1.0, (seconds > 0 ? seconds : 0.016) * 0.4 / (iterCost * (double) (w * h)));
        int n = (int) juce::jmin (pendingIterations, budget, 96.0);
        pendingIterations = juce::jmin (pendingIterations - n, 2.0);
        if (n > 0)
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int it = 0; it < n; ++it) iterate (fk.f, fk.k, diff, seep);
            const double el = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
            iterCost = juce::jlimit (1.0e-9, 1.0e-5, iterCost * 0.9 + 0.1 * el / ((double) n * w * h));
        }
        iterationsPerSecond = seconds > 0 ? n / seconds : 0.0;

        // new ink keeps arriving: the more pigment, the more often a drop falls by itself
        const double rate = (double) (pigment * pigment) * 0.45 * std::sqrt (mult);
        if (rng.nextDouble() < rate * seconds)
        {
            Drop d;
            d.x = 0.08f + 0.84f * rng.nextFloat(); d.y = 0.06f + 0.88f * rng.nextFloat();
            d.radius = 0.012f + 0.03f * rng.nextFloat(); d.ink = 0.5f + 0.5f * rng.nextFloat();
            applyDrop (d);
        }
    }
    publish (cFreeze.load() ? 0.0 : seconds, pigment);
}

//==============================================================================
juce::MemoryBlock Simulation::saveSnapshot() const
{
    const juce::ScopedLock sl (fieldLock);
    juce::MemoryBlock raw;
    {
        juce::MemoryOutputStream mo (raw, false);
        mo.writeInt (0x41425331);   // "ABS1"
        mo.writeInt (w); mo.writeInt (h);
        for (int y = 1; y <= h; ++y)
            for (int x = 1; x <= w; ++x)
            {
                const auto i = (size_t) (y * pw + x);
                mo.writeShort ((short) juce::jlimit (0, 65535, (int) (u[i] * 65535.0f)) );
                mo.writeShort ((short) juce::jlimit (0, 65535, (int) (v[i] * 65535.0f)) );
                mo.writeByte ((char) juce::jlimit (0, 255, (int) (wet[i] * 255.0f)));
                mo.writeByte ((char) juce::jlimit (0, 255, (int) (dry[i] * 255.0f)));
            }
    }
    juce::MemoryBlock packed;
    {
        juce::MemoryOutputStream mo (packed, false);
        juce::GZIPCompressorOutputStream gz (mo, 6);
        gz.write (raw.getData(), raw.getSize());
        gz.flush();
    }
    return packed;
}

bool Simulation::loadSnapshot (const juce::MemoryBlock& data)
{
    juce::MemoryInputStream mi (data, false);
    juce::GZIPDecompressorInputStream gz (mi);
    juce::MemoryBlock raw;
    gz.readIntoMemoryBlock (raw);
    juce::MemoryInputStream in (raw, false);
    if (raw.getSize() < 12 || in.readInt() != 0x41425331) return false;
    const int sw = in.readInt(), sh = in.readInt();
    if (sw < 8 || sh < 8 || sw > 1024 || sh > 1024 || raw.getSize() < (size_t) (12 + sw * sh * 6)) return false;

    const juce::ScopedLock sl (fieldLock);
    allocate (sw, sh);
    for (int y = 1; y <= h; ++y)
        for (int x = 1; x <= w; ++x)
        {
            const auto i = (size_t) (y * pw + x);
            u[i] = (float) (juce::uint16) in.readShort() / 65535.0f;
            v[i] = (float) (juce::uint16) in.readShort() / 65535.0f;
            wet[i] = (float) (juce::uint8) in.readByte() / 255.0f;
            dry[i] = (float) (juce::uint8) in.readByte() / 255.0f;
            prevInk[i] = shown[i] = juce::jmax (dry[i] * ghost, juce::jlimit (0.0f, 1.0f, v[i] * inkScale));
        }
    resetRequested = false;
    sourceDirty = true;
    return true;
}

//==============================================================================
void SimulationThread::run()
{
    auto last = juce::Time::getMillisecondCounterHiRes();
    while (! threadShouldExit())
    {
        wait (15);
        const auto now = juce::Time::getMillisecondCounterHiRes();
        const double dt = (now - last) * 0.001;
        last = now;
        sim.tick (dt);
    }
}
}
