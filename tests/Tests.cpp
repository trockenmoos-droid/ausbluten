// AUSBLUTEN offline tests: every preset, long evolution, every form, state round trip, GUI snapshots.
//   AusblutenTests <outDir> [quick]     (run under xvfb-run for the snapshots)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <chrono>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

struct PlayResult { float peak = 0; double rms = 0, rmsLate = 0; bool bad = false; double audioRtf = 0, simRtf = 0, hot = 0; };

static void setParam (ab::Processor& p, const char* id, float v)
{
    if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
    p.pushControlsToSimulation();
}

// plays in simulated real time: the simulation is ticked by hand, once per audio block
static PlayResult play (ab::Processor& p, std::vector<int> notes, double seconds, double releaseSecs, AudioBuffer<float>* capture = nullptr)
{
    const double sr = 48000; const int bs = 256;
    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);
    AudioBuffer<float> buf (2, bs);
    const int total = (int) ((seconds + releaseSecs) * sr / bs), offAt = (int) (seconds * sr / bs);
    if (capture) capture->setSize (2, total * bs);
    PlayResult r; double acc = 0, accLate = 0; long cnt = 0, cntLate = 0;
    double tAudio = 0, tSim = 0;
    for (int b = 0; b < total; ++b)
    {
        MidiBuffer m;
        if (b == 0) for (auto n : notes) m.addEvent (MidiMessage::noteOn (1, n, 0.8f), 10);
        if (b == offAt) for (auto n : notes) m.addEvent (MidiMessage::noteOff (1, n), 0);
        auto t0 = std::chrono::steady_clock::now();
        p.sim.tick (bs / sr);
        auto t1 = std::chrono::steady_clock::now();
        p.processBlock (buf, m);
        auto t2 = std::chrono::steady_clock::now();
        tSim += std::chrono::duration<double> (t1 - t0).count();
        tAudio += std::chrono::duration<double> (t2 - t1).count();
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < bs; ++i)
            {
                const float v = buf.getSample (ch, i);
                if (! std::isfinite (v)) { r.bad = true; continue; }
                r.peak = std::max (r.peak, std::abs (v)); acc += (double) v * v; ++cnt; if (std::abs (v) > 0.8f) r.hot += 1;
                if (b > offAt / 2 && b < offAt) { accLate += (double) v * v; ++cntLate; }
            }
        if (capture) for (int ch = 0; ch < 2; ++ch) capture->copyFrom (ch, b * bs, buf, ch, 0, bs);
    }
    r.rms = std::sqrt (acc / std::max (1L, cnt));
    r.rmsLate = std::sqrt (accLate / std::max (1L, cntLate));
    r.hot /= std::max (1L, cnt);
    r.audioRtf = tAudio / (seconds + releaseSecs);
    r.simRtf = tSim / (seconds + releaseSecs);
    return r;
}

static void writeWav (const AudioBuffer<float>& b, const File& f)
{
    f.deleteFile();
    WavAudioFormat wav;
    if (auto os = std::unique_ptr<OutputStream> (f.createOutputStream()))
        if (auto w = std::unique_ptr<AudioFormatWriter> (wav.createWriterFor (os.get(), 48000, 2, 24, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
}

static void snapshot (Component& c, const File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    PNGImageFormat png;
    if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
}

static float inkTotal (ab::Processor& p) { return p.sim.totalInk.load(); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File out (argc > 1 ? argv[1] : "/tmp/ausbluten");
    const bool quick = argc > 2 && String (argv[2]) == "quick";
    out.createDirectory();

    std::unique_ptr<AudioProcessor> ap (createPluginFilter());
    auto& p = *dynamic_cast<ab::Processor*> (ap.get());
    p.setSimulationThreadEnabled (false);

    if (std::getenv ("AB_TRACE"))
    {
        p.loadFactoryPreset (atoi (std::getenv ("AB_TRACE")));
        const double dt = std::getenv ("AB_DT") ? atof (std::getenv ("AB_DT")) : 1.0 / 30.0;
        for (int s = 0; s < (int) (40.0 / dt); ++s)
        {
            p.sim.tick (dt);
            if (s % (int) (2.0 / dt) == 0) std::cout << s * dt << "s ink " << p.sim.totalInk.load() << " motion " << p.sim.totalMotion.load() << " b0 " << p.sim.bandInk[0].load() << " b12 " << p.sim.bandInk[12].load() << "\n";
        }
        return 0;
    }
    // 1. every preset: sound, no NaN, no clipping, CPU of audio and simulation separately
    std::cout << "== presets\n";
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        p.loadFactoryPreset (i);
        const bool drone = p.apvts.getRawParameterValue (ab::pid::drone)->load() > 0.5f;
        AudioBuffer<float> cap;
        auto r = play (p, drone ? std::vector<int> {} : std::vector<int> { 48, 55, 60 }, quick ? 6.0 : 14.0, 4.0, &cap);
        std::cout << "  " << p.getProgramName (i) << "  peak " << r.peak << "  rms " << r.rms << "  rmsLate " << r.rmsLate
                  << "  audio " << r.audioRtf << "  sim " << r.simRtf << "  hot " << r.hot << "  ink " << inkTotal (p) << "\n";
        CHECK (! r.bad, "NaN in " << p.getProgramName (i));
        CHECK (r.hot < 0.002, "limiter working too hard in " << p.getProgramName (i));
        CHECK (r.rmsLate > 0.006, "too quiet " << p.getProgramName (i));
        CHECK (inkTotal (p) > 0.005f, "sheet empty after " << p.getProgramName (i));
        CHECK (r.audioRtf < 0.25, "audio too expensive in " << p.getProgramName (i));
        writeWav (cap, out.getChildFile ("preset_" + String (i).paddedLeft ('0', 2) + ".wav"));
    }

    // 2. every form, 60 s each: the sheet must stay alive (neither empty nor flooded)
    std::cout << "== forms\n";
    for (float form : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        for (float pig : { 0.0f, 0.5f, 1.0f })
        {
            p.loadFactoryPreset (0);
            setParam (p, ab::pid::form, form);
            setParam (p, ab::pid::pigment, pig);
            setParam (p, ab::pid::speed, 0.75f);
            p.resetToDrawing();
            float minInk = 1, maxInk = 0, motion = 0;
            for (int s = 0; s < (quick ? 600 : 1800); ++s)
            {
                p.sim.tick (1.0 / 30.0);
                if (s > 60) { minInk = std::min (minInk, inkTotal (p)); maxInk = std::max (maxInk, inkTotal (p)); }
                motion += p.sim.totalMotion.load();
            }
            std::cout << "  form " << form << " pigment " << pig << "  ink " << minInk << ".." << maxInk << "  motion " << motion / 1800.0f << "\n";
            CHECK (minInk > 0.005f, "sheet dies at form " << form << " pigment " << pig);
            CHECK (maxInk < 0.85f, "sheet floods at form " << form << " pigment " << pig);
        }

    // 3. resolutions, freeze, drops, reset
    std::cout << "== controls\n";
    {
        p.loadFactoryPreset (0);
        for (int res : { 0, 2, 1 })
        {
            setParam (p, ab::pid::res, (float) res);
            const auto t0 = std::chrono::steady_clock::now();
            for (int s = 0; s < 120; ++s) p.sim.tick (1.0 / 60.0);
            const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            ab::Simulation::Frame f; p.sim.copyFrame (f, 0);
            std::cout << "  resolution " << res << "  grid " << f.w << "x" << f.h << "  2 s of sheet took " << el << " s  it/s " << p.sim.iterationsPerSecond.load() << "\n";
            CHECK (f.w == ab::gridForResolution (res).w, "resolution switch failed");
            CHECK (el < 1.0, "simulation too slow at resolution " << res);
        }
        setParam (p, ab::pid::freeze, 1.0f);
        ab::Simulation::Frame a, b;
        p.sim.tick (0.1); p.sim.copyFrame (a, 0);
        for (int s = 0; s < 60; ++s) p.sim.tick (1.0 / 30.0);
        p.sim.copyFrame (b, 0);
        CHECK (a.ink == b.ink, "freeze does not hold the sheet");
        ab::Drop d; d.x = 0.5f; d.y = 0.5f; d.radius = 0.1f; d.ink = 1.0f;
        p.sim.addDropFromGui (d);
        p.sim.tick (0.02); p.sim.copyFrame (b, 0);
        CHECK (b.ink[(size_t) (b.h / 2 * b.w + b.w / 2)] > 90, "a drop does not show while frozen");
        setParam (p, ab::pid::freeze, 0.0f);
    }

    // 4. state round trip: parameters, drawing, and the sheet as it was
    std::cout << "== state\n";
    {
        p.loadFactoryPreset (5);
        for (int s = 0; s < 300; ++s) p.sim.tick (1.0 / 30.0);
        MemoryBlock st; p.getStateInformation (st);
        std::cout << "  state " << st.getSize() << " bytes\n";
        ab::Simulation::Frame f1; p.sim.copyFrame (f1, 0);
        std::unique_ptr<AudioProcessor> ap2 (createPluginFilter());
        auto& p2 = *dynamic_cast<ab::Processor*> (ap2.get());
        p2.setSimulationThreadEnabled (false);
        p2.setStateInformation (st.getData(), (int) st.getSize());
        for (auto* prm : p.getParameters())
            if (auto* r1 = dynamic_cast<RangedAudioParameter*> (prm))
                if (auto* r2 = p2.apvts.getParameter (r1->getParameterID()))
                    CHECK (std::abs (r1->getValue() - r2->getValue()) < 1.0e-4f, "param " << r1->getParameterID());
        setParam (p2, ab::pid::freeze, 1.0f);
        p2.sim.tick (0.0);
        ab::Simulation::Frame f2; p2.sim.copyFrame (f2, 0);
        int diff = 0;
        for (size_t i = 0; i < f1.ink.size() && i < f2.ink.size(); ++i) diff = std::max (diff, std::abs ((int) f1.ink[i] - (int) f2.ink[i]));
        std::cout << "  restored sheet max diff " << diff << "  preset " << p2.getPresetName() << "  drawing " << p2.getSheetName() << "\n";
        CHECK (f1.w == f2.w && diff < 40, "sheet not restored");
        CHECK (p2.getSheetId() == p.getSheetId(), "drawing not restored");
    }

    // 5. the real thread
    std::cout << "== thread\n";
    {
        std::unique_ptr<AudioProcessor> ap3 (createPluginFilter());
        ap3->setPlayConfigDetails (0, 2, 48000, 512);
        ap3->prepareToPlay (48000, 512);
        auto& p3 = *dynamic_cast<ab::Processor*> (ap3.get());
        ab::Simulation::Frame f;
        Thread::sleep (100);
        p3.sim.copyFrame (f, 0);
        const auto s0 = f.serial;
        Thread::sleep (1000);
        p3.sim.copyFrame (f, 0);
        std::cout << "  ticks per second " << (f.serial - s0) << "  it/s " << p3.sim.iterationsPerSecond.load() << "\n";
        CHECK (f.serial - s0 > 20, "simulation thread not running");
        ap3->releaseResources();
    }

    // 6. GUI snapshots of the sheet evolving
    std::cout << "== gui\n";
    {
        for (auto [preset, name] : { std::pair<int, const char*> { 0, "init" }, { 2, "buetten" }, { 9, "atmen" }, { 11, "moorauge" }, { 16, "regen" } })
        {
            p.loadFactoryPreset (preset);
            p.sim.tick (0.001);
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<ab::Editor*> (ed.get());
            int last = 0;
            for (int t : { 0, 20, 90 })
            {
                const int steps = (t - last) * 30;
                for (int s = 0; s < steps; ++s) p.sim.tick (1.0 / 30.0);
                last = t;
                e->refreshNow();
                snapshot (*e, out.getChildFile (String ("gui_") + name + "_" + String (t) + "s.png"));
            }
        }
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED\n" : String (failures) + " FAILURES\n");
    return failures == 0 ? 0 : 1;
}
