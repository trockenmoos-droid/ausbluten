# Changelog

## 1.0.0 – 2026-12-09
- First version: generative synth, ink bleeding into wet paper
- Living sheet: Gray-Scott reaction-diffusion with paper wetness, wandering wet patches, soaked-in stains and a drawing that keeps seeping pigment
- Controls: Nässe, Saugfähigkeit, Pigment, Form (drops / corals / fibres / labyrinth / waves), Tempo, freeze, reset
- Drops by click, trails by dragging, clear water by Shift/right-click, one drop per MIDI note (optional)
- Bank of 24 bands: oscillator (loudness from ink) + resonator (struck by growth fronts), stereo from where the ink sits
- MIDI root and gate, drone mode, 11 scales incl. harmonic series and held chord, glide, drift
- Filter, reverb, output limiter
- 6 scanned ink drawings by Christoph Campregher + 4 drawings generated in code; own images (stored in the project)
- The project stores the sheet as it was and continues from there
- Simulation on its own thread (never the audio thread), self-limited CPU, resolution grob / mittel / fein
- 20 presets by trockenmoos
- Builds for Windows, macOS (Apple Silicon + Intel, built on macOS 26) and Linux
