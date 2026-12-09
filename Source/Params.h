// AUSBLUTEN — parameter IDs and layout
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace ab
{
// string literals with umlauts are UTF-8 in the source files
inline juce::String U (const char* utf8) { return juce::String::fromUTF8 (utf8); }

namespace pid
{
    // Papier (the simulation)
    inline constexpr auto wet     = "wet";      // Nässe: how fast and far the ink runs
    inline constexpr auto absorb  = "absorb";   // Saugfähigkeit: how strongly the pattern is slowed and fixed
    inline constexpr auto pigment = "pigment";  // Pigment: density, contrast, new ink
    inline constexpr auto form    = "form";     // Form: drops -> corals -> labyrinth -> waves
    inline constexpr auto speed   = "speed";    // Tempo of the simulation
    inline constexpr auto freeze  = "freeze";   // Einfrieren
    inline constexpr auto dropNote = "dropnote"; // a MIDI note also sets a drop
    inline constexpr auto res     = "res";      // resolution: grob / mittel / fein
    // Stimmung (the bank)
    inline constexpr auto drone   = "drone";    // sounds without MIDI
    inline constexpr auto root    = "root";     // Grundton in drone mode
    inline constexpr auto scale   = "scale";
    inline constexpr auto spread  = "spread";   // octaves covered by the bank
    inline constexpr auto glide   = "glide";
    // Klang
    inline constexpr auto tone    = "tone";     // Ton (sustained oscillators) <-> Resonanz (struck resonators)
    inline constexpr auto excite  = "excite";   // Anregung: how strongly growth fronts strike the resonators
    inline constexpr auto ring    = "ring";     // Nachklang of the resonators
    inline constexpr auto bright  = "bright";   // Helligkeit
    inline constexpr auto drift   = "drift";    // slow detuning, breathing
    inline constexpr auto att     = "att";
    inline constexpr auto rel     = "rel";
    // Filter, Hall, Ausgang
    inline constexpr auto cutoff  = "cutoff";
    inline constexpr auto reso    = "reso";
    inline constexpr auto room    = "room";
    inline constexpr auto damp    = "damp";
    inline constexpr auto mix     = "mix";
    inline constexpr auto gain    = "gain";
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

const juce::StringArray& scaleChoices();
// semitone set within an octave; empty = special (harmonic series / held chord)
const std::vector<int>& scaleSteps (int index);
enum SpecialScale { scaleHarmonics = 9, scaleChord = 10 };
juce::String noteName (int midiNote);   // Ableton naming: 60 = C3

// simulation grid sizes (portrait, like a sheet of paper)
struct GridSize { int w, h; };
GridSize gridForResolution (int index);
}
