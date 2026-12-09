// AUSBLUTEN — factory presets by trockenmoos
#include "PluginProcessor.h"

namespace ab
{
const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace pid;
    static const std::vector<FactoryPreset> presets {
        // ---- Spielbar: MIDI sets the root, notes drop ink ------------------------------------------
        { "Init", "Spielbar", "gen:Tuschestudie", {} },
        { "Erster Tropfen", "Spielbar", "gen:Leer",
          { { wet, 0.7f }, { absorb, 0.25f }, { pigment, 0.45f }, { form, 0.05f }, { speed, 0.55f },
            { scale, 4 }, { spread, 3.5f }, { tone, 0.55f }, { excite, 0.6f }, { ring, 1.8f }, { att, 0.4f }, { rel, 5.0f }, { gain, 3.0f } } },
        { U ("Nasses Bütten"), "Spielbar", "asset:01_Glueck.jpg",
          { { wet, 0.85f }, { absorb, 0.2f }, { pigment, 0.5f }, { form, 0.3f }, { speed, 0.5f },
            { scale, 1 }, { spread, 4.0f }, { tone, 0.35f }, { bright, 0.45f }, { att, 0.8f }, { rel, 5.0f }, { mix, 0.4f } } },
        { U ("Löschblatt"), "Spielbar", "asset:03_Synapse.jpg",
          { { wet, 0.35f }, { absorb, 0.85f }, { pigment, 0.6f }, { form, 0.55f }, { speed, 0.6f },
            { scale, 3 }, { spread, 3.0f }, { tone, 0.7f }, { excite, 0.75f }, { ring, 0.6f }, { bright, 0.2f }, { att, 0.05f }, { rel, 2.0f } } },
        { "Sepia-Glocken", "Spielbar", "gen:Regen",
          { { wet, 0.6f }, { absorb, 0.4f }, { pigment, 0.55f }, { form, 0.1f }, { speed, 0.6f },
            { scale, 4 }, { spread, 4.0f }, { tone, 0.85f }, { excite, 0.8f }, { ring, 4.5f }, { bright, 0.3f }, { att, 0.01f }, { rel, 6.0f }, { mix, 0.45f } } },
        { "Korallen im Teich", "Spielbar", "asset:05_Molekuel.jpg",
          { { wet, 0.65f }, { absorb, 0.3f }, { pigment, 0.55f }, { form, 0.25f }, { speed, 0.5f },
            { scale, 2 }, { spread, 3.5f }, { tone, 0.5f }, { excite, 0.55f }, { ring, 2.2f }, { bright, 0.4f }, { att, 0.6f }, { rel, 4.0f } } },
        { "Akkordtusche", "Spielbar", "asset:02_Fingerabdruck.jpg",
          { { wet, 0.55f }, { absorb, 0.35f }, { pigment, 0.5f }, { form, 0.45f }, { speed, 0.45f },
            { scale, scaleChord }, { spread, 4.0f }, { tone, 0.3f }, { bright, 0.35f }, { drift, 0.4f }, { att, 1.0f }, { rel, 4.5f } } },
        { "Flechtenwuchs", "Spielbar", "gen:Tuschestudie",
          { { wet, 0.5f }, { absorb, 0.45f }, { pigment, 0.65f }, { form, 0.5f }, { speed, 0.7f },
            { scale, 5 }, { spread, 4.0f }, { tone, 0.6f }, { excite, 0.7f }, { ring, 1.0f }, { bright, 0.3f }, { att, 0.2f }, { rel, 3.0f } } },
        { U ("Tropfsteinhöhle"), "Spielbar", "gen:Enso",
          { { wet, 0.45f }, { absorb, 0.55f }, { pigment, 0.4f }, { form, 0.0f }, { speed, 0.4f },
            { scale, 7 }, { spread, 4.5f }, { tone, 0.9f }, { excite, 0.65f }, { ring, 6.0f }, { bright, 0.15f }, { att, 0.01f }, { rel, 8.0f },
            { room, 0.9f }, { mix, 0.55f } } },

        // ---- Drones: sound on their own -------------------------------------------------------------
        { "Langsames Atmen", "Drones", "asset:04_Strudel.jpg",
          { { drone, 1 }, { root, 38 }, { wet, 0.55f }, { absorb, 0.3f }, { pigment, 0.45f }, { form, 0.35f }, { speed, 0.3f },
            { scale, scaleHarmonics }, { spread, 4.0f }, { tone, 0.25f }, { bright, 0.3f }, { drift, 0.55f }, { att, 4.0f }, { rel, 8.0f }, { mix, 0.45f } } },
        { "Sumi-Drone", "Drones", "gen:Enso",
          { { drone, 1 }, { root, 36 }, { wet, 0.5f }, { absorb, 0.4f }, { pigment, 0.5f }, { form, 0.7f }, { speed, 0.35f },
            { scale, 7 }, { spread, 4.0f }, { tone, 0.2f }, { bright, 0.25f }, { drift, 0.45f }, { att, 3.0f }, { cutoff, 4000.0f } } },
        { "Moorauge", "Drones", "asset:06_Zufallsmuster.jpg",
          { { drone, 1 }, { root, 41 }, { wet, 0.75f }, { absorb, 0.2f }, { pigment, 0.4f }, { form, 0.75f }, { speed, 0.35f },
            { scale, 5 }, { spread, 3.5f }, { tone, 0.4f }, { excite, 0.4f }, { ring, 3.0f }, { bright, 0.2f }, { drift, 0.5f },
            { att, 5.0f }, { cutoff, 3200.0f }, { reso, 0.25f }, { mix, 0.5f } } },
        { "Kalmwasser", "Drones", "asset:04_Strudel.jpg",
          { { drone, 1 }, { root, 45 }, { wet, 0.9f }, { absorb, 0.15f }, { pigment, 0.35f }, { form, 1.0f }, { speed, 0.4f },
            { scale, 4 }, { spread, 5.0f }, { tone, 0.55f }, { excite, 0.5f }, { ring, 2.5f }, { bright, 0.3f }, { drift, 0.35f }, { att, 3.0f },
            { mix, 0.5f }, { room, 0.85f } } },
        { "Schwarzer Mond", "Drones", "asset:06_Zufallsmuster.jpg",
          { { drone, 1 }, { root, 31 }, { wet, 0.4f }, { absorb, 0.6f }, { pigment, 0.7f }, { form, 0.6f }, { speed, 0.25f },
            { scale, 8 }, { spread, 3.0f }, { tone, 0.15f }, { bright, 0.5f }, { drift, 0.3f }, { att, 6.0f },
            { cutoff, 1800.0f }, { reso, 0.35f }, { mix, 0.4f } } },
        { "Morgenreif", "Drones", "gen:Leer",
          { { drone, 1 }, { root, 50 }, { wet, 0.6f }, { absorb, 0.35f }, { pigment, 0.75f }, { form, 0.08f }, { speed, 0.55f },
            { scale, 1 }, { spread, 3.0f }, { tone, 0.8f }, { excite, 0.55f }, { ring, 3.5f }, { bright, 0.2f }, { drift, 0.2f }, { att, 2.0f },
            { room, 0.85f }, { mix, 0.55f } } },
        { "Obertonmoos", "Drones", "asset:05_Molekuel.jpg",
          { { drone, 1 }, { root, 33 }, { wet, 0.55f }, { absorb, 0.35f }, { pigment, 0.55f }, { form, 0.4f }, { speed, 0.4f },
            { scale, scaleHarmonics }, { spread, 5.0f }, { tone, 0.35f }, { excite, 0.45f }, { ring, 2.0f }, { bright, 0.15f }, { drift, 0.35f }, { att, 4.0f } } },

        // ---- Texturen: more movement, more grain ----------------------------------------------------
        { "Regen auf Papier", "Texturen", "gen:Regen",
          { { drone, 1 }, { root, 48 }, { wet, 0.7f }, { absorb, 0.45f }, { pigment, 0.85f }, { form, 0.05f }, { speed, 0.75f },
            { scale, 0 }, { spread, 5.0f }, { tone, 0.95f }, { excite, 0.9f }, { ring, 0.35f }, { bright, 0.2f }, { att, 1.0f }, { mix, 0.35f } } },
        { U ("Gärung"), "Texturen", "asset:03_Synapse.jpg",
          { { drone, 1 }, { root, 40 }, { wet, 0.65f }, { absorb, 0.3f }, { pigment, 0.6f }, { form, 0.95f }, { speed, 0.8f },
            { scale, 6 }, { spread, 4.0f }, { tone, 0.7f }, { excite, 0.8f }, { ring, 0.8f }, { bright, 0.35f }, { drift, 0.6f }, { att, 2.0f } } },
        { "Tintenfisch", "Texturen", "asset:02_Fingerabdruck.jpg",
          { { drone, 1 }, { root, 36 }, { wet, 0.95f }, { absorb, 0.1f }, { pigment, 0.5f }, { form, 0.85f }, { speed, 0.65f },
            { scale, 3 }, { spread, 4.0f }, { tone, 0.5f }, { excite, 0.6f }, { ring, 1.5f }, { bright, 0.4f }, { drift, 0.45f }, { att, 2.0f },
            { cutoff, 6000.0f } } },
        { "Ausgeblutet", "Texturen", "asset:01_Glueck.jpg",
          { { drone, 1 }, { root, 43 }, { wet, 0.8f }, { absorb, 0.7f }, { pigment, 0.3f }, { form, 0.65f }, { speed, 0.3f },
            { scale, 2 }, { spread, 3.0f }, { tone, 0.45f }, { excite, 0.35f }, { ring, 2.5f }, { bright, 0.1f }, { drift, 0.6f },
            { att, 5.0f }, { cutoff, 2500.0f }, { mix, 0.6f }, { room, 0.9f } } },
    };
    return presets;
}
}
