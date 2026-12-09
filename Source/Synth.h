// AUSBLUTEN — the bank: one oscillator and one resonator per band of the sheet
//
// Every horizontal band of the living sheet owns a voice (band 0 = bottom = lowest pitch):
//   ink in the band      -> loudness and brightness of the sustained oscillator
//   movement in the band -> the resonator is struck: small grains of noise, like ink creeping into fibres
//   where the ink sits   -> stereo position
// MIDI sets the root (lowest held note) and gates the sound; in drone mode it sounds without MIDI.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "Params.h"
#include "Simulation.h"
#include <array>
#include <cmath>

namespace ab
{
struct EngineSettings
{
    bool drone = false, dropNote = true;
    float root = 43.0f;      // drone root (MIDI note)
    int scale = 4;
    float spread = 4.0f;     // octaves
    float glide = 0.4f;      // seconds
    float tone = 0.45f;      // 0 = only oscillators, 1 = only resonators
    float excite = 0.5f, ring = 1.2f, bright = 0.35f, drift = 0.3f;
    float att = 1.2f, rel = 4.0f;
};

class Engine
{
public:
    static constexpr int numBands = Simulation::numBands;

    Engine()
    {
        for (int i = 0; i <= tableSize; ++i)
            sine[(size_t) i] = (float) std::sin (juce::MathConstants<double>::twoPi * i / tableSize);
        juce::Random r (99);
        for (auto& b : bands)
        {
            b.phase = r.nextDouble();
            b.driftRate = 0.15f + 0.5f * r.nextFloat();
            b.breath = r.nextFloat() * 6.28f;
            b.breathRate = 0.03f + 0.09f * r.nextFloat();
            b.pan = 0.0f;
        }
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        env = 0.0f;
        for (auto& b : bands) { b.y1 = b.y2 = 0.0; b.amp = 0.0f; b.burst = 0.0f; b.logF = -1.0f; }
        normGain = 1.0f; resEnergy = 0.0f; resAgc = 1.0f;
        rng.setSeed (1234);
    }

    void allNotesOff() { held.fill (false); heldCount = 0; sustainDown = false; }

    float level() const noexcept { return env; }
    float bandLevel (int b) const noexcept { return bands[(size_t) b].meter; }
    float bandFrequency (int b) const noexcept { return bands[(size_t) b].logF > 0 ? std::exp (bands[(size_t) b].logF) : 0.0f; }

    void render (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi, Simulation& sim, const EngineSettings& s)
    {
        const int n = out.getNumSamples();
        float* L = out.getWritePointer (0);
        float* R = out.getNumChannels() > 1 ? out.getWritePointer (1) : nullptr;

        // drone root: a played note latches a new root until the knob is moved
        if (! juce::exactlyEqual (s.root, lastRootParam)) { latched = -1; lastRootParam = s.root; }

        auto it = midi.cbegin();
        int pos = 0;
        while (pos < n)
        {
            // MIDI up to this chunk
            const int chunkEnd = juce::jmin (n, pos + chunk);
            for (; it != midi.cend() && (*it).samplePosition < chunkEnd; ++it)
                handleMidi ((*it).getMessage(), sim, s);
            const int len = chunkEnd - pos;
            renderChunk (L + pos, R ? R + pos : nullptr, len, sim, s);
            pos = chunkEnd;
        }
        for (; it != midi.cend(); ++it) handleMidi ((*it).getMessage(), sim, s);
    }

private:
    static constexpr int tableSize = 4096;
    static constexpr int chunk = 32;

    struct Band
    {
        double phase = 0.0, y1 = 0.0, y2 = 0.0;
        float logF = -1.0f, amp = 0.0f, bright = 0.0f, pan = 0.0f;
        float burst = 0.0f, burstDecay = 0.99f;
        float driftVal = 0.0f, driftTarget = 0.0f, driftRate = 0.3f, driftTimer = 0.0f;
        float breath = 0.0f, breathRate = 0.05f;
        float meter = 0.0f;
    };

    inline float sinLookup (double ph) const noexcept
    {
        const double x = (ph - std::floor (ph)) * tableSize;
        const int i = (int) x;
        const float f = (float) (x - i);
        return sine[(size_t) i] + f * (sine[(size_t) i + 1] - sine[(size_t) i]);
    }

    int lowestHeld() const noexcept
    {
        for (int i = 0; i < 128; ++i) if (held[(size_t) i]) return i;
        return -1;
    }

    void handleMidi (const juce::MidiMessage& m, Simulation& sim, const EngineSettings& s)
    {
        if (m.isNoteOn())
        {
            const int note = m.getNoteNumber();
            if (! held[(size_t) note]) { held[(size_t) note] = true; ++heldCount; }
            sustained[(size_t) note] = false;
            velocity = m.getFloatVelocity();
            if (s.drone) latched = note;
            if (s.dropNote)
            {
                Drop d;
                d.x = 0.1f + 0.8f * rng.nextFloat();
                d.y = juce::jlimit (0.05f, 0.95f, 1.0f - ((float) note - 24.0f) / 72.0f);
                d.radius = 0.015f + 0.04f * velocity;
                d.ink = 0.6f + 0.4f * velocity;
                sim.addDropFromAudio (d);
            }
        }
        else if (m.isNoteOff())
        {
            const int note = m.getNoteNumber();
            if (sustainDown) sustained[(size_t) note] = true;
            else if (held[(size_t) note]) { held[(size_t) note] = false; --heldCount; }
        }
        else if (m.isSustainPedalOn()) sustainDown = true;
        else if (m.isSustainPedalOff())
        {
            sustainDown = false;
            for (int i = 0; i < 128; ++i)
                if (sustained[(size_t) i]) { sustained[(size_t) i] = false; if (held[(size_t) i]) { held[(size_t) i] = false; --heldCount; } }
        }
        else if (m.isPitchWheel()) bend = ((float) m.getPitchWheelValue() - 8192.0f) / 8192.0f * 2.0f;
        else if (m.isControllerOfType (1)) modWheel = (float) m.getControllerValue() / 127.0f;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { allNotesOff(); sustained.fill (false); }
    }

    // the bank's pitches for this chunk
    void targetNotes (const EngineSettings& s, float rootNote, std::array<float, numBands>& notes)
    {
        const float span = s.spread * 12.0f;
        if (s.scale == scaleHarmonics)
        {
            const float H = std::pow (2.0f, s.spread);
            int prev = 0, dup = 0;
            for (int b = 0; b < numBands; ++b)
            {
                const int h = juce::jmax (1, juce::roundToInt (1.0f + (float) b * (H - 1.0f) / (float) (numBands - 1)));
                dup = (h == prev) ? dup + 1 : 0; prev = h;
                notes[(size_t) b] = rootNote + 12.0f * std::log2 ((float) h) + detune (dup);
            }
            return;
        }
        int steps[12]; int ns = 0;
        if (s.scale == scaleChord)
        {
            bool pc[12] = {};
            const int r = juce::roundToInt (rootNote);
            for (int i = 0; i < 128; ++i) if (held[(size_t) i]) pc[((i - r) % 12 + 12) % 12] = true;
            for (int i = 0; i < 12; ++i) if (pc[i]) steps[ns++] = i;
            if (ns == 0) { steps[0] = 0; steps[1] = 4; steps[2] = 7; ns = 3; }
        }
        else
        {
            for (int st : scaleSteps (s.scale)) steps[ns++] = st;
        }
        float list[160]; int L = 0;
        for (int o = 0; o <= 7 && L < 150; ++o)
            for (int k = 0; k < ns && L < 150; ++k)
            {
                const float v = (float) (o * 12 + steps[k]);
                if (v <= span + 0.01f) list[L++] = v;
            }
        if (L == 0) list[L++] = 0.0f;
        int prev = -1, dup = 0;
        for (int b = 0; b < numBands; ++b)
        {
            const int idx = juce::jmin (L - 1, b * L / numBands);
            dup = (idx == prev) ? dup + 1 : 0; prev = idx;
            notes[(size_t) b] = rootNote + list[idx] + detune (dup);
        }
    }

    // bands sharing a pitch spread into a slow chorus
    static float detune (int dup) noexcept { return dup == 0 ? 0.0f : ((dup % 2) ? 1.0f : -1.0f) * 0.06f * (float) ((dup + 1) / 2); }

    void renderChunk (float* L, float* R, int len, Simulation& sim, const EngineSettings& s)
    {
        const float dt = (float) len / (float) sr;

        // gate and root
        const int low = lowestHeld();
        const bool gate = s.drone || heldCount > 0;
        if (s.drone) currentRoot = latched >= 0 ? (float) latched : s.root;
        else if (low >= 0) currentRoot = (float) low;
        const float rootNote = currentRoot + bend;

        std::array<float, numBands> notes {};
        targetNotes (s, rootNote, notes);

        const float glideK = 1.0f - std::exp (-dt / juce::jmax (0.004f, s.glide * 0.35f));
        const float ampK = 1.0f - std::exp (-dt / 0.14f);
        const float panK = 1.0f - std::exp (-dt / 0.6f);
        const float excite = juce::jlimit (0.0f, 1.0f, s.excite + modWheel * 0.5f);
        const float nyq = (float) sr * 0.45f;
        // resonator decay: r per sample from the T60 of "Nachklang"
        const double rDecay = std::exp (-6.9 / (juce::jmax (0.05, (double) s.ring) * sr));
        const float burstDecay = (float) std::exp (-1.0 / (0.0015 * sr));
        const float tone = s.tone;
        const float velGain = 0.45f + 0.55f * velocity;

        float totalSq = 0.0f;
        struct C { double inc, c1, r2; float sinw, a, b1, b2, pl, pr, bow, res; };
        std::array<C, numBands> c {};
        for (int b = 0; b < numBands; ++b)
        {
            auto& B = bands[(size_t) b];
            const float ink = sim.bandInk[(size_t) b].load (std::memory_order_relaxed);
            const float mot = sim.bandMotion[(size_t) b].load (std::memory_order_relaxed);
            const float panT = sim.bandPan[(size_t) b].load (std::memory_order_relaxed);

            // slow drift and breathing
            B.driftTimer -= dt;
            if (B.driftTimer <= 0.0f) { B.driftTarget = rng.nextFloat() * 2.0f - 1.0f; B.driftTimer = 1.0f + 4.0f * rng.nextFloat(); }
            B.driftVal += (B.driftTarget - B.driftVal) * (1.0f - std::exp (-dt * B.driftRate));
            B.breath += dt * B.breathRate * 6.2832f;
            if (B.breath > 6.2832f) B.breath -= 6.2832f;

            const float note = notes[(size_t) b] + s.drift * 0.22f * B.driftVal;
            const float targetLog = std::log (440.0f) + (note - 69.0f) * 0.05776227f;   // ln 2 / 12
            if (B.logF < 0.0f) B.logF = targetLog;
            B.logF += (targetLog - B.logF) * glideK;
            const float f = std::exp (B.logF);

            // loudness follows the ink, with a soft knee so faint washes stay quiet
            const float shaped = std::pow (juce::jlimit (0.0f, 1.0f, ink), 1.25f) * (1.0f + s.drift * 0.3f * std::sin (B.breath));
            const float audible = f < nyq ? 1.0f : 0.0f;
            B.amp += (shaped * audible - B.amp) * ampK;
            B.pan += (panT - B.pan) * panK;
            const float brT = juce::jmin (1.0f, s.bright * (0.35f + 0.65f * juce::jmin (1.0f, ink * 2.5f)) + 0.35f * s.bright * mot);   // fronts glint
            B.bright += (brT - B.bright) * ampK;
            totalSq += B.amp * B.amp;

            // growth fronts strike the resonator: a Poisson stream of tiny noise bursts
            const float lambda = (1.5f + 70.0f * excite * excite) * std::pow (mot, 1.6f);
            if (rng.nextFloat() < lambda * dt && f < nyq)
                B.burst = juce::jmin (1.0f, B.burst + (0.25f + 0.75f * rng.nextFloat()) * (0.3f + 0.7f * mot) * (0.4f + 1.2f * excite));

            const double w = juce::MathConstants<double>::twoPi * juce::jmin ((double) f, (double) nyq) / sr;
            auto& cc = c[(size_t) b];
            cc.inc = f / sr;
            cc.c1 = 2.0 * rDecay * std::cos (w);
            cc.r2 = rDecay * rDecay;
            cc.sinw = (float) std::sin (w);
            cc.a = B.amp;
            cc.b1 = 2.0f * f < nyq ? 0.5f * B.bright : 0.0f;
            cc.b2 = 3.0f * f < nyq ? 0.4f * B.bright * B.bright : 0.0f;
            const float ang = (B.pan * 0.85f + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            cc.pl = std::cos (ang); cc.pr = std::sin (ang);
            cc.bow = 0.006f * ink * (0.3f + excite);   // a faint bowing where the ink is dense
            cc.res = 0.35f * (0.4f + 0.6f * juce::jmin (1.0f, ink * 3.0f));
            B.burstDecay = burstDecay;
            B.meter = B.amp * (1.0f - tone) + juce::jmin (1.0f, (float) std::abs (B.y1) * 2.0f) * tone;
        }
        // dense sheets would get much louder than sparse ones: even this out, slowly
        const float total = std::sqrt (totalSq);
        const float normT = 0.45f / juce::jmax (0.45f, total);
        normGain += (normT - normGain) * (1.0f - std::exp (-dt / 1.5f));

        const float attK = 1.0f - std::exp (-3.0f / (juce::jmax (0.005f, s.att) * (float) sr));
        const float relK = std::exp (-6.9f / (juce::jmax (0.05f, s.rel) * (float) sr));
        const float oscMix = (1.0f - tone) * 0.42f, resMix = tone * 0.7f;

        // the resonators are kept in check by a slow automatic gain: a few drops ring freely,
        // a sheet in full motion does not turn into a wall of noise
        const float agcT = 0.11f / juce::jmax (0.11f, std::sqrt (resEnergy));
        float agc = resAgc;
        const float agcStep = (agcT - resAgc) / (float) juce::jmax (1, len);
        double chunkEnergy = 0.0;

        for (int i = 0; i < len; ++i)
        {
            env = gate ? env + (1.0f - env) * attK : env * relK;
            agc += agcStep;
            float l = 0.0f, r = 0.0f, rl = 0.0f, rr = 0.0f;
            if (env > 1.0e-5f)
            {
                for (int b = 0; b < numBands; ++b)
                {
                    auto& B = bands[(size_t) b];
                    const auto& cc = c[(size_t) b];
                    float o = 0.0f;
                    if (cc.a > 1.0e-5f)
                    {
                        o = sinLookup (B.phase);
                        if (cc.b1 > 0.0f) o += cc.b1 * sinLookup (B.phase * 2.0 + 0.13);
                        if (cc.b2 > 0.0f) o += cc.b2 * sinLookup (B.phase * 3.0 + 0.41);
                        o *= cc.a * oscMix;
                    }
                    B.phase += cc.inc;
                    if (B.phase >= 1.0) B.phase -= 1.0;

                    const float noise = rng.nextFloat() * 2.0f - 1.0f;
                    const float x = noise * (B.burst + cc.bow) * cc.sinw;
                    B.burst *= B.burstDecay;
                    const double y = cc.c1 * B.y1 - cc.r2 * B.y2 + (double) x;
                    B.y2 = B.y1; B.y1 = y;
                    const float rv = (float) y * cc.res;
                    l += o * cc.pl; r += o * cc.pr;
                    rl += rv * cc.pl; rr += rv * cc.pr;
                }
            }
            else
            {
                for (auto& B : bands) { B.y1 *= 0.5; B.y2 *= 0.5; B.burst = 0.0f; }
            }
            chunkEnergy += 0.5 * ((double) rl * rl + (double) rr * rr);
            const float g = env * normGain * velGain;
            const float rg = resMix * agc;
            L[i] += (l + rl * rg) * g;
            if (R) R[i] += (r + rr * rg) * g;
            else L[i] += (r + rr * rg) * g;
        }
        resAgc = agc;
        const float e = (float) (chunkEnergy / juce::jmax (1, len));
        resEnergy += (e - resEnergy) * (1.0f - std::exp (-dt / (e > resEnergy ? 0.08f : 1.2f)));
    }

    std::array<float, tableSize + 1> sine {};
    std::array<Band, numBands> bands {};
    std::array<bool, 128> held {}, sustained {};
    int heldCount = 0, latched = -1;
    bool sustainDown = false;
    float lastRootParam = -1.0f, currentRoot = 43.0f, bend = 0.0f, modWheel = 0.0f, velocity = 0.8f;
    float env = 0.0f, normGain = 1.0f, resEnergy = 0.0f, resAgc = 1.0f;
    double sr = 48000.0;
    juce::Random rng;
};
}
