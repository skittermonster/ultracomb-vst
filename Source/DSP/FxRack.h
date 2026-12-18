#pragma once
#include "FastSVF.h"
#include "FractionalDelay.h"
#include "LinkwitzRiley.h"
#include "../Parameters/ParamIDs.h"
#include <array>
#include <atomic>
#include <vector>

namespace ultracomb {

// ----------------- 1. FILTER FX -----------------
struct FilterFxParams {
    bool         enabled = false;
    FilterFxType type    = FilterFxType::LBH12;
    float        cutoff  = 1200.0f; // 20..20000 Hz
    float        res     = 0.25f;   // 0..1
    float        var     = 0.0f;    // 0..1 (Morph / Scream / Width / Damp / Spread)
    float        mix     = 1.0f;    // 0..1
};

class FilterFX {
public:
    void prepare(double sr);
    void reset();
    void updateCoefficients(const FilterFxParams& p) noexcept;
    void processSample(double& L, double& R, const FilterFxParams& p) noexcept;

    // Exact magnitude response (in dB) for UI Filter Curve Visualizer
    static float computeMagnitudeDb(float freqHz, const FilterFxParams& p, double sampleRate) noexcept;

private:
    double sampleRate = 48000.0;
    std::array<FastSVF, 4> svfL, svfR;
    std::array<FastSVF, 6> phaserApL, phaserApR;
    FastSVF::Coeffs mainCoeffs;
    FastSVF::Coeffs secondCoeffs;
    std::array<FastSVF::Coeffs, 6> phaserCoeffs;

    FractionalDelay combL, combR;
    double combLpL = 0.0, combLpR = 0.0;
    double phaserFbL = 0.0, phaserFbR = 0.0;
    double screamFbL = 0.0, screamFbR = 0.0;
    double smoothDelay = 40.0;
};

// ----------------- 2. DISTORT FX -----------------
struct DistortFxParams {
    bool          enabled = false;
    DistortFxType type    = DistortFxType::SoftClip;
    float         drive   = 0.35f; // 0..1
    float         outDb   = 0.0f;  // -24..+12 dB
    float         mix     = 1.0f;  // 0..1
};

class DistortFX {
public:
    void prepare(double sr);
    void reset();
    void processSample(double& L, double& R, const DistortFxParams& p) noexcept;

    // Static waveshaper function used by BOTH DSP and UI Transfer Curve display!
    static double shapeSample(double x, DistortFxType type, double driveNorm) noexcept;

private:
    double sampleRate = 48000.0;
    // Simple 2x oversampling (linear upsample + 2-tap halfband anti-alias downsample) for zero-latency alias reduction!
    double prevInL = 0.0, prevInR = 0.0;
    double prevShapedL = 0.0, prevShapedR = 0.0;
    double dcX1L = 0.0, dcY1L = 0.0, dcX1R = 0.0, dcY1R = 0.0;
    double dcR = 0.999;
};

// ----------------- 3. OTT FX -----------------
struct OttFxParams {
    bool  enabled   = false;
    float lowGainDb = 0.0f; // -18..+18 dB per-band threshold/makeup
    float midGainDb = 0.0f;
    float highGainDb = 0.0f;
    float driveDb   = 0.0f; // -12..+24 dB
    float upAmount  = 1.0f; // 0..2
    float downAmount = 1.0f;// 0..2
    float timeScale = 1.0f; // 0.1..4.0
    int   stack     = 1;    // 1..3
    float mix       = 0.65f;// 0..1
};

class OttFX {
public:
    static constexpr int kMaxStacks = 3;

    void prepare(double sr);
    void reset();
    void processSample(double& L, double& R, const OttFxParams& p) noexcept;

    // Band levels (0..1) and gain reduction/boost (-1..+1) for UI 3-bar display (0=High, 1=Mid, 2=Low)
    float getBandLevel(int band) const noexcept { return bandLevel[static_cast<size_t>(band)].load(std::memory_order_relaxed); }
    float getBandGainNorm(int band) const noexcept { return bandGain[static_cast<size_t>(band)].load(std::memory_order_relaxed); }

private:
    struct BandComp {
        double env = 1e-4;
        double smoothGain = 1.0;

        void reset() noexcept { env = 1e-4; smoothGain = 1.0; }

        double process(double inL, double inR,
                       double downThreshDb, double upThreshDb,
                       double downRatio, double upRatio,
                       double upScale, double downScale,
                       double attCoeff, double relCoeff,
                       double bandShiftDb, double& outL, double& outR,
                       double& outEnvDb, double& outGrDb) noexcept;
    };

    struct OttStage {
        LR4ThreeBandSplitter splitter;
        BandComp lowComp, midComp, highComp;

        void reset() noexcept {
            splitter.reset();
            lowComp.reset();
            midComp.reset();
            highComp.reset();
        }
    };

    double sampleRate = 48000.0;
    std::array<OttStage, kMaxStacks> stages;

    // UI meters (0 = High, 1 = Mid, 2 = Low)
    std::array<float, 3> accumLevel { 0.0f, 0.0f, 0.0f };
    std::array<float, 3> accumGain  { 0.0f, 0.0f, 0.0f };
    int meterCounter = 0;
    std::array<std::atomic<float>, 3> bandLevel {};
    std::array<std::atomic<float>, 3> bandGain  {};
};

// ----------------- 4. EQ FX -----------------
struct EqFxParams {
    bool       enabled  = false;
    EqBandType loType   = EqBandType::Bell;
    float      loCutoff = 220.0f;
    float      loQ      = 0.8f;
    float      loGainDb = 0.0f;
    EqBandType hiType   = EqBandType::Shelf;
    float      hiCutoff = 3500.0f;
    float      hiQ      = 0.8f;
    float      hiGainDb = 0.0f;
};

class EqFX {
public:
    void prepare(double sr);
    void reset();
    void updateCoefficients(const EqFxParams& p) noexcept;
    void processSample(double& L, double& R, const EqFxParams& p) noexcept;

    // Exact combined frequency response in dB for UI EQ visualizer
    static float computeMagnitudeDb(float freqHz, const EqFxParams& p, double sampleRate) noexcept;

private:
    double sampleRate = 48000.0;
    FastSVF lo1L, lo2L, lo1R, lo2R;
    FastSVF hi1L, hi2L, hi1R, hi2R;
    FastSVF::Coeffs loCoeffs, hiCoeffs;
};

// ----------------- REORDERABLE FX RACK -----------------
struct FxRackParams {
    FilterFxParams  filter;
    DistortFxParams distort;
    OttFxParams     ott;
    EqFxParams      eq;
};

class FxRack {
public:
    FxRack();

    void prepare(double sr);
    void reset();

    void updateCoefficients(const FxRackParams& p) noexcept;
    void processSample(double& L, double& R, const FxRackParams& p) noexcept;

    // Reorderable chain (lock-free atomic packed 4-byte order!)
    std::array<FxModuleId, 4> getOrder() const noexcept;
    void setOrder(const std::array<FxModuleId, 4>& newOrder) noexcept;
    void moveModule(int fromSlot, int toSlot) noexcept;

    const OttFX& getOtt() const noexcept { return ott; }

private:
    FilterFX  filter;
    DistortFX distort;
    OttFX     ott;
    EqFX      eq;

    // Packed 4 slots in one atomic uint32_t for zero-lock audio-thread reading!
    std::atomic<uint32_t> packedOrder { 0 };
};

} // namespace ultracomb
