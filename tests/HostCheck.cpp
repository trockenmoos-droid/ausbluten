// Loads the built AUSBLUTEN.vst3 the way a DAW does and plays a chord through it.
//   AusblutenHostCheck path/to/AUSBLUTEN.vst3
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::cout << "usage: AusblutenHostCheck AUSBLUTEN.vst3\n"; return 2; }
    juce::AudioPluginFormatManager fm;
    fm.addFormat (std::make_unique<juce::VST3PluginFormat>());
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, argv[1]);
    if (found.isEmpty()) { std::cout << "FAIL: no plug-in found\n"; return 1; }
    const auto& d = *found[0];
    std::cout << "found: " << d.name << " by " << d.manufacturerName << "  v" << d.version << "  instrument " << d.isInstrument << "\n";
    juce::String err;
    auto inst = fm.createPluginInstance (d, 48000, 512, err);
    if (! inst) { std::cout << "FAIL: " << err << "\n"; return 1; }
    inst->setPlayConfigDetails (0, 2, 48000, 512);
    inst->prepareToPlay (48000, 512);
    juce::Thread::sleep (400);   // let the simulation thread lay down the first frames
    std::cout << "parameters: " << inst->getParameters().size() << "  programs: " << inst->getNumPrograms() << "\n";
    juce::AudioBuffer<float> buf (2, 512);
    float peak = 0;
    // Play in (roughly) real time like a DAW does: the simulation runs on its own thread,
    // and on a slow CI machine it must get the chance to keep up with the audio blocks.
    for (int b = 0; b < 600; ++b)
    {
        juce::MidiBuffer m;
        if (b == 0) for (int n : { 48, 55, 60 }) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
        inst->processBlock (buf, m);
        peak = juce::jmax (peak, buf.getMagnitude (0, 512));
        juce::Thread::sleep (10);   // 512 samples at 48 kHz ~ 10.7 ms
    }
    juce::MemoryBlock st; inst->getStateInformation (st);
    inst->setStateInformation (st.getData(), (int) st.getSize());
    std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorAndMakeActive());
    std::cout << "peak " << peak << "  state " << st.getSize() << " bytes  editor " << (ed ? ed->getWidth() : 0) << "x" << (ed ? ed->getHeight() : 0) << "\n";
    ed.reset(); inst.reset();
    const bool ok = peak > 0.01f && peak < 1.0f;
    std::cout << (ok ? "HOST CHECK OK\n" : "FAIL: no or bad sound\n");
    return ok ? 0 : 1;
}
