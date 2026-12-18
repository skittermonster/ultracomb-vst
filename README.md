# UltraComb

A **zero-latency** dynamic barberpole phaser, allpass disperser, and hybrid comb-filter VST3 / AU / Standalone audio plugin written in modern C++20 and JUCE 8.

> **Note:** This is an independent, clean-room, open-source C++/JUCE implementation inspired by hybrid frequency-shifter / allpass-disperser comb-filtering architectures and sound-design workflows. It is not affiliated with or endorsed by Xynth Audio or Au5, and contains 100% original code and vector UI assets.

![UltraComb Main View](docs/ui_main_phaser.png)

## Key Features & DSP Architecture

### Zero-Latency Hybrid Comb & Barberpole Phaser Core
- **8+8 Elliptic IIR Hilbert Phase-Differencing Network** (double-precision state): achieves **81.9 dB SSB image rejection** (`±0.0095°` phase accuracy from 12 Hz to 24 kHz @ 48 kHz) at **strictly 0 samples of latency**, paired with a matched in-phase branch on the parallel dry path for exact phase coherence (**131 dB** cancellation at 180°).
- **32-Stage Cytomic TPT SVF Allpass Disperser (`WIDTH`)**: unconditionally stable under rapid audio/LFO modulation, with interactive **Frequency + Pinch (Q)** curve display and **0–32 stages** (hold `Shift` while dragging for smooth fractional stage crossfading).
- **Signed Channel Delay (`DELAY`, -20 ms to +20 ms)**: Hermite 4-point cubic fractional delay — positive values delay the wet path, negative values delay the dry path to create hyperbolic converging/diverging comb interference patterns against the allpass group delay.
- **Frequency-Reshifting (`STRETCH`, 0 – 1000 Hz)**: SSB-shifts the signal up before UltraComb processing and shifts back down by the exact same offset afterward (`< 0.005 dB` round-trip gain error), warping harmonic comb spacing without altering pitch.
- **4x Series Stack (`STACK`, x0 – x4)**: cascades up to 4 identical UltraComb stages for hyper-articulate notches (`x0` cleanly bypasses the core so you can use the FX rack standalone).
- **Feedback & Utility Engine**: toggleable feedback loop with interactive X-Y pad (`Amount` with automatic RMS gain compensation, `Delay` `0.1–50 ms`, `+`/`-` polarity), hard **Clipper** with live stereo metering & adjustable threshold, and **DC Filter** (`7 Hz`).
- **Phase-Coherent 4th-Order Linkwitz-Riley (LR4) Side-Band Bypass**: independently bypass low and/or high frequency ranges with draggable crossover dividers on the live waterfall spectrogram (`8.2e-14 dB` flat sum error). Right-click either bypass button to also route that band around the post-FX rack.

### Reorderable 4-Module Post-FX Rack
Drag any module by its left grip handle to reorder the series processing chain live:
- **FILTER**: 9 algorithms (`L/B/H 12`, `L/B/H 24`, `L/B/H 48`, `Scream`, `Bandreject`, `Comb+`, `Comb-`, `Phaser+`, `Phaser-`) with context-aware 3rd knob (`Morph` / `Scream` / `Width` / `Damp` / `Spread`) and live magnitude response curve.
- **DISTORT**: 7 waveshaping modes (`Soft Clip`, `Tube`, `Hard Clip`, `Diode`, `Wave Folder`, `Beef`, `Scrimbly`) with zero-latency 2x oversampling, automatic gain compensation, and live transfer curve display.
- **OTT**: classic 3-band (`88.3 Hz` / `2500 Hz` phase-matched LR4) upward/downward multiband compressor with interactive per-band threshold meters, `Drive`, `Up`, `Down`, `Time`, `Stack` (`x1`–`x3`), and `Mix`.
- **EQ**: 2-band (`Lo` / `Hi`) equalizer with interactive dual-node response graph (scroll-wheel adjusts `Q`) and 4 shapes per band (`Cut 12`, `Cut 24`, `Shelf`, `Bell`).

### Modulation, Triggers & Presets
- **4 Sample-Accurate Breakpoint LFOs**: double-buffered lock-free 2048-point wavetable evaluation, interactive anchor & segment tension editing, configurable grid snap (`Shift`/`Alt` to unsnap), 10 built-in curve presets, `Sync` / `Retrigger` / `Envelope` modes, `Hertz` / `Tempo` / `Dotted` / `Triplet`, `Offset`, and `Smooth` slew.
- **4 Assignable Macros**: drag from any Macro or LFO tab directly onto any modulatable parameter (including Macros and other LFOs' rates!). Hover mini pie-badges for exact depth, drag vertically to adjust bipolar depth, double-click to remove, right-click Macros to rename.
- **Audio Transient & MIDI Note-On Triggering**: floating Settings popover with real-time scrolling audio envelope trace, draggable threshold line, transient markers, MIDI activity indicator, and **Parameter Lock**.
- **20 Factory Presets + User Preset Browser + Smart Randomization + Undo/Redo**: JSON preset storage (`~/Library/Audio/Presets/UltraComb`), live search/sorting, editable Artist/Desc metadata, and musical Smart Randomizer.

| Feedback & Utility | Reorderable FX Rack |
| :---: | :---: |
| ![Feedback](docs/ui_main_feedback.png) | ![FX Rack](docs/ui_fx_rack.png) |

| Preset Browser | Settings -> Audio/MIDI Trigger |
| :---: | :---: |
| ![Presets](docs/ui_presets.png) | ![Settings](docs/ui_settings.png) |

## Verified DSP & Efficiency Benchmarks

Measured via `./build/test_ultracomb` on Apple Silicon (`Release`, `-O3`, 48 kHz stereo):

| Verification Check | Measured Result |
| --- | --- |
| Reported DAW Latency | **0 samples** |
| 8+8 Elliptic Hilbert SSB Image Rejection (+250 Hz) | **81.91 dB** |
| LR4 3-Band Splitter Flat Sum Error (60 Hz – 10 kHz) | **8.2 × 10⁻¹⁴ dB** |
| Parallel Dry/Wet Phase=0° Unity Error | **0.0038 dB** |
| Parallel Dry/Wet Phase=180° Cancellation | **130.97 dB** |
| Comb Delay (+1.0 ms) Notch Depth | **116.49 dB** |
| Stretch (+350 Hz / -350 Hz) Round-Trip Error | **0.0049 dB** |
| Worst-Case Full-Load CPU (4x Stack × 32 Allpass + Stretch + Feedback + L/B/H 48 + Distort 2x OS + OTT x3 + EQ + 4 LFOs) | **6.95% of 1 core (14.4x realtime)** |

## Building from Source

Requires CMake 3.22+ and a C++20 compiler (Xcode / Clang on macOS, MSVC on Windows, GCC/Clang on Linux). JUCE 8.0.4 is fetched automatically via CMake `FetchContent`.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Run the automated DSP & benchmark test suite:
```bash
./build/test_ultracomb
```

### Installing on macOS
```bash
cp -R build/UltraComb_artefacts/Release/VST3/UltraComb.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R build/UltraComb_artefacts/Release/AU/UltraComb.component ~/Library/Audio/Plug-Ins/Components/
```

## License

MIT License — see [LICENSE](LICENSE).
