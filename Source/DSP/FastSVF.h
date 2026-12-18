#pragma once
#include <cmath>
#include <complex>
#include <algorithm>

namespace ultracomb {

// Cytomic Topology-Preserving Transform (TPT) State Variable Filter
// Unconditionally stable under fast audio/LFO modulation, zero blowup, exact unity-magnitude Allpass mode!
struct FastSVF {
    struct Coeffs {
        double a1 = 0.0, a2 = 0.0, a3 = 0.0;
        double g = 0.0, k = 1.0, twoK = 2.0;
        double m0 = 0.0, m1 = 0.0, m2 = 0.0; // For Bell / Shelf / arbitrary linear mix
    };

    double ic1eq = 0.0;
    double ic2eq = 0.0;

    inline void reset() noexcept { ic1eq = ic2eq = 0.0; }

    static inline Coeffs makeCore(double freqHz, double Q, double sampleRate) noexcept {
        Coeffs c;
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double q  = std::max(0.1, Q);
        c.g = std::tan(3.14159265358979323846 * fc / sampleRate);
        c.k = 1.0 / q;
        c.twoK = 2.0 * c.k;
        c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
        c.a2 = c.g * c.a1;
        c.a3 = c.g * c.a2;
        return c;
    }

    static inline Coeffs makeBell(double freqHz, double Q, double gainDb, double sampleRate) noexcept {
        Coeffs c;
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double A  = std::pow(10.0, gainDb / 40.0);
        const double q  = std::max(0.1, Q);
        c.g = std::tan(3.14159265358979323846 * fc / sampleRate);
        c.k = 1.0 / (q * A);
        c.twoK = 2.0 * c.k;
        c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
        c.a2 = c.g * c.a1;
        c.a3 = c.g * c.a2;
        c.m0 = 1.0;
        c.m1 = c.k * (A * A - 1.0);
        c.m2 = 0.0;
        return c;
    }

    static inline Coeffs makeLowShelf(double freqHz, double Q, double gainDb, double sampleRate) noexcept {
        Coeffs c;
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double A  = std::pow(10.0, gainDb / 40.0);
        const double q  = std::max(0.1, Q);
        c.g = std::tan(3.14159265358979323846 * fc / sampleRate) / std::sqrt(A);
        c.k = 1.0 / q;
        c.twoK = 2.0 * c.k;
        c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
        c.a2 = c.g * c.a1;
        c.a3 = c.g * c.a2;
        c.m0 = 1.0;
        c.m1 = c.k * (A - 1.0);
        c.m2 = A * A - 1.0;
        return c;
    }

    static inline Coeffs makeHighShelf(double freqHz, double Q, double gainDb, double sampleRate) noexcept {
        Coeffs c;
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double A  = std::pow(10.0, gainDb / 40.0);
        const double q  = std::max(0.1, Q);
        c.g = std::tan(3.14159265358979323846 * fc / sampleRate) * std::sqrt(A);
        c.k = 1.0 / q;
        c.twoK = 2.0 * c.k;
        c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
        c.a2 = c.g * c.a1;
        c.a3 = c.g * c.a2;
        c.m0 = A * A;
        c.m1 = c.k * (1.0 - A) * A;
        c.m2 = 1.0 - A * A;
        return c;
    }

    // Core tick returning v1 (bandpass) and v2 (lowpass)
    inline void tick(double v0, const Coeffs& c, double& v1, double& v2) noexcept {
        const double v3 = v0 - ic2eq;
        v1 = c.a1 * ic1eq + c.a2 * v3;
        v2 = ic2eq + c.a2 * ic1eq + c.a3 * v3;
        ic1eq = 2.0 * v1 - ic1eq;
        ic2eq = 2.0 * v2 - ic2eq;
    }

    // 2nd-order Allpass: H(s) = (s^2 - (w/Q)s + w^2) / (s^2 + (w/Q)s + w^2) = 1 - 2k * BP
    inline double processAllpass(double v0, const Coeffs& c) noexcept {
        double v1, v2;
        tick(v0, c, v1, v2);
        return v0 - c.twoK * v1;
    }

    inline double processLP(double v0, const Coeffs& c) noexcept {
        double v1, v2;
        tick(v0, c, v1, v2);
        return v2;
    }

    inline double processHP(double v0, const Coeffs& c) noexcept {
        double v1, v2;
        tick(v0, c, v1, v2);
        return v0 - c.k * v1 - v2;
    }

    inline double processBP(double v0, const Coeffs& c) noexcept {
        double v1, v2;
        tick(v0, c, v1, v2);
        return v1;
    }

    inline double processNotch(double v0, const Coeffs& c) noexcept {
        double v1, v2;
        tick(v0, c, v1, v2);
        return v0 - c.k * v1;
    }

    // Morph smoothly: morph=0 -> LP, morph=0.5 -> BP (scaled cleanly), morph=1.0 -> HP
    inline double processLBH(double v0, const Coeffs& c, double morph) noexcept {
        double v1, v2;
        tick(v0, c, v1, v2);
        const double hp = v0 - c.k * v1 - v2;
        const double bp = v1; // unity peak at resonance
        const double lp = v2;
        if (morph <= 0.5) {
            const double t = morph * 2.0;
            return lp * (1.0 - t) + bp * t;
        } else {
            const double t = (morph - 0.5) * 2.0;
            return bp * (1.0 - t) + hp * t;
        }
    }

    // General EQ (Bell / LowShelf / HighShelf)
    inline double processEQ(double v0, const Coeffs& c) noexcept {
        double v1, v2;
        tick(v0, c, v1, v2);
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }

    // Exact analog-warped phase response of a single 2nd-order SVF allpass in radians in (-pi, +pi]
    static inline double allpassPhaseRad(double freqHz, double centerHz, double Q, double sampleRate) noexcept {
        const double w  = std::tan(3.14159265358979323846 * std::clamp(freqHz, 1.0, sampleRate * 0.495) / sampleRate);
        const double wc = std::tan(3.14159265358979323846 * std::clamp(centerHz, 10.0, sampleRate * 0.49) / sampleRate);
        // H(jw) = ((wc^2 - w^2) - j*(wc*w/Q)) / ((wc^2 - w^2) + j*(wc*w/Q))
        // phase = -2 * atan2(wc * w / Q, wc^2 - w^2)
        double ph = -2.0 * std::atan2(wc * w / std::max(0.1, Q), wc * wc - w * w);
        // Wrap into (-pi, pi]
        constexpr double kPi = 3.14159265358979323846;
        constexpr double kTwoPi = 2.0 * kPi;
        ph = std::fmod(ph + kPi, kTwoPi);
        if (ph < 0.0) ph += kTwoPi;
        return ph - kPi;
    }

    // Exact magnitude response evaluation for UI Filter/EQ curves
    static inline std::complex<double> evalTransfer(double freqHz, double sampleRate, const Coeffs& c,
                                                    double m0, double m1, double m2) noexcept {
        const double w = std::tan(3.14159265358979323846 * std::clamp(freqHz, 5.0, sampleRate * 0.495) / sampleRate);
        // Normalized s = j * (w / g)
        const std::complex<double> s(0.0, w / std::max(1e-9, c.g));
        const std::complex<double> den = s * s + c.k * s + 1.0;
        const std::complex<double> bp  = s / den;
        const std::complex<double> lp  = 1.0 / den;
        return m0 + m1 * bp + m2 * lp;
    }
};

} // namespace ultracomb
