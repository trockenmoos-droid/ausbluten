// AUSBLUTEN — generative synth by trockenmoos: ink bleeding into wet paper
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "Sheets.h"
#include "Simulation.h"
#include "Synth.h"

namespace ab
{
struct FactoryPreset
{
    juce::String name, category, sheet;
    std::vector<std::pair<juce::String, float>> values;   // real (unnormalised) values; choices/bools as index
};
const std::vector<FactoryPreset>& factoryPresets();

class Processor : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AUSBLUTEN"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override { loadFactoryPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- sheets ----------------------------------------------------------------
    bool loadImageFile (const juce::File& f);
    void selectSheet (const juce::String& id);
    void resetToDrawing() { sim.requestReset(); }
    juce::String getSheetName() const { const juce::ScopedLock sl (imageLock); return sheetName; }
    juce::String getSheetId() const { const juce::ScopedLock sl (imageLock); return sheetId; }
    std::atomic<int> sheetVersion { 0 };
    bool sheetLocked = false;     // keep the current drawing when changing presets

    // ---- presets ---------------------------------------------------------------
    void loadFactoryPreset (int index);
    juce::String getPresetName() const { return presetName; }
    std::atomic<int> presetVersion { 0 };

    // ---- for tests: drive the simulation by hand instead of its thread --------
    void setSimulationThreadEnabled (bool shouldRun);
    void pushControlsToSimulation();

    juce::AudioProcessorValueTreeState apvts;
    Simulation sim;
    Engine engine;

private:
    void parameterChanged (const juce::String&, float) override { pushControlsToSimulation(); }
    void setSheet (const juce::Image& img, const juce::String& id, const juce::String& name, bool storeImage, bool reset);
    EngineSettings readSettings() const;

    SimulationThread simThread { sim };
    bool threadEnabled = true;

    mutable juce::CriticalSection imageLock;
    juce::String sheetId, sheetName;
    juce::MemoryBlock userImageData;      // own pictures travel inside the project (JPEG)

    double sampleRate = 48000.0;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::dsp::Reverb reverb;
    juce::SmoothedValue<float> cutoffSm, gainSm;
    juce::String presetName { "Init" };
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
}
