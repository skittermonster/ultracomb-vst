#pragma once
#include "../Parameters/ParamIDs.h"
#include <juce_core/juce_core.h>
#include <array>
#include <vector>
#include <atomic>

namespace ultracomb {

struct LFOPoint {
    float x = 0.0f;       // 0.0 .. 1.0 (sorted ascending)
    float y = 0.5f;       // 0.0 .. 1.0 (0 = bottom, 1 = top)
    float tension = 0.0f; // -1.0 .. +1.0 (tension of segment FROM this point to the next point)
};

// Evaluates a piecewise curve of LFOPoints cleanly at any phase in [0, 1]
inline float evaluateLFOCurve(const std::vector<LFOPoint>& pts, float phase) noexcept {
    if (pts.empty()) return 0.5f;
    if (pts.size() == 1) return pts[0].y;
    phase = std::clamp(phase, 0.0f, 1.0f);

    // Find segment [i, i+1]
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const auto& a = pts[i];
        const auto& b = pts[i + 1];
        if (phase <= b.x || i + 2 == pts.size()) {
            const float dx = b.x - a.x;
            if (dx <= 1e-6f) return b.y;
            const float t = std::clamp((phase - a.x) / dx, 0.0f, 1.0f);
            // Smooth exponential tension curve: tension=0 -> linear, >0 -> bow up/convex, <0 -> bow down/concave
            float shaped = t;
            const float ten = std::clamp(a.tension, -0.99f, 0.99f);
            if (std::abs(ten) > 1e-4f) {
                const float k = std::exp(ten * 2.8f);
                if (ten > 0.0f) {
                    shaped = 1.0f - std::pow(1.0f - t, k);
                } else {
                    shaped = std::pow(t, 1.0f / k);
                }
            }
            return a.y + (b.y - a.y) * shaped;
        }
    }
    return pts.back().y;
}

enum class LFOCurvePreset : int {
    Sine = 0,
    RampDown,
    RampUp,
    Triangle,
    Square,
    Pluck,
    HalfSine,
    Bump,
    DoublePeak,
    RandomSteps
};

std::vector<LFOPoint> makeLFOCurvePreset(LFOCurvePreset preset);

// Lock-free single LFO channel with double-buffered 2048-point wavetable for O(1) audio-thread lookup
class CustomLFO {
public:
    static constexpr int kTableSize = 2048;

    CustomLFO();

    void prepare(double sampleRate);
    void reset();

    // UI thread edits points & calls bakeTable() -> atomically publishes new wavetable!
    void setPoints(const std::vector<LFOPoint>& newPts);
    std::vector<LFOPoint> getPoints() const;
    int  getGridDivisions() const noexcept { return gridDivs.load(std::memory_order_relaxed); }
    void setGridDivisions(int divs) noexcept { gridDivs.store(juce::jlimit(0, 16, divs), std::memory_order_relaxed); }

    // Trigger from Audio Transient or MIDI Note-On
    void trigger() noexcept {
        triggeredPhase = 0.0;
        envelopeDone = false;
    }

    // Advance one sample and return output in [0, 1]
    float processSample(double rateHz, double cyclesPerBeat, RateMode rateMode,
                        TriggerMode trigMode, float offset, float smooth,
                        double bpm, bool isPlaying, double ppqPos, double sr) noexcept;

    float getCurrentPhase() const noexcept { return uiPhase.load(std::memory_order_relaxed); }
    float getCurrentValue() const noexcept { return uiValue.load(std::memory_order_relaxed); }

    juce::var toVar() const;
    void fromVar(const juce::var& v);

private:
    void bakeTableLocked();

    mutable juce::CriticalSection pointLock;
    std::vector<LFOPoint> points;

    std::array<std::array<float, kTableSize + 1>, 2> tables;
    std::atomic<int> activeTableIdx { 0 };
    std::atomic<int> gridDivs { 8 };

    double sampleRate = 48000.0;
    double freePhase = 0.0;
    double triggeredPhase = 0.0;
    bool   envelopeDone = false;
    double smoothedVal = 0.5;

    std::atomic<float> uiPhase { 0.0f };
    std::atomic<float> uiValue { 0.5f };
};

// Audio transient detector + MIDI trigger manager (Settings -> Trigger overlay)
class TriggerEngine {
public:
    static constexpr int kHistorySize = 256;

    struct HistoryPoint {
        float env = 0.0f;
        bool  triggered = false;
    };

    void prepare(double sr);
    void reset();

    // Process one stereo input sample in Audio mode; returns true on rising transient edge
    bool processAudioSample(float inL, float inR, float gainDb, float attackMs, float releaseMs, float threshold) noexcept;

    // Notify MIDI trigger for visualization
    void notifyMidiTrigger() noexcept {
        midiPulseCounter = static_cast<int>(sampleRate * 0.08);
    }

    bool isMidiActive() const noexcept { return midiPulseCounter > 0; }

    // Copy scrolling history for Settings UI waveform
    void copyHistory(std::array<HistoryPoint, kHistorySize>& dest) const noexcept;

private:
    double sampleRate = 48000.0;
    double envState = 0.0;
    bool   aboveThreshold = false;
    int    retriggerCooldown = 0;
    int    midiPulseCounter = 0;

    // Downsampled history buffer (~60-120 Hz points for smooth scrolling display)
    int    histSampleAccum = 0;
    int    histStride = 400;
    float  histPeakEnv = 0.0f;
    bool   histAnyTrig = false;

    std::array<HistoryPoint, kHistorySize> history {};
    std::atomic<int> histWriteIdx { 0 };
};

} // namespace ultracomb
