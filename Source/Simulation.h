// AUSBLUTEN — the living sheet: ink bleeding into wet paper
//
// A Gray-Scott reaction-diffusion system on a paper grid, extended by three paper fields:
//   wet  — how wet the paper is here (ink only moves where the paper is wet)
//   dry  — the ink that has soaked in and is fixed (stains, tide marks; follows the living ink slowly)
//   src  — the drawing: it keeps seeping a little pigment back into the sheet
// The simulation runs on its own thread, never on the audio thread. After every tick it publishes
// a small analysis (ink and movement per horizontal band) through atomics, and a frame for the editor.
#pragma once
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <atomic>
#include <array>
#include <vector>

namespace ab
{
struct Drop
{
    float x = 0.5f, y = 0.5f;   // 0..1, y = 0 is the top of the sheet
    float radius = 0.04f;       // fraction of the sheet width
    float ink = 1.0f;           // 0 = clear water only
};

struct SimControls
{
    float wet = 0.55f, absorb = 0.35f, pigment = 0.5f, form = 0.3f, speed = 0.45f;
    bool freeze = false;
    int resolution = 1;
};

class Simulation
{
public:
    static constexpr int numBands = 24;

    Simulation();

    // ---- any thread (message thread for the drawing, audio thread for MIDI drops) -------------
    void setSourceImage (const juce::Image& img, bool resetToDrawing);
    void requestReset() { resetRequested = true; }
    void addDropFromAudio (const Drop& d) noexcept;   // lock-free, single producer: the audio thread
    void addDropFromGui (const Drop& d) noexcept;     // lock-free, single producer: the message thread
    void setControls (const SimControls& c) noexcept;

    // ---- the simulation thread (or a test) ------------------------------------------------------
    void tick (double seconds);

    // ---- analysis for the audio thread ----------------------------------------------------------
    std::array<std::atomic<float>, numBands> bandInk, bandMotion, bandPan;   // band 0 = bottom of the sheet
    std::atomic<float> totalInk { 0.0f }, totalMotion { 0.0f };
    std::atomic<double> iterationsPerSecond { 0.0 };

    // ---- frame for the editor --------------------------------------------------------------------
    struct Frame
    {
        int w = 0, h = 0;
        std::vector<juce::uint8> ink, wet, motion;   // 0..255 per cell
        juce::uint32 serial = 0;
    };
    bool copyFrame (Frame& dest, juce::uint32 lastSerial) const;   // false if nothing new

    // ---- project state ---------------------------------------------------------------------------
    juce::MemoryBlock saveSnapshot() const;
    bool loadSnapshot (const juce::MemoryBlock& data);

private:
    void allocate (int w, int h);
    void resample (int w, int h);
    void rebuildSource();
    void resetFields();
    void applyDrop (const Drop& d);
    void iterate (float F, float k, float diff, float seep);
    void relaxPaper (double seconds, float wetBase, float absorb, float pigment);
    void publish (double seconds, float pigment);

    // padded grids: (w + 2) * (h + 2), with a one-cell border copied from the edge (paper edges)
    int w = 0, h = 0, pw = 0;
    std::vector<float> u, v, u2, v2, wet, dry, src, grain, puddle, prevInk, shown;
    std::atomic<float> cWet { 0.55f }, cAbsorb { 0.35f }, cPigment { 0.5f }, cForm { 0.3f }, cSpeed { 0.45f };
    std::atomic<bool> cFreeze { false };
    std::atomic<int> cRes { 1 };

    double pendingIterations = 0.0, iterCost = 2.0e-6;   // seconds per cell-iteration (measured)
    double puddleTime = 0.0, puddleTimer = 0.0;
    void updatePuddles();
    float motionPeak = 1.0e-3f;
    std::array<float, 24> motionSm {};
    juce::Random rng;

    juce::AbstractFifo audioFifo { 64 }, guiFifo { 256 };
    std::array<Drop, 64> audioDrops;
    std::array<Drop, 256> guiDrops;

    mutable juce::CriticalSection fieldLock;      // held by tick(); snapshots take it too
    juce::CriticalSection sourceLock;
    juce::Image sourceImage;
    std::atomic<bool> sourceDirty { true }, resetRequested { true };

    mutable juce::SpinLock frameLock;
    Frame frame;

    JUCE_DECLARE_NON_COPYABLE (Simulation)
};

// Runs a Simulation in real time, about 60 ticks per second, at low priority.
class SimulationThread : public juce::Thread
{
public:
    explicit SimulationThread (Simulation& s) : juce::Thread ("AUSBLUTEN simulation"), sim (s) {}
    ~SimulationThread() override { stopThread (2000); }
    void run() override;
private:
    Simulation& sim;
};
}
