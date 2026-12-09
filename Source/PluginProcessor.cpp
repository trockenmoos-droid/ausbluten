#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ab
{
static const char* simParams[] = { pid::wet, pid::absorb, pid::pigment, pid::form, pid::speed, pid::freeze, pid::res };

Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AUSBLUTEN", createLayout())
{
    for (auto* id : simParams) apvts.addParameterListener (id, this);
    pushControlsToSimulation();
    selectSheet (defaultSheetId());
}

Processor::~Processor()
{
    simThread.stopThread (3000);
    for (auto* id : simParams) apvts.removeParameterListener (id, this);
}

void Processor::pushControlsToSimulation()
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    SimControls c;
    c.wet = P (pid::wet); c.absorb = P (pid::absorb); c.pigment = P (pid::pigment);
    c.form = P (pid::form); c.speed = P (pid::speed);
    c.freeze = P (pid::freeze) > 0.5f;
    c.resolution = (int) P (pid::res);
    sim.setControls (c);
}

void Processor::setSimulationThreadEnabled (bool shouldRun)
{
    threadEnabled = shouldRun;
    if (! shouldRun) simThread.stopThread (3000);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void Processor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    engine.prepare (sr);
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, block), 2 };
    filter.prepare (spec); filter.reset();
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    reverb.prepare (spec); reverb.reset();
    cutoffSm.reset (sr, 0.05); gainSm.reset (sr, 0.03);
    cutoffSm.setCurrentAndTargetValue (apvts.getRawParameterValue (pid::cutoff)->load());
    gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    pushControlsToSimulation();
    if (threadEnabled && ! simThread.isThreadRunning())
        simThread.startThread (juce::Thread::Priority::low);
}

void Processor::releaseResources()
{
    simThread.stopThread (3000);
}

EngineSettings Processor::readSettings() const
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    EngineSettings s;
    s.drone = P (pid::drone) > 0.5f;
    s.dropNote = P (pid::dropNote) > 0.5f;
    s.root = P (pid::root);
    s.scale = (int) P (pid::scale);
    s.spread = P (pid::spread);
    s.glide = P (pid::glide);
    s.tone = P (pid::tone);
    s.excite = P (pid::excite);
    s.ring = P (pid::ring);
    s.bright = P (pid::bright);
    s.drift = P (pid::drift);
    s.att = P (pid::att);
    s.rel = P (pid::rel);
    return s;
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buffer.clear();
    const auto s = readSettings();
    engine.render (buffer, midi, sim, s);

    const int n = buffer.getNumSamples(), nch = buffer.getNumChannels();

    // filter (low-pass with resonance)
    cutoffSm.setTargetValue (apvts.getRawParameterValue (pid::cutoff)->load());
    filter.setResonance (0.5f + std::pow (apvts.getRawParameterValue (pid::reso)->load(), 2.0f) * 9.0f);
    for (int i = 0; i < n; i += 16)
    {
        const int len = juce::jmin (16, n - i);
        cutoffSm.skip (len);
        filter.setCutoffFrequency (juce::jlimit (20.0f, (float) sampleRate * 0.45f, cutoffSm.getCurrentValue()));
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = buffer.getWritePointer (ch, i);
            for (int k = 0; k < len; ++k) d[k] = filter.processSample (ch, d[k]);
        }
    }

    // hall
    juce::dsp::Reverb::Parameters rp;
    const float mix = apvts.getRawParameterValue (pid::mix)->load();
    rp.roomSize = 0.35f + 0.64f * apvts.getRawParameterValue (pid::room)->load();
    rp.damping = apvts.getRawParameterValue (pid::damp)->load();
    rp.wetLevel = mix * 0.75f;
    rp.dryLevel = 1.0f - mix * 0.55f;
    rp.width = 1.0f;
    reverb.setParameters (rp);
    if (nch >= 2)
    {
        juce::dsp::AudioBlock<float> blk (buffer);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (blk));
    }

    // level and a gentle safety saturation
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = gainSm.getNextValue();
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            const float x = d[i] * g;
            d[i] = std::abs (x) < 0.7f ? x : std::copysign (0.7f + 0.3f * std::tanh ((std::abs (x) - 0.7f) / 0.3f), x);
        }
    }
}

//==============================================================================
void Processor::setSheet (const juce::Image& img, const juce::String& id, const juce::String& name, bool storeImage, bool reset)
{
    if (! img.isValid()) return;
    auto disp = makeDisplayImage (img);
    {
        const juce::ScopedLock sl (imageLock);
        sheetId = id; sheetName = name;
        userImageData.reset();
        if (storeImage)
        {
            juce::JPEGImageFormat jpg; jpg.setQuality (0.9f);
            juce::MemoryOutputStream mo (userImageData, false);
            jpg.writeImageToStream (disp, mo);
        }
    }
    sim.setSourceImage (disp, reset);
    ++sheetVersion;
}

bool Processor::loadImageFile (const juce::File& f)
{
    auto img = juce::ImageFileFormat::loadFrom (f);
    if (! img.isValid()) return false;
    setSheet (img, "user", f.getFileNameWithoutExtension(), true, true);
    return true;
}

void Processor::selectSheet (const juce::String& id)
{
    auto img = renderSheet (id);
    if (! img.isValid()) return;
    setSheet (img, id, sheetDisplayName (id), false, true);
}

//==============================================================================
const juce::String Processor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (i, (int) p.size()) ? p[(size_t) i].name : juce::String();
}

void Processor::loadFactoryPreset (int index)
{
    const auto& all = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) all.size())) return;
    const auto& p = all[(size_t) index];
    // start from defaults so presets do not inherit stray settings
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, v] : p.values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
    pushControlsToSimulation();
    if (! sheetLocked && p.sheet.isNotEmpty() && p.sheet != getSheetId()) selectSheet (p.sheet);
    else sim.requestReset();
    presetName = p.name; currentPreset = index;
    ++presetVersion;
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (imageLock);
        state.setProperty ("sheet", sheetId, nullptr);
        state.setProperty ("sheetName", sheetName, nullptr);
        if (sheetId == "user" && userImageData.getSize() > 0)
            state.setProperty ("image", userImageData.toBase64Encoding(), nullptr);
        else
            state.removeProperty ("image", nullptr);
    }
    // the sheet as it is now: the project reopens where the ink was
    state.setProperty ("snapshot", sim.saveSnapshot().toBase64Encoding(), nullptr);
    state.setProperty ("preset", presetName, nullptr);
    state.setProperty ("presetIndex", currentPreset, nullptr);
    state.setProperty ("lock", sheetLocked, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    const juce::String id = state.getProperty ("sheet", defaultSheetId());
    const juce::String name = state.getProperty ("sheetName", "");
    const juce::String img64 = state.getProperty ("image", "");
    const juce::String snap64 = state.getProperty ("snapshot", "");
    presetName = state.getProperty ("preset", "Init").toString();
    currentPreset = state.getProperty ("presetIndex", 0);
    sheetLocked = state.getProperty ("lock", false);
    for (auto key : { "sheet", "sheetName", "image", "snapshot", "preset", "presetIndex", "lock", "version" })
        state.removeProperty (key, nullptr);
    apvts.replaceState (state);
    pushControlsToSimulation();

    bool restored = false;
    if (id == "user" && img64.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (img64))
        {
            auto img = juce::ImageFileFormat::loadFrom (mb.getData(), mb.getSize());
            if (img.isValid()) { setSheet (img, "user", name, true, true); restored = true; }
        }
    }
    if (! restored)
    {
        auto img = renderSheet (id);
        if (img.isValid()) setSheet (img, id, sheetDisplayName (id), false, true);
        else selectSheet (defaultSheetId());   // e.g. a scan that is no longer compiled in
    }
    if (snap64.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (snap64)) sim.loadSnapshot (mb);
    }
    ++presetVersion;
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ab::Processor(); }
