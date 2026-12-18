#pragma once
#include "HilbertTransform.h"
#include "FastSVF.h"
#include "FractionalDelay.h"
#include "LinkwitzRiley.h"
#include "../Parameters/ParamIDs.h"
#include <array>
#include <atomic>

namespace ultracomb {

// Instantaneous per-sample/sub-block parameters fed into the UltraComb core engine
struct UltraCombParams {
    // Side-band bypass
    bool  lowBypassOn   = true;
    float lowBypassFreq = 180.0f;
    bool  highBypassOn  = false;
    float highBypassFreq = 20000.0f;

    // General
    float stretchHz = 0.0f;  // 0..1000 Hz
    int   stack     = 1;     // 0..4
    float wetGainDb = 0.0f;  // -24..+24 dB
    float mix       = 1.0f;  // 0..1

    // Phaser
    double phaserRateHz    = 0.5;   // bipolar Hz (or computed from tempo)
    double phaserCyclesPerBeat = 0.5;
    RateMode phaserRateMode = RateMode::Hertz;
    TriggerMode phaserTrigMode = TriggerMode::Sync;
    float  phaserPhase     = 0.0f;  // 0..1 (0..360 deg)
    float  phaserDelayMs   = 0.0f;  // -20..+20 ms
    float  widthFreqHz     = 800.0f;
    float  widthPinch      = 0.45f; // 0..1
    float  widthAmount     = 8.0f;  // 0..32 (supports fractional!)

    // Feedback & Utility
    bool   fbEnabled       = false;
    float  fbAmount        = 0.35f; // 0..1
    float  fbDelayMs       = 2.5f;  // 0.1..50 ms
    bool   fbInvert        = false; // false=+, true=-
    bool   clipperEnabled  = true;
    float  clipperThreshDb = 0.0f;  // -24..+6 dB
    bool   dcFilterEnabled = true;

    // Transport info
    double bpm             = 120.0;
    bool   isPlaying       = false;
    double ppqPos          = 0.0;
};

// Zero-latency UltraComb Core Engine:
//   LR4 Side-band split -> Stretch UP (+f_s) -> [Feedback Loop + Stack x1..x4 (Allpass Disperser +
//   Signed Dry/Wet Hermite Delay + Hilbert Barberpole Phase Rotator) -> Clipper -> DC Blocker] ->
//   Stretch DOWN (-f_s) -> Wet Gain -> Mix -> Side-band Recombine.
class UltraCombEngine {
public:
    static constexpr int kMaxStacks = 4;
    static constexpr int kMaxAllpassStages = 32;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void triggerPhaser() noexcept {
        phaserTrigPhase = 0.0;
        phaserEnvDone = false;
    }

    // Process one stereo sample cleanly, also returning the bypassed sideband sum separately
    // so the host can route bypassed bands around the FX rack when right-click "Bypass FX" is active!
    void processSample(double inL, double inR,
                       const UltraCombParams& p,
                       double& outMainL, double& outMainR,
                       double& outBypassFxL, double& outBypassFxR,
                       bool lowBypassFx, bool highBypassFx) noexcept;

    // Update expensive filter coefficients (called every 16 samples or when params change)
    void updateCoefficients(const UltraCombParams& p) noexcept;

    // Live meters for UI
    float getClipperPeakL() const noexcept { return clipperMeterL.load(std::memory_order_relaxed); }
    float getClipperPeakR() const noexcept { return clipperMeterR.load(std::memory_order_relaxed); }
    double getCurrentPhaserPhaseRad() const noexcept { return lastTotalPhaseRad; }

private:
    struct CombStage {
        // Dry path: optional delay (when Delay < 0) + matched Hilbert-I branch
        FractionalDelay dryDelayL, dryDelayR;
        HilbertBranchIOnly dryHilbertL, dryHilbertR;

        // Wet path: 0..32 cascaded Cytomic TPT SVF allpasses + optional delay (Delay > 0) + full Hilbert pair
        std::array<FastSVF, kMaxAllpassStages> apL;
        std::array<FastSVF, kMaxAllpassStages> apR;
        FractionalDelay wetDelayL, wetDelayR;
        HilbertPair wetHilbertL, wetHilbertR;

        void prepare(int maxDelaySamples) {
            dryDelayL.prepare(maxDelaySamples);
            dryDelayR.prepare(maxDelaySamples);
            wetDelayL.prepare(maxDelaySamples);
            wetDelayR.prepare(maxDelaySamples);
            reset();
        }

        void reset() noexcept {
            dryDelayL.reset(); dryDelayR.reset();
            dryHilbertL.reset(); dryHilbertR.reset();
            for (auto& a : apL) a.reset();
            for (auto& a : apR) a.reset();
            wetDelayL.reset(); wetDelayR.reset();
            wetHilbertL.reset(); wetHilbertR.reset();
        }
    };

    double sampleRate = 48000.0;

    // Side-band splitters (2-band or 3-band depending on low/high enable)
    LR4Crossover lowSplit;
    LR4Crossover highSplit;
    LR4ThreeBandSplitter threeBandSplit;

    // Stretch UP & Stretch DOWN Hilbert pairs + shared quadrature phasor
    HilbertPair stretchUpL, stretchUpR;
    HilbertPair stretchDownL, stretchDownR;
    QuadraturePhasor stretchPhasor;
    double stretchSmooth = 0.0;

    // 4 stacked UltraComb stages
    std::array<CombStage, kMaxStacks> stages;
    FastSVF::Coeffs allpassCoeffs;

    // Feedback delay lines (causal: >= 1 sample delay)
    FractionalDelay fbDelayL, fbDelayR;

    // DC filter state (1st-order highpass at 7 Hz)
    double dcX1L = 0.0, dcY1L = 0.0;
    double dcX1R = 0.0, dcY1R = 0.0;
    double dcR = 0.999;

    // Phaser LFO / rotation state
    double phaserFreePhase = 0.0; // cycles [0, 1)
    double phaserTrigPhase = 0.0;
    bool   phaserEnvDone = false;
    double lastTotalPhaseRad = 0.0;

    // Smoothed parameters for click-free audio-rate modulation
    double smoothDelaySamples = 0.0;
    double smoothFbDelaySamples = 120.0;
    double smoothFbGain = 0.0;
    double smoothWetGain = 1.0;
    double smoothMix = 1.0;
    double smoothWidthAmount = 8.0;
    double smoothClipThresh = 1.0;

    // Cached per-sub-block values
    double cachedDelayTarget = 0.0;
    double cachedFbDelayTarget = 120.0;
    double cachedFbGainTarget = 0.0;
    double cachedFbCompGain = 1.0;
    double cachedWetGainTarget = 1.0;
    double cachedClipThreshTarget = 1.0;

    // Metering for Utility -> Clipper
    float peakHoldL = 0.0f, peakHoldR = 0.0f;
    int   meterCounter = 0;
    std::atomic<float> clipperMeterL { 0.0f };
    std::atomic<float> clipperMeterR { 0.0f };
};

} // namespace ultracomb
