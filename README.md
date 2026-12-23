# AUSBLUTEN

**A generative synth: ink bleeding into wet paper.**
VST3 / AU / Standalone · Windows · macOS · Linux · JUCE 8 · C++17 · by trockenmoos

*Ausbluten* is what ink does on wet paper: it runs, feathers into the fibres and leaves dark
tide marks where it stops. In AUSBLUTEN, an ink drawing is laid on a wet sheet and starts to bleed.
A reaction-diffusion simulation (Gray-Scott, extended with paper wetness and soaked-in stains)
slowly changes the drawing, and a bank of 24 oscillators and resonators listens to the sheet as it changes.
It never sounds the same twice. It is closer to a living thing than to a synth.

![AUSBLUTEN](docs/screenshot.jpg)

![“Moorauge”: a scan bleeding out](docs/screenshot-moorauge.jpg)

## How the sheet sounds

The sheet is cut into 24 horizontal bands, bottom = low, top = high. Each band has one voice:

| on the sheet | in the sound |
|---|---|
| amount of ink in the band | loudness (and brightness) of the band's oscillator |
| growth fronts, ink moving in the band | the band's resonator is struck: small grains, like ink creeping into fibres |
| where the ink sits, left or right | stereo position |
| wet paper | ink runs, dilutes into lighter washes |
| dry paper | ink stops; the stain stays |

MIDI sets the root (the lowest held note) and the gate. In **Drone** mode it sounds without MIDI;
a played note then sets a new root. Each MIDI note can also drop ink onto the sheet: high notes near the top, low notes near the bottom.

## Features (v1.0)

- **Paper:** *Nässe* (wetness: how fast and far the ink runs), *Saugfähigkeit* (absorbency: how strongly the
  pattern is slowed down and fixed), *Pigment* (density, contrast, how much new ink keeps arriving),
  *Form* (drops → corals → fibres → labyrinth → waves), *Tempo*, *Einfrieren* (freeze), *Zurücksetzen* (back to the drawing)
- **Drops:** click into the sheet for a drop of ink, drag for a trail, Shift- or right-click for clear water
  (it lifts stains); optionally one drop per MIDI note
- **Drawings:** 6 ink drawings by Christoph Campregher (scans), 4 drawings generated in code, your own pictures
  (PNG / JPG / GIF, button or drag & drop; stored inside your project)
- **Tuning:** 11 scales incl. harmonic series and *Akkord* (the held notes become the bank's scale), range 1–6 octaves, glide
- **Sound:** *Ton/Resonanz* (sustained oscillators ↔ struck resonators), excitation (also mod wheel), ring time, brightness, drift,
  attack / release, filter, reverb, output with a soft safety limiter
- The project stores the sheet *as it was*: reopening a project continues where the ink was
- 20 presets “by trockenmoos”, version number in the interface
- **CPU:** the simulation runs on its own low-priority thread, never on the audio thread, and limits itself to
  about 40 % of one core. Resolution *grob / mittel / fein* (72×96, 120×160, 180×240 cells)

## Install (pre-built)

Download the ZIP for your system from the **Actions** artifacts or the **Releases** page (built automatically by GitHub Actions).

| System | Copy | to |
|---|---|---|
| Windows | `AUSBLUTEN.vst3` | `C:\Program Files\Common Files\VST3\` |
| macOS | `AUSBLUTEN.vst3` | `/Library/Audio/Plug-Ins/VST3/` |
| macOS (Logic, GarageBand) | `AUSBLUTEN.component` | `/Library/Audio/Plug-Ins/Components/` |
| Linux | `AUSBLUTEN.vst3` | `~/.vst3/` |

Rescan plug-ins in your DAW. AUSBLUTEN appears under *trockenmoos → AUSBLUTEN* (instrument).

**macOS:** the builds are ad-hoc signed, not notarised. If macOS refuses to load the plug-in, run once:

```bash
xattr -cr /Library/Audio/Plug-Ins/VST3/AUSBLUTEN.vst3
xattr -cr /Library/Audio/Plug-Ins/Components/AUSBLUTEN.component
```

## Build from source

CMake ≥ 3.22 and a C++17 compiler. JUCE 8.0.15 is fetched automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Ausbluten_VST3
```

Offline tests (all presets, every form, freeze/drops/resolutions, state round trip, simulation thread, GUI snapshots):
`-DAUSBLUTEN_BUILD_TESTS=ON`, then run `AusblutenTests <outDir>` and `AusblutenHostCheck AUSBLUTEN.vst3`.

### Adding scans

Put scans into `assets/sheets/` (PNG/JPG) and rebuild: each file becomes a drawing in the menu.
A leading `NN_` in the file name sets the order and is not shown.

## Credits

Concept, ink drawings, sound design and testing: **Christoph Campregher (trockenmoos)**.
The code was written entirely by Claude (Anthropic) from Christoph's concept, an openly declared AI collaboration.
Built with JUCE. Free plug-in.

The ink drawings in `assets/sheets/` are © Christoph Campregher.

## Licence

AUSBLUTEN is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General Public License, version 3**, as published by the Free Software Foundation. See [LICENSE](LICENSE) for the full text.

The plugin is built with [JUCE](https://juce.com), used here under the AGPLv3 arm of its dual licence, together with the Steinberg VST3 SDK that ships with JUCE. Choosing AGPLv3 is what keeps those licences compatible, and it is why the complete source is published here.

It comes with no warranty.
