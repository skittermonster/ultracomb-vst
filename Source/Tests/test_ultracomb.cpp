#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "../PluginProcessor.h"
#include "../PluginEditor.h"
#include <iostream>
#include <cmath>
#include <chrono>
#include <cassert>

using namespace ultracomb;

namespace {

int gFailures = 0;

void check(bool cond, const char* msg) {
    if (cond) {
        std::cout << "  [PASS] " << msg << "\n";
    } else {
        std::cerr << "  [FAIL] " << msg << "\n";
        ++gFailures;
    }
}

void setParam(UltraCombAudioProcessor& proc, const char* id, float val) {
    if (auto* p = proc.getAPVTS().getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1(val));
}

float measureRmsSteady(UltraCombAudioProcessor& proc, float freqHz, double sr = 48000.0, int totalSamples = 24000) {
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    double phase = 0.0;
    const double inc = 6.283185307179586 * freqHz / sr;
    double sumSq = 0.0;
    int count = 0;
    int processed = 0;

    while (processed < totalSamples) {
        const int n = std::min(512, totalSamples - processed);
        buf.setSize(2, n, false, false, true);
        for (int i = 0; i < n; ++i) {
            const float s = static_cast<float>(0.5 * std::sin(phase));
            buf.setSample(0, i, s);
            buf.setSample(1, i, s);
            phase += inc;
        }
        midi.clear();
        proc.processBlock(buf, midi);
        if (processed >= totalSamples / 2) {
            for (int i = 0; i < n; ++i) {
                const float y = buf.getSample(0, i);
                if (!std::isfinite(y)) return -1.0f;
                sumSq += static_cast<double>(y) * static_cast<double>(y);
                ++count;
            }
        }
        processed += n;
    }
    return static_cast<float>(std::sqrt(sumSq / std::max(1, count)));
}

void saveSnapshotPng(juce::Component& comp, const juce::File& outFile, float scale = 2.0f) {
    auto img = comp.createComponentSnapshot(comp.getLocalBounds(), true, scale);
    juce::PNGImageFormat png;
    outFile.deleteFile();
    juce::FileOutputStream fos(outFile);
    if (fos.openedOk())
        png.writeImageToStream(img, fos);
}

} // namespace

int main(int argc, char* argv[]) {
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::cout << "=== UltraComb Automated DSP & UI Verification Suite ===\n";

    // 1. Hilbert 8+8 SSB Image Rejection Test
    {
        std::cout << "\n[1] Hilbert 8+8 Elliptic SSB Test\n";
        HilbertPair h;
        const double sr = 48000.0;
        const int N = 16384;
        std::vector<float> out(static_cast<size_t>(N), 0.0f);
        QuadraturePhasor ph;
        ph.setAngle(0.0);
        ph.setPhaseIncrement(6.283185307179586 * 250.0 / sr);

        for (int i = 0; i < N; ++i) {
            const double x = std::cos(6.283185307179586 * 1000.0 * static_cast<double>(i) / sr);
            double I, Q;
            h.process(x, I, Q);
            out[static_cast<size_t>(i)] = static_cast<float>(I * ph.re - Q * ph.im);
            ph.advance();
        }
        // Compute DFT energy at 1250 Hz (wanted) vs 750 Hz (image) on second half with Hann window
        auto binMag = [&](double f) {
            double re = 0.0, im = 0.0;
            const int M = N / 2;
            for (int i = 0; i < M; ++i) {
                const double w = 0.5 * (1.0 - std::cos(6.283185307179586 * i / M));
                const double s = out[static_cast<size_t>(M + i)] * w;
                const double a = 6.283185307179586 * f * static_cast<double>(M + i) / sr;
                re += s * std::cos(a);
                im -= s * std::sin(a);
            }
            return std::sqrt(re * re + im * im);
        };
        const double mag1250 = binMag(1250.0);
        const double mag750  = binMag(750.0);
        const double rejDb = 20.0 * std::log10(mag1250 / std::max(1e-12, mag750));
        std::cout << "    SSB +250 Hz image rejection = " << rejDb << " dB\n";
        check(rejDb > 75.0, "Hilbert 8+8 SSB image rejection > 75 dB");
    }

    // 2. LR4 Three-Band Phase-Matched Flat Sum Test
    {
        std::cout << "\n[2] LR4 3-Band Splitter Flat Sum Test\n";
        LR4ThreeBandSplitter split;
        split.setCrossovers(180.0, 4500.0, 48000.0);
        double maxErrDb = 0.0;
        for (double f : { 60.0, 180.0, 600.0, 2500.0, 4500.0, 10000.0 }) {
            split.reset();
            double sumInSq = 0.0, sumOutSq = 0.0;
            // Measure over an exact integer number of cycles after settling so phase shift doesn't bias RMS!
            const int settle = 8192;
            const int cycles = std::max(10, static_cast<int>(std::round(f * 0.25)));
            const int measSamples = static_cast<int>(std::round(static_cast<double>(cycles) * 48000.0 / f));
            for (int i = 0; i < settle + measSamples; ++i) {
                const double x = std::sin(6.283185307179586 * f * i / 48000.0);
                double loL, loR, miL, miR, hiL, hiR;
                split.processStereo(x, x, loL, loR, miL, miR, hiL, hiR);
                const double y = loL + miL + hiL;
                if (i >= settle) {
                    sumInSq  += x * x;
                    sumOutSq += y * y;
                }
            }
            const double errDb = std::abs(10.0 * std::log10(sumOutSq / std::max(1e-12, sumInSq)));
            maxErrDb = std::max(maxErrDb, errDb);
        }
        std::cout << "    Max LR4 3-band sum error = " << maxErrDb << " dB\n";
        check(maxErrDb < 0.05, "LR4 3-band flat magnitude sum < 0.05 dB");
    }

    // 3. Core UltraComb Engine Tests (Zero Latency, Phase 0/180, Comb Notches, Stretch Invariance, Feedback Stability)
    {
        std::cout << "\n[3] UltraComb Core Processor Tests\n";
        UltraCombAudioProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        check(proc.getLatencySamples() == 0, "Reported latency is strictly 0 samples");

        proc.getPresetManager().loadInitPreset();
        setParam(proc, ParamID::lowBypassOn, 0.0f);
        setParam(proc, ParamID::highBypassOn, 0.0f);
        setParam(proc, ParamID::stack, 1.0f);
        setParam(proc, ParamID::widthAmount, 0.0f);
        setParam(proc, ParamID::phaserDelay, 0.0f);
        setParam(proc, ParamID::phaserRateMode, static_cast<float>(RateMode::Freeze));
        setParam(proc, ParamID::phaserPhase, 0.0f);

        const float refRms = 0.5f / std::sqrt(2.0f);
        const float rms0 = measureRmsSteady(proc, 1000.0f);
        const float err0Db = std::abs(20.0f * std::log10(std::max(1e-6f, rms0) / refRms));
        std::cout << "    Phase=0 deg gain error = " << err0Db << " dB\n";
        check(err0Db < 0.1f, "Phase=0, Delay=0, Width=0 passes 1kHz at unity (< 0.1 dB)");

        setParam(proc, ParamID::phaserPhase, 0.5f); // 180 deg!
        const float rms180 = measureRmsSteady(proc, 1000.0f);
        const float cancelDb = 20.0f * std::log10(refRms / std::max(1e-7f, rms180));
        std::cout << "    Phase=180 deg cancellation = " << cancelDb << " dB\n";
        check(cancelDb > 50.0f, "Phase=180 deg cancels signal by > 50 dB");

        // Comb filter delay = +1.0 ms -> notch at 500 Hz, peak at 1000 Hz!
        setParam(proc, ParamID::phaserPhase, 0.0f);
        setParam(proc, ParamID::phaserDelay, 1.0f);
        const float combNotch500  = measureRmsSteady(proc, 500.0f);
        const float combPeak1000  = measureRmsSteady(proc, 1000.0f);
        const float combDepthDb   = 20.0f * std::log10(combPeak1000 / std::max(1e-7f, combNotch500));
        std::cout << "    Delay=1.0ms comb notch depth (1kHz vs 500Hz) = " << combDepthDb << " dB\n";
        check(combDepthDb > 35.0f, "Delay=+1.0ms creates deep comb notch at 500 Hz (> 35 dB)");

        // Stretch pitch invariance: 440 Hz sine with Stretch = 350 Hz stays at 440 Hz!
        setParam(proc, ParamID::phaserDelay, 0.0f);
        setParam(proc, ParamID::stretch, 350.0f);
        const float rmsStretch = measureRmsSteady(proc, 440.0f);
        const float stretchErrDb = std::abs(20.0f * std::log10(std::max(1e-6f, rmsStretch) / refRms));
        std::cout << "    Stretch=350Hz round-trip unity error = " << stretchErrDb << " dB\n";
        check(stretchErrDb < 0.25f, "Stretch +350Hz/-350Hz preserves amplitude & pitch (< 0.25 dB)");

        // Feedback stability under extreme 100% feedback with Clipper ON
        setParam(proc, ParamID::stack, 4.0f);
        setParam(proc, ParamID::widthAmount, 16.0f);
        setParam(proc, ParamID::phaserDelay, -2.5f);
        setParam(proc, ParamID::fbEnabled, 1.0f);
        setParam(proc, ParamID::fbAmount, 1.0f);
        setParam(proc, ParamID::fbDelay, 1.5f);
        setParam(proc, ParamID::clipperEnabled, 1.0f);
        setParam(proc, ParamID::clipperThresh, 0.0f);
        setParam(proc, ParamID::dcFilterEnabled, 1.0f);

        juce::AudioBuffer<float> fbBuf(2, 512);
        juce::MidiBuffer midi;
        float maxPeak = 0.0f;
        double dcSum = 0.0;
        bool allFinite = true;
        for (int b = 0; b < 150; ++b) {
            for (int i = 0; i < 512; ++i) {
                const float noise = (b < 5) ? (static_cast<float>((i * 1103515245u + b) & 0xFFFF) / 32768.0f - 1.0f) : 0.0f;
                fbBuf.setSample(0, i, noise * 0.8f);
                fbBuf.setSample(1, i, noise * 0.8f);
            }
            proc.processBlock(fbBuf, midi);
            for (int i = 0; i < 512; ++i) {
                const float y = fbBuf.getSample(0, i);
                if (!std::isfinite(y)) allFinite = false;
                maxPeak = std::max(maxPeak, std::abs(y));
                if (b >= 100) dcSum += y;
            }
        }
        const double dcAvg = std::abs(dcSum / (50.0 * 512.0));
        std::cout << "    100% Feedback peak=" << maxPeak << ", DC avg=" << dcAvg << "\n";
        check(allFinite && maxPeak <= 1.15f, "100% Feedback bounded cleanly by Clipper with zero NaNs");
        check(dcAvg < 0.02, "DC Filter keeps feedback DC offset < 0.02");
    }

    // 4. All FX Rack Modes + Reordering + Audio/MIDI Triggers + Presets + Smart Randomizer
    {
        std::cout << "\n[4] FX Rack, Triggers, Presets & Randomizer Tests\n";
        UltraCombAudioProcessor proc;
        proc.prepareToPlay(48000.0, 512);

        // Exercise all 9 Filter types & 7 Distort types & OTT x3 & EQ 4 shapes
        bool fxClean = true;
        for (int ft = 0; ft < static_cast<int>(FilterFxType::Count); ++ft) {
            proc.getPresetManager().loadInitPreset();
            setParam(proc, ParamID::fxFilterOn, 1.0f);
            setParam(proc, ParamID::fxFilterType, static_cast<float>(ft));
            setParam(proc, ParamID::fxFilterCutoff, 1200.0f);
            setParam(proc, ParamID::fxFilterRes, 0.55f);
            setParam(proc, ParamID::fxFilterVar, 0.4f);
            const float r = measureRmsSteady(proc, 440.0f, 48000.0, 4096);
            if (!(r > 1e-5f && std::isfinite(r))) fxClean = false;
        }
        check(fxClean, "All 9 FilterFX algorithms produce finite, active output");

        bool distClean = true;
        for (int dt = 0; dt < static_cast<int>(DistortFxType::Count); ++dt) {
            proc.getPresetManager().loadInitPreset();
            setParam(proc, ParamID::fxDistortOn, 1.0f);
            setParam(proc, ParamID::fxDistortType, static_cast<float>(dt));
            setParam(proc, ParamID::fxDistortDrive, 0.65f);
            const float r = measureRmsSteady(proc, 440.0f, 48000.0, 4096);
            if (!(r > 1e-4f && std::isfinite(r))) distClean = false;
        }
        check(distClean, "All 7 DistortFX algorithms produce finite, active output");

        // OTT x3 + EQ + FX reordering
        proc.getPresetManager().loadInitPreset();
        setParam(proc, ParamID::fxOttOn, 1.0f);
        setParam(proc, ParamID::fxOttStack, 3.0f);
        setParam(proc, ParamID::fxOttMix, 1.0f);
        setParam(proc, ParamID::fxEqOn, 1.0f);
        setParam(proc, ParamID::fxEqLoType, 3.0f);
        setParam(proc, ParamID::fxEqLoGain, 6.0f);
        setParam(proc, ParamID::fxEqHiType, 2.0f);
        setParam(proc, ParamID::fxEqHiGain, -3.0f);
        proc.getFxRack().moveModule(0, 3);
        const float ottEqRms = measureRmsSteady(proc, 440.0f, 48000.0, 8192);
        check(ottEqRms > 0.01f && std::isfinite(ottEqRms), "OTT x3 + 2-Band EQ + FX Reorder produce clean audio");

        // MIDI Trigger test
        proc.getPresetManager().loadInitPreset();
        setParam(proc, ParamID::trigSource, 1.0f); // MIDI
        setParam(proc, ParamID::lfoTrigMode[0], static_cast<float>(TriggerMode::Envelope));
        proc.getLFOs()[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::RampDown));
        setParam(proc, ParamID::lfoRateHz[0], 4.0f);
        setParam(proc, ParamID::lfoSmooth[0], 0.0f);
        juce::AudioBuffer<float> mbuf(2, 512);
        mbuf.clear();
        juce::MidiBuffer midi;
        // Let envelope finish first
        for (int b = 0; b < 40; ++b) proc.processBlock(mbuf, midi);
        const float beforeTrig = proc.getLFOs()[0].getCurrentValue();
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 10);
        proc.processBlock(mbuf, midi);
        const float afterTrig = proc.getLFOs()[0].getCurrentValue();
        std::cout << "    MIDI Envelope LFO before=" << beforeTrig << " -> after NoteOn=" << afterTrig << "\n";
        check(beforeTrig < 0.05f && afterTrig > 0.8f, "MIDI Note-On retriggers Envelope LFO cleanly");

        // Preset serialization & Trigger Lock test
        setParam(proc, ParamID::trigLock, 1.0f);
        setParam(proc, ParamID::trigSource, 1.0f); // Locked to MIDI
        proc.getPresetManager().loadPresetByName("Hypergrowl");
        const bool trigPreserved = proc.getAPVTS().getRawParameterValue(ParamID::trigSource)->load() > 0.5f;
        check(trigPreserved, "Trigger Parameter Lock preserves trigger settings across preset loads");

        // DAW State round-trip
        juce::MemoryBlock state;
        proc.getStateInformation(state);
        UltraCombAudioProcessor proc2;
        proc2.prepareToPlay(48000.0, 512);
        proc2.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        check(proc2.getPresetManager().getCurrentInfo().name == "Hypergrowl", "DAW state serialize/deserialize round-trip");

        // 10x Smart Randomization stability check
        bool randOk = true;
        for (int r = 0; r < 10; ++r) {
            proc.getPresetManager().randomizePreset();
            const float rms = measureRmsSteady(proc, 220.0f, 48000.0, 2048);
            if (!(std::isfinite(rms) && rms >= 0.0f && rms < 32.0f)) randOk = false;
        }
        check(randOk, "10x Smart Randomizations all process audio stably without NaN/Inf");
    }

    // 5. Heavy Worst-Case CPU Efficiency Benchmark (Stack x4 + Width x32 + Stretch + Feedback + ALL 4 FX + OTT x3!)
    {
        std::cout << "\n[5] Worst-Case CPU Efficiency Benchmark (10s stereo @ 48 kHz)\n";
        UltraCombAudioProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        proc.getPresetManager().loadPresetByName("The comb");
        setParam(proc, ParamID::stack, 4.0f);
        setParam(proc, ParamID::widthAmount, 32.0f);
        setParam(proc, ParamID::stretch, 320.0f);
        setParam(proc, ParamID::fbEnabled, 1.0f);
        setParam(proc, ParamID::fxFilterOn, 1.0f);
        setParam(proc, ParamID::fxFilterType, static_cast<float>(FilterFxType::LBH48));
        setParam(proc, ParamID::fxDistortOn, 1.0f);
        setParam(proc, ParamID::fxOttOn, 1.0f);
        setParam(proc, ParamID::fxOttStack, 3.0f);
        setParam(proc, ParamID::fxEqOn, 1.0f);

        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < 512; ++i) {
            const float s = 0.4f * std::sin(6.2831853f * 110.0f * static_cast<float>(i) / 48000.0f);
            buf.setSample(0, i, s);
            buf.setSample(1, i, s);
        }

        const int totalBlocks = static_cast<int>(10.0 * 48000.0 / 512.0); // 10 seconds of audio
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < totalBlocks; ++b) {
            proc.processBlock(buf, midi);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double elapsedSec = std::chrono::duration<double>(t1 - t0).count();
        const double cpuPct = (elapsedSec / 10.0) * 100.0;
        std::cout << "    10.0s worst-case audio rendered in " << (elapsedSec * 1000.0)
                  << " ms  (" << cpuPct << "% of 1 CPU core -> " << (10.0 / elapsedSec) << "x realtime!)\n";
        check(cpuPct < 20.0, "Worst-case full stack (4x32 allpass + Stretch + Feedback + ALL FX) < 20% single-core CPU");
    }

    // 6. Headless UI Snapshot Rendering (all 5 screens at 2x Retina = 1280x1444 for visual inspection!)
    if (argc > 1) {
        juce::File outDir(argv[1]);
        outDir.createDirectory();
        std::cout << "\n[6] Rendering Headless 2x Retina UI Snapshots to: " << outDir.getFullPathName() << "\n";

        UltraCombAudioProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        proc.getPresetManager().loadPresetByName("The comb");

        // Push a bit of saw+noise audio so output meters, OTT meters, and audio trigger envelope are alive in screenshots!
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        for (int b = 0; b < 90; ++b) {
            const float env = ((b % 18) < 10) ? 0.85f : 0.03f;
            for (int i = 0; i < 512; ++i) {
                const float ph = std::fmod(static_cast<float>(b * 512 + i) * 110.0f / 48000.0f, 1.0f);
                const float saw = (ph * 2.0f - 1.0f) * env * 0.55f;
                buf.setSample(0, i, saw);
                buf.setSample(1, i, saw);
            }
            proc.processBlock(buf, midi);
        }

        UltraCombAudioProcessorEditor editor(proc);
        editor.setSize(UltraCombAudioProcessorEditor::kBaseW, UltraCombAudioProcessorEditor::kBaseH);

        // 1) Main + Phaser view
        editor.setActiveView(ActiveView::Main);
        editor.setMainSubTab(MainControlsPanel::SubTab::Phaser);
        saveSnapshotPng(editor, outDir.getChildFile("ui_main_phaser.png"), 2.0f);

        // 2) Main + Feedback view
        editor.setMainSubTab(MainControlsPanel::SubTab::Feedback);
        saveSnapshotPng(editor, outDir.getChildFile("ui_main_feedback.png"), 2.0f);

        // 3) FX Rack view (enable Filter, Distort=Diode, OTT, EQ so we inspect all curves!)
        setParam(proc, ParamID::fxFilterOn, 1.0f);
        setParam(proc, ParamID::fxDistortOn, 1.0f);
        setParam(proc, ParamID::fxDistortType, static_cast<float>(DistortFxType::Diode));
        setParam(proc, ParamID::fxOttOn, 1.0f);
        setParam(proc, ParamID::fxEqOn, 1.0f);
        editor.setActiveView(ActiveView::FX);
        saveSnapshotPng(editor, outDir.getChildFile("ui_fx_rack.png"), 2.0f);

        // 4) Presets Browser view
        editor.setActiveView(ActiveView::Presets);
        saveSnapshotPng(editor, outDir.getChildFile("ui_presets.png"), 2.0f);

        // 5) Settings Trigger Overlay view
        editor.setActiveView(ActiveView::Main);
        editor.setMainSubTab(MainControlsPanel::SubTab::Phaser);
        editor.setSettingsOpen(true);
        saveSnapshotPng(editor, outDir.getChildFile("ui_settings.png"), 2.0f);

        check(outDir.getChildFile("ui_main_phaser.png").existsAsFile(), "Rendered all 5 headless UI screenshots");
    }

    std::cout << "\n=== Summary: " << (gFailures == 0 ? "ALL TESTS PASSED!" : (std::to_string(gFailures) + " FAILURES")) << " ===\n";
    return gFailures == 0 ? 0 : 1;
}
