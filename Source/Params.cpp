#include "Params.h"

namespace ab
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

static NR skewed (float lo, float hi, float centre)
{
    NR r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

const juce::StringArray& scaleChoices()
{
    static const juce::StringArray s { "chromatisch", "Dur", "Moll", "Dorisch", "Pentatonik", "Moll-Pentatonik",
                                       "Ganzton", "Quinten", "Quarten", U ("Obertöne"), "Akkord (gehaltene Noten)" };
    return s;
}

const std::vector<int>& scaleSteps (int index)
{
    static const std::vector<std::vector<int>> steps {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
        { 0, 2, 4, 5, 7, 9, 11 },
        { 0, 2, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 9, 10 },
        { 0, 2, 4, 7, 9 },
        { 0, 3, 5, 7, 10 },
        { 0, 2, 4, 6, 8, 10 },
        { 0, 7 },
        { 0, 5 },
        {},   // harmonic series
        {},   // held chord
    };
    return steps[(size_t) juce::jlimit (0, (int) steps.size() - 1, index)];
}

juce::String noteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 2);
}

GridSize gridForResolution (int index)
{
    switch (index)
    {
        case 0:  return { 72, 96 };
        case 2:  return { 180, 240 };
        default: return { 120, 160 };
    }
}

static juce::String secs (float v, int)
{
    if (v < 1.0f) return juce::String (juce::roundToInt (v * 1000.0f)) + " ms";
    return juce::String (v, 1) + " s";
}

static juce::String pct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto attrS = juce::AudioParameterFloatAttributes().withStringFromValueFunction (secs).withLabel ("s");
    auto attrP = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);

    // Papier -------------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::wet, 1 }, U ("Nässe"), NR (0.0f, 1.0f), 0.55f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::absorb, 1 }, U ("Saugfähigkeit"), NR (0.0f, 1.0f), 0.35f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::pigment, 1 }, "Pigment", NR (0.0f, 1.0f), 0.5f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::form, 1 }, "Form", NR (0.0f, 1.0f), 0.3f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            static const char* n[] = { "Tropfen", "Korallen", "Fasern", "Labyrinth", "Wellen" };
            return juce::String (n[juce::jlimit (0, 4, juce::roundToInt (v * 4.0f))]); })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::speed, 1 }, "Tempo", NR (0.0f, 1.0f), 0.4f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            return juce::String (0.05 * std::pow (80.0, (double) v), 2) + "x"; })));
    l.add (std::make_unique<APB> (juce::ParameterID { pid::freeze, 1 }, "Einfrieren", false));
    l.add (std::make_unique<APB> (juce::ParameterID { pid::dropNote, 1 }, "Tropfen per Note", true));
    l.add (std::make_unique<APC> (juce::ParameterID { pid::res, 1 }, U ("Auflösung"), juce::StringArray { "grob", "mittel", "fein" }, 1));

    // Stimmung -----------------------------------------------------------------
    l.add (std::make_unique<APB> (juce::ParameterID { pid::drone, 1 }, "Drone", false));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::root, 1 }, "Grundton", NR (24.0f, 72.0f, 1.0f), 43.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return noteName (juce::roundToInt (v)); })));
    l.add (std::make_unique<APC> (juce::ParameterID { pid::scale, 1 }, "Skala", scaleChoices(), 4));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::spread, 1 }, "Umfang", NR (1.0f, 6.0f), 4.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " Okt"; })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::glide, 1 }, "Gleiten", skewed (0.0f, 4.0f, 0.5f), 0.4f, attrS));

    // Klang --------------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::tone, 1 }, "Ton/Resonanz", NR (0.0f, 1.0f), 0.45f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::excite, 1 }, "Anregung", NR (0.0f, 1.0f), 0.5f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::ring, 1 }, "Nachklang", skewed (0.05f, 8.0f, 1.0f), 1.2f, attrS));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::bright, 1 }, "Helligkeit", NR (0.0f, 1.0f), 0.35f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::drift, 1 }, "Drift", NR (0.0f, 1.0f), 0.3f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::att, 1 }, "Attack", skewed (0.005f, 12.0f, 1.0f), 1.2f, attrS));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::rel, 1 }, "Release", skewed (0.05f, 20.0f, 2.5f), 4.0f, attrS));

    // Filter, Hall, Ausgang ----------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::cutoff, 1 }, "Filter", skewed (40.0f, 20000.0f, 1500.0f), 9000.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, 1) + " kHz"; })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::reso, 1 }, "Filterresonanz", NR (0.0f, 1.0f), 0.15f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::room, 1 }, "Raum", NR (0.0f, 1.0f), 0.7f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::damp, 1 }, U ("Dämpfung"), NR (0.0f, 1.0f), 0.45f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::mix, 1 }, "Hallanteil", NR (0.0f, 1.0f), 0.35f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::gain, 1 }, "Pegel", NR (-36.0f, 6.0f, 0.1f), -3.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    return l;
}
}
