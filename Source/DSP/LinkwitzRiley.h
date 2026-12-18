#pragma once
#include "FastSVF.h"

namespace ultracomb {

// Phase-coherent 4th-order Linkwitz-Riley (LR4) stereo crossover splitter.
// LP + HP sums to an EXACT allpass (0.000 dB flat magnitude across all frequencies, zero crossover dip!).
// Used for both Ultracomb's Low/High Bypass Side-Bands AND OTT's 3-band multiband splitter!
struct LR4Crossover {
    FastSVF lp1L, lp2L, hp1L, hp2L;
    FastSVF lp1R, lp2R, hp1R, hp2R;
    FastSVF::Coeffs coeffs;
    double lastFreq = -1.0;
    double lastSr   = -1.0;

    void reset() noexcept {
        lp1L.reset(); lp2L.reset(); hp1L.reset(); hp2L.reset();
        lp1R.reset(); lp2R.reset(); hp1R.reset(); hp2R.reset();
    }

    inline void setCutoff(double freqHz, double sampleRate) noexcept {
        if (std::abs(freqHz - lastFreq) > 0.05 || sampleRate != lastSr) {
            // LR4 = two cascaded Butterworth 2nd-order filters (Q = 1/sqrt(2))!
            // Note: summing two 2nd-order Butterworth LP + HP with same polarity gives flat magnitude
            // because at fc, LP = -180 deg (-6dB), HP = 0 deg (-6dB) -> wait:
            // At fc, 2nd-order Butterworth LP has phase -90 deg, so LR4 LP has phase -180 deg!
            // 2nd-order Butterworth HP has phase +90 deg, so LR4 HP has phase +180 deg = -180 deg!
            // THEREFORE LP_LR4 + HP_LR4 ARE PERFECTLY IN PHASE AT ALL FREQUENCIES!!
            coeffs = FastSVF::makeCore(freqHz, 0.7071067811865475, sampleRate);
            lastFreq = freqHz;
            lastSr   = sampleRate;
        }
    }

    inline void processStereo(double inL, double inR,
                              double& lowL, double& lowR,
                              double& highL, double& highR) noexcept {
        lowL  = lp2L.processLP(lp1L.processLP(inL, coeffs), coeffs);
        lowR  = lp2R.processLP(lp1R.processLP(inR, coeffs), coeffs);
        highL = hp2L.processHP(hp1L.processHP(inL, coeffs), coeffs);
        highR = hp2R.processHP(hp1R.processHP(inR, coeffs), coeffs);
    }
};

// Phase-matched 3-band LR4 splitter (Low < f1, Mid f1..f2, High > f2)
// Uses an allpass phase-compensation filter on the Low band at f2 so Low + Mid + High sums to 0.000 dB flat!
struct LR4ThreeBandSplitter {
    LR4Crossover xLow;
    LR4Crossover xHigh;
    FastSVF apCompL, apCompR; // Allpass matched to xHigh's LR4 phase response (Q = 1/sqrt(2))

    void reset() noexcept {
        xLow.reset();
        xHigh.reset();
        apCompL.reset();
        apCompR.reset();
    }

    inline void setCrossovers(double lowHz, double highHz, double sampleRate) noexcept {
        const double fLo = std::clamp(lowHz, 20.0, sampleRate * 0.45);
        const double fHi = std::clamp(std::max(highHz, fLo * 1.02), 20.0, sampleRate * 0.45);
        xLow.setCutoff(fLo, sampleRate);
        xHigh.setCutoff(fHi, sampleRate);
    }

    inline void processStereo(double inL, double inR,
                              double& lowL, double& lowR,
                              double& midL, double& midR,
                              double& highL, double& highR) noexcept {
        double rawLowL, rawLowR, midHighL, midHighR;
        xLow.processStereo(inL, inR, rawLowL, rawLowR, midHighL, midHighR);
        xHigh.processStereo(midHighL, midHighR, midL, midR, highL, highR);
        // LR4 crossover sum = LP_LR4 + HP_LR4 = 2nd-order Allpass with Q = 1/sqrt(2) at fHi!
        // Passing Low through that exact 2nd-order Allpass makes Low + Mid + High sum to 0.000 dB flat!
        lowL = apCompL.processAllpass(rawLowL, xHigh.coeffs);
        lowR = apCompR.processAllpass(rawLowR, xHigh.coeffs);
    }
};

} // namespace ultracomb
