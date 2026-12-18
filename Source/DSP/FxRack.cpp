#include "FxRack.h"
#include <cmath>
#include <algorithm>
#include <complex>

namespace ultracomb {

namespace {
constexpr double kTwoPi = 6.28318530717958647692;

inline double dbToLin(double db) noexcept { return std::pow(10.0, db / 20.0); }
inline double linToDb(double lin) noexcept { return 20.0 * std::log10(std::max(1e-7, lin)); }
} // namespace

// ===================== 1. FILTER FX =====================

void FilterFX::prepare(double sr) {
    sampleRate = std::max(8000.0, sr);
    combL.prepare(static_cast<int>(sampleRate / 15.0) + 16);
    combR.prepare(static_cast<int>(sampleRate / 15.0) + 16);
    reset();
}

void FilterFX::reset() {
    for (auto& f : svfL) f.reset();
    for (auto& f : svfR) f.reset();
    for (auto& f : phaserApL) f.reset();
    for (auto& f : phaserApR) f.reset();
    combL.reset(); combR.reset();
    combLpL = combLpR = 0.0;
    phaserFbL = phaserFbR = 0.0;
    screamFbL = screamFbR = 0.0;
    smoothDelay = 40.0;
}

void FilterFX::updateCoefficients(const FilterFxParams& p) noexcept {
    if (!p.enabled) return;

    const double fc  = std::clamp(static_cast<double>(p.cutoff), 20.0, sampleRate * 0.48);
    const double res = std::clamp(static_cast<double>(p.res), 0.0, 1.0);
    const double var = std::clamp(static_cast<double>(p.var), 0.0, 1.0);

    switch (p.type) {
        case FilterFxType::LBH12: {
            const double Q = 0.55 + res * res * 12.0;
            mainCoeffs = FastSVF::makeCore(fc, Q, sampleRate);
            break;
        }
        case FilterFxType::LBH24: {
            const double Q = 0.60 + res * res * 7.5;
            mainCoeffs = FastSVF::makeCore(fc, Q, sampleRate);
            break;
        }
        case FilterFxType::LBH48: {
            const double Q = 0.65 + res * res * 4.5;
            mainCoeffs = FastSVF::makeCore(fc, Q, sampleRate);
            break;
        }
        case FilterFxType::Scream: {
            const double Q = 0.70 + res * res * 14.0;
            mainCoeffs = FastSVF::makeCore(fc, Q, sampleRate);
            // Screamer bandpass peak slightly offset above cutoff
            secondCoeffs = FastSVF::makeCore(std::min(sampleRate * 0.45, fc * (1.1 + var * 1.4)), 2.2, sampleRate);
            break;
        }
        case FilterFxType::Bandreject: {
            // Dual-notch / morphable width yoy filter
            const double spread = std::pow(2.0, 0.15 + var * 2.2);
            const double Q = 0.6 + res * res * 10.0;
            mainCoeffs   = FastSVF::makeCore(std::max(20.0, fc / spread), Q, sampleRate);
            secondCoeffs = FastSVF::makeCore(std::min(sampleRate * 0.47, fc * spread), Q, sampleRate);
            break;
        }
        case FilterFxType::PhaserPlus:
        case FilterFxType::PhaserMinus: {
            const double spread = 0.25 + var * 1.75;
            for (int i = 0; i < 6; ++i) {
                const double ratio = std::pow(2.0, (static_cast<double>(i) - 2.5) * 0.45 * spread);
                const double f = std::clamp(fc * ratio, 25.0, sampleRate * 0.47);
                phaserCoeffs[static_cast<size_t>(i)] = FastSVF::makeCore(f, 0.7 + res * 2.5, sampleRate);
            }
            break;
        }
        default:
            break;
    }
}

void FilterFX::processSample(double& L, double& R, const FilterFxParams& p) noexcept {
    if (!p.enabled || p.mix <= 1e-4f) return;

    const double dryL = L, dryR = R;
    double wetL = L, wetR = R;
    const double var = std::clamp(static_cast<double>(p.var), 0.0, 1.0);
    const double res = std::clamp(static_cast<double>(p.res), 0.0, 1.0);

    switch (p.type) {
        case FilterFxType::LBH12:
            wetL = svfL[0].processLBH(dryL, mainCoeffs, var);
            wetR = svfR[0].processLBH(dryR, mainCoeffs, var);
            break;

        case FilterFxType::LBH24:
            wetL = svfL[1].processLBH(svfL[0].processLBH(dryL, mainCoeffs, var), mainCoeffs, var);
            wetR = svfR[1].processLBH(svfR[0].processLBH(dryR, mainCoeffs, var), mainCoeffs, var);
            break;

        case FilterFxType::LBH48:
            for (int i = 0; i < 4; ++i) {
                wetL = svfL[static_cast<size_t>(i)].processLBH(wetL, mainCoeffs, var);
                wetR = svfR[static_cast<size_t>(i)].processLBH(wetR, mainCoeffs, var);
            }
            break;

        case FilterFxType::Scream: {
            // Massive-inspired Scream filter: resonant LP with nonlinearly saturated bandpass feedback
            const double screamDrive = 0.25 + var * 2.2;
            const double inL = dryL - std::tanh(screamFbL * screamDrive) * (0.35 + res * 0.55);
            const double inR = dryR - std::tanh(screamFbR * screamDrive) * (0.35 + res * 0.55);
            double lpL = svfL[0].processLP(inL, mainCoeffs);
            double lpR = svfR[0].processLP(inR, mainCoeffs);
            screamFbL = svfL[1].processBP(lpL, secondCoeffs);
            screamFbR = svfR[1].processBP(lpR, secondCoeffs);
            wetL = std::tanh(lpL * (1.0 + var * 0.8));
            wetR = std::tanh(lpR * (1.0 + var * 0.8));
            break;
        }

        case FilterFxType::Bandreject: {
            // Dual-stage notch (clean vowel/yoy carving when width/cutoff are modulated!)
            wetL = svfL[1].processNotch(svfL[0].processNotch(dryL, mainCoeffs), secondCoeffs);
            wetR = svfR[1].processNotch(svfR[0].processNotch(dryR, mainCoeffs), secondCoeffs);
            break;
        }

        case FilterFxType::CombPlus:
        case FilterFxType::CombMinus: {
            const double targetDelay = std::clamp(sampleRate / std::max(20.0, static_cast<double>(p.cutoff)), 2.0, sampleRate / 18.0);
            smoothDelay += 0.01 * (targetDelay - smoothDelay);
            const double fbSign = (p.type == FilterFxType::CombPlus) ? 1.0 : -1.0;
            const double fbAmt  = fbSign * (0.1 + res * 0.87);
            const double dampCoeff = 1.0 - var * 0.88; // var=0 -> bright, var=1 -> heavily damped

            double dL = combL.readBeforePush(smoothDelay);
            double dR = combR.readBeforePush(smoothDelay);
            combLpL += dampCoeff * (dL - combLpL);
            combLpR += dampCoeff * (dR - combLpR);

            wetL = std::tanh(dryL + combLpL * fbAmt);
            wetR = std::tanh(dryR + combLpR * fbAmt);
            combL.push(wetL);
            combR.push(wetR);
            break;
        }

        case FilterFxType::PhaserPlus:
        case FilterFxType::PhaserMinus: {
            const double fbSign = (p.type == FilterFxType::PhaserPlus) ? 1.0 : -1.0;
            const double fbAmt  = fbSign * (res * 0.85);
            double xL = std::tanh(dryL + phaserFbL * fbAmt);
            double xR = std::tanh(dryR + phaserFbR * fbAmt);
            for (int i = 0; i < 6; ++i) {
                xL = phaserApL[static_cast<size_t>(i)].processAllpass(xL, phaserCoeffs[static_cast<size_t>(i)]);
                xR = phaserApR[static_cast<size_t>(i)].processAllpass(xR, phaserCoeffs[static_cast<size_t>(i)]);
            }
            phaserFbL = xL;
            phaserFbR = xR;
            wetL = 0.5 * (dryL + xL);
            wetR = 0.5 * (dryR + xR);
            break;
        }
        default:
            break;
    }

    const double m = static_cast<double>(p.mix);
    L = dryL * (1.0 - m) + wetL * m;
    R = dryR * (1.0 - m) + wetR * m;
}

float FilterFX::computeMagnitudeDb(float freqHz, const FilterFxParams& p, double sr) noexcept {
    const double fc  = std::clamp(static_cast<double>(p.cutoff), 20.0, sr * 0.48);
    const double res = std::clamp(static_cast<double>(p.res), 0.0, 1.0);
    const double var = std::clamp(static_cast<double>(p.var), 0.0, 1.0);

    auto lbhStageMag = [&](double Q) {
        auto c = FastSVF::makeCore(fc, Q, sr);
        double m0 = 0.0, m1 = 0.0, m2 = 0.0;
        if (var <= 0.5) {
            const double t = var * 2.0;
            m2 = 1.0 - t; // LP
            m1 = t;       // BP
        } else {
            const double t = (var - 0.5) * 2.0;
            // HP = 1 - k*BP - LP
            m0 = t;
            m1 = (1.0 - t) - t * c.k;
            m2 = -t;
        }
        return std::abs(FastSVF::evalTransfer(freqHz, sr, c, m0, m1, m2));
    };

    double mag = 1.0;
    switch (p.type) {
        case FilterFxType::LBH12: mag = lbhStageMag(0.55 + res * res * 12.0); break;
        case FilterFxType::LBH24: mag = std::pow(lbhStageMag(0.60 + res * res * 7.5), 2.0); break;
        case FilterFxType::LBH48: mag = std::pow(lbhStageMag(0.65 + res * res * 4.5), 4.0); break;
        case FilterFxType::Scream: {
            auto c = FastSVF::makeCore(fc, 0.70 + res * res * 14.0, sr);
            auto lp = FastSVF::evalTransfer(freqHz, sr, c, 0.0, 0.0, 1.0);
            auto c2 = FastSVF::makeCore(std::min(sr * 0.45, fc * (1.1 + var * 1.4)), 2.2, sr);
            auto bp = FastSVF::evalTransfer(freqHz, sr, c2, 0.0, 1.0, 0.0);
            mag = std::abs(lp) * (1.0 + var * 0.8 * std::abs(bp));
            break;
        }
        case FilterFxType::Bandreject: {
            const double spread = std::pow(2.0, 0.15 + var * 2.2);
            const double Q = 0.6 + res * res * 10.0;
            auto c1 = FastSVF::makeCore(std::max(20.0, fc / spread), Q, sr);
            auto c2 = FastSVF::makeCore(std::min(sr * 0.47, fc * spread), Q, sr);
            auto h1 = FastSVF::evalTransfer(freqHz, sr, c1, 1.0, -c1.k, 0.0);
            auto h2 = FastSVF::evalTransfer(freqHz, sr, c2, 1.0, -c2.k, 0.0);
            mag = std::abs(h1 * h2);
            break;
        }
        case FilterFxType::CombPlus:
        case FilterFxType::CombMinus: {
            const double delaySec = 1.0 / std::max(20.0, fc);
            const double fbSign = (p.type == FilterFxType::CombPlus) ? 1.0 : -1.0;
            const double damp = 1.0 / (1.0 + var * 2.5 * (freqHz / 4000.0));
            const double g = fbSign * (0.1 + res * 0.85) * damp;
            const std::complex<double> z = std::exp(std::complex<double>(0.0, -kTwoPi * freqHz * delaySec));
            mag = std::abs(1.0 / (1.0 - g * z));
            break;
        }
        case FilterFxType::PhaserPlus:
        case FilterFxType::PhaserMinus: {
            const double spread = 0.25 + var * 1.75;
            double totalPhase = 0.0;
            for (int i = 0; i < 6; ++i) {
                const double ratio = std::pow(2.0, (static_cast<double>(i) - 2.5) * 0.45 * spread);
                const double f = std::clamp(fc * ratio, 25.0, sr * 0.47);
                totalPhase += FastSVF::allpassPhaseRad(freqHz, f, 0.7 + res * 2.5, sr);
            }
            const std::complex<double> H = std::exp(std::complex<double>(0.0, totalPhase));
            const double fbSign = (p.type == FilterFxType::PhaserPlus) ? 1.0 : -1.0;
            const double g = fbSign * res * 0.82;
            mag = std::abs(0.5 * (1.0 + H / (1.0 - g * H)));
            break;
        }
        default: break;
    }

    return static_cast<float>(std::clamp(linToDb(mag), -30.0, 24.0));
}

// ===================== 2. DISTORT FX =====================

void DistortFX::prepare(double sr) {
    sampleRate = std::max(8000.0, sr);
    dcR = std::exp(-kTwoPi * 10.0 / sampleRate);
    reset();
}

void DistortFX::reset() {
    prevInL = prevInR = 0.0;
    prevShapedL = prevShapedR = 0.0;
    dcX1L = dcY1L = dcX1R = dcY1R = 0.0;
}

double DistortFX::shapeSample(double x, DistortFxType type, double driveNorm) noexcept {
    const double d = std::clamp(driveNorm, 0.0, 1.0);
    const double gain = 1.0 + d * d * 24.0;
    const double gx = x * gain;
    double y = 0.0;

    switch (type) {
        case DistortFxType::SoftClip:
            y = std::tanh(gx);
            break;

        case DistortFxType::Tube: {
            // Warm asymmetric triode curve
            const double shifted = gx + 0.22 * d;
            y = (shifted >= 0.0) ? std::tanh(shifted * 1.15)
                                 : (shifted / (1.0 + std::abs(shifted) * 0.65));
            y -= std::tanh(0.22 * d * 1.15); // remove DC offset at x=0
            break;
        }

        case DistortFxType::HardClip:
            y = std::clamp(gx, -1.0, 1.0);
            break;

        case DistortFxType::Diode: {
            // Asymmetric diode clipper with characteristic soft knee + fold bend (matches docs distort.png!)
            const double s = gx * 1.4;
            if (s >= 0.0) {
                const double t = std::tanh(s);
                y = t - 0.18 * d * std::max(0.0, s - 0.8) / (1.0 + std::max(0.0, s - 0.8));
            } else {
                const double a = std::abs(s);
                y = -std::tanh(a * 0.9) + 0.35 * d * (a * a) / (1.0 + a * a);
                y = std::clamp(y, -1.0, 1.0);
            }
            break;
        }

        case DistortFxType::WaveFolder: {
            const double foldGain = 1.0 + d * 10.0;
            y = std::sin(x * foldGain * 1.5707963);
            break;
        }

        case DistortFxType::Beef: {
            // Punchy neuro/bass-music hybrid asymmetric hard/soft crush with even+odd harmonics
            const double b = gx * 1.35;
            const double s = std::tanh(b + 0.35 * b * b * (b > 0 ? 1.0 : -0.4));
            y = std::clamp(s * 1.15, -1.0, 1.0);
            break;
        }

        case DistortFxType::Scrimbly: {
            // Wild chaotic multi-fold / rectify neuro grit
            const double k = 1.0 + d * 14.0;
            const double folded = std::sin(x * k * 2.2) + 0.45 * std::cos(x * k * 4.7) - 0.45;
            y = std::tanh(folded * 1.3 + x * 0.4);
            break;
        }
        default:
            y = std::tanh(gx);
            break;
    }

    // Automatic gain compensation so sweeping Drive keeps perceived level controlled
    const double autoComp = 1.0 / (1.0 + d * 0.55);
    return y * autoComp;
}

void DistortFX::processSample(double& L, double& R, const DistortFxParams& p) noexcept {
    if (!p.enabled || p.mix <= 1e-4f) return;

    const double dryL = L, dryR = R;
    const double d = static_cast<double>(p.drive);

    // 2x zero-latency oversampling (midpoint interpolation + 2-tap averaging) cuts foldback aliasing cleanly!
    const double midL = 0.5 * (prevInL + dryL);
    const double midR = 0.5 * (prevInR + dryR);
    prevInL = dryL;
    prevInR = dryR;

    const double s1L = shapeSample(midL, p.type, d);
    const double s2L = shapeSample(dryL, p.type, d);
    const double s1R = shapeSample(midR, p.type, d);
    const double s2R = shapeSample(dryR, p.type, d);

    double wetL = 0.25 * prevShapedL + 0.5 * s1L + 0.25 * s2L;
    double wetR = 0.25 * prevShapedR + 0.5 * s1R + 0.25 * s2R;
    prevShapedL = s2L;
    prevShapedR = s2R;

    // Gentle DC blocker for asymmetric distortion modes (Tube/Diode/Beef/Scrimbly)
    const double dL = wetL - dcX1L + dcR * dcY1L; dcX1L = wetL; dcY1L = dL; wetL = dL;
    const double dR = wetR - dcX1R + dcR * dcY1R; dcX1R = wetR; dcY1R = dR; wetR = dR;

    const double outGain = dbToLin(static_cast<double>(p.outDb));
    wetL *= outGain;
    wetR *= outGain;

    const double m = static_cast<double>(p.mix);
    L = dryL * (1.0 - m) + wetL * m;
    R = dryR * (1.0 - m) + wetR * m;
}

// ===================== 3. OTT FX =====================

void OttFX::prepare(double sr) {
    sampleRate = std::max(8000.0, sr);
    for (auto& st : stages) {
        // Classic OTT crossovers: 88.3 Hz and 2500 Hz
        st.splitter.setCrossovers(88.3, 2500.0, sampleRate);
    }
    reset();
}

void OttFX::reset() {
    for (auto& st : stages)
        st.reset();
    accumLevel = { 0.0f, 0.0f, 0.0f };
    accumGain  = { 0.0f, 0.0f, 0.0f };
    meterCounter = 0;
    for (int i = 0; i < 3; ++i) {
        bandLevel[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
        bandGain[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
    }
}

double OttFX::BandComp::process(double inL, double inR,
                                double downThreshDb, double upThreshDb,
                                double downRatio, double upRatio,
                                double upScale, double downScale,
                                double attCoeff, double relCoeff,
                                double bandShiftDb, double& outL, double& outR,
                                double& outEnvDb, double& outGrDb) noexcept {
    // Stereo-linked RMS/peak hybrid detector
    const double level = std::sqrt(0.5 * (inL * inL + inR * inR)) + 1e-7;
    if (level > env)
        env += attCoeff * (level - env);
    else
        env += relCoeff * (level - env);

    const double envDb = linToDb(env);
    outEnvDb = envDb;

    // Band threshold offset shifts both upward & downward operating window (matching OTT band bar handles!)
    const double dThr = downThreshDb + bandShiftDb * 0.5;
    const double uThr = upThreshDb   + bandShiftDb * 0.5;

    double grDb = 0.0;
    if (envDb > dThr && downScale > 1e-4) {
        // Downward compression
        const double over = envDb - dThr;
        const double reduction = over * (1.0 - 1.0 / downRatio) * downScale;
        grDb -= reduction;
    } else if (envDb < uThr && envDb > -72.0 && upScale > 1e-4) {
        // Upward compression (clamped so noise floor doesn't explode)
        const double under = uThr - envDb;
        const double boost = std::min(24.0, under * (1.0 - 1.0 / upRatio) * upScale);
        grDb += boost;
    }

    // Classic OTT per-band makeup + user band shift
    const double makeupDb = 8.0 + bandShiftDb * 0.5;
    const double targetGain = dbToLin(std::clamp(grDb + makeupDb, -30.0, 30.0));
    smoothGain += 0.05 * (targetGain - smoothGain);

    outL = inL * smoothGain;
    outR = inR * smoothGain;
    outGrDb = grDb;
    return smoothGain;
}

void OttFX::processSample(double& L, double& R, const OttFxParams& p) noexcept {
    if (!p.enabled || p.mix <= 1e-4f) return;

    const double dryL = L, dryR = R;
    const double driveLin = dbToLin(static_cast<double>(p.driveDb));
    double curL = dryL * driveLin;
    double curR = dryR * driveLin;

    const double tScale = std::clamp(static_cast<double>(p.timeScale), 0.1, 4.0);
    auto coeff = [&](double ms) {
        return 1.0 - std::exp(-1.0 / (std::max(0.5, ms * tScale) * 0.001 * sampleRate));
    };

    // Classic Ableton OTT attack/release times per band
    const double attH = coeff(13.5), relH = coeff(132.0);
    const double attM = coeff(22.4), relM = coeff(282.0);
    const double attL = coeff(47.8), relL = coeff(282.0);

    const int numStacks = std::clamp(p.stack, 1, kMaxStacks);
    double envH = -60.0, envM = -60.0, envL = -60.0;
    double grH = 0.0, grM = 0.0, grL = 0.0;

    for (int s = 0; s < numStacks; ++s) {
        auto& st = stages[static_cast<size_t>(s)];
        double loL, loR, miL, miR, hiL, hiR;
        st.splitter.processStereo(curL, curR, loL, loR, miL, miR, hiL, hiR);

        double oLoL, oLoR, oMiL, oMiR, oHiL, oHiR;
        // Classic OTT thresholds & ratios: High (-35.5/-40.8), Mid (-30.2/-41.8), Low (-33.8/-40.8)
        st.highComp.process(hiL, hiR, -28.0, -40.8, 100.0, 4.17, p.upAmount, p.downAmount,
                            attH, relH, p.highGainDb, oHiL, oHiR, envH, grH);
        st.midComp.process (miL, miR, -24.0, -41.8,  66.7, 4.17, p.upAmount, p.downAmount,
                            attM, relM, p.midGainDb,  oMiL, oMiR, envM, grM);
        st.lowComp.process (loL, loR, -26.0, -40.8,  66.7, 4.17, p.upAmount, p.downAmount,
                            attL, relL, p.lowGainDb,  oLoL, oLoR, envL, grL);

        curL = oLoL + oMiL + oHiL;
        curR = oLoR + oMiR + oHiR;
    }

    // Soft output limiter guard inside OTT
    curL = std::tanh(curL * 0.7) / 0.7;
    curR = std::tanh(curR * 0.7) / 0.7;

    // Update 3-band UI meters (0=High, 1=Mid, 2=Low)
    auto normEnv = [](double db) { return static_cast<float>(std::clamp((db + 60.0) / 60.0, 0.0, 1.0)); };
    auto normGr  = [](double db) { return static_cast<float>(std::clamp(db / 24.0, -1.0, 1.0)); };
    accumLevel[0] = std::max(accumLevel[0], normEnv(envH));
    accumLevel[1] = std::max(accumLevel[1], normEnv(envM));
    accumLevel[2] = std::max(accumLevel[2], normEnv(envL));
    accumGain[0]  = normGr(grH);
    accumGain[1]  = normGr(grM);
    accumGain[2]  = normGr(grL);

    if (++meterCounter >= 256) {
        for (int i = 0; i < 3; ++i) {
            bandLevel[static_cast<size_t>(i)].store(accumLevel[static_cast<size_t>(i)], std::memory_order_relaxed);
            bandGain[static_cast<size_t>(i)].store(accumGain[static_cast<size_t>(i)], std::memory_order_relaxed);
            accumLevel[static_cast<size_t>(i)] *= 0.85f;
        }
        meterCounter = 0;
    }

    const double m = static_cast<double>(p.mix);
    L = dryL * (1.0 - m) + curL * m;
    R = dryR * (1.0 - m) + curR * m;
}

// ===================== 4. EQ FX =====================

void EqFX::prepare(double sr) {
    sampleRate = std::max(8000.0, sr);
    reset();
}

void EqFX::reset() {
    lo1L.reset(); lo2L.reset(); lo1R.reset(); lo2R.reset();
    hi1L.reset(); hi2L.reset(); hi1R.reset(); hi2R.reset();
}

void EqFX::updateCoefficients(const EqFxParams& p) noexcept {
    if (!p.enabled) return;

    auto makeBand = [&](EqBandType t, bool isHighBand, float cutoff, float Q, float gainDb) {
        const double fc = std::clamp(static_cast<double>(cutoff), 20.0, sampleRate * 0.48);
        const double q  = std::clamp(static_cast<double>(Q), 0.1, 16.0);
        switch (t) {
            case EqBandType::Cut12:
            case EqBandType::Cut24:
                return FastSVF::makeCore(fc, q, sampleRate);
            case EqBandType::Shelf:
                return isHighBand
                    ? FastSVF::makeHighShelf(fc, q, gainDb, sampleRate)
                    : FastSVF::makeLowShelf (fc, q, gainDb, sampleRate);
            case EqBandType::Bell:
            default:
                return FastSVF::makeBell(fc, q, gainDb, sampleRate);
        }
    };

    loCoeffs = makeBand(p.loType, false, p.loCutoff, p.loQ, p.loGainDb);
    hiCoeffs = makeBand(p.hiType, true,  p.hiCutoff, p.hiQ, p.hiGainDb);
}

void EqFX::processSample(double& L, double& R, const EqFxParams& p) noexcept {
    if (!p.enabled) return;

    // Lo band (Cut = Highpass, Shelf = LowShelf, Bell = Bell)
    switch (p.loType) {
        case EqBandType::Cut12:
            L = lo1L.processHP(L, loCoeffs);
            R = lo1R.processHP(R, loCoeffs);
            break;
        case EqBandType::Cut24:
            L = lo2L.processHP(lo1L.processHP(L, loCoeffs), loCoeffs);
            R = lo2R.processHP(lo1R.processHP(R, loCoeffs), loCoeffs);
            break;
        case EqBandType::Shelf:
        case EqBandType::Bell:
            L = lo1L.processEQ(L, loCoeffs);
            R = lo1R.processEQ(R, loCoeffs);
            break;
        default: break;
    }

    // Hi band (Cut = Lowpass, Shelf = HighShelf, Bell = Bell)
    switch (p.hiType) {
        case EqBandType::Cut12:
            L = hi1L.processLP(L, hiCoeffs);
            R = hi1R.processLP(R, hiCoeffs);
            break;
        case EqBandType::Cut24:
            L = hi2L.processLP(hi1L.processLP(L, hiCoeffs), hiCoeffs);
            R = hi2R.processLP(hi1R.processLP(R, hiCoeffs), hiCoeffs);
            break;
        case EqBandType::Shelf:
        case EqBandType::Bell:
            L = hi1L.processEQ(L, hiCoeffs);
            R = hi1R.processEQ(R, hiCoeffs);
            break;
        default: break;
    }
}

float EqFX::computeMagnitudeDb(float freqHz, const EqFxParams& p, double sr) noexcept {
    auto bandMag = [&](EqBandType t, bool isHighBand, float cutoff, float Q, float gainDb) -> double {
        const double fc = std::clamp(static_cast<double>(cutoff), 20.0, sr * 0.48);
        const double q  = std::clamp(static_cast<double>(Q), 0.1, 16.0);
        if (t == EqBandType::Cut12 || t == EqBandType::Cut24) {
            auto c = FastSVF::makeCore(fc, q, sr);
            auto h = isHighBand
                ? FastSVF::evalTransfer(freqHz, sr, c, 0.0, 0.0, 1.0)            // LP
                : FastSVF::evalTransfer(freqHz, sr, c, 1.0, -c.k, -1.0);         // HP
            double m = std::abs(h);
            return (t == EqBandType::Cut24) ? (m * m) : m;
        }
        auto c = (t == EqBandType::Shelf)
            ? (isHighBand ? FastSVF::makeHighShelf(fc, q, gainDb, sr)
                          : FastSVF::makeLowShelf (fc, q, gainDb, sr))
            : FastSVF::makeBell(fc, q, gainDb, sr);
        return std::abs(FastSVF::evalTransfer(freqHz, sr, c, c.m0, c.m1, c.m2));
    };

    const double mLo = bandMag(p.loType, false, p.loCutoff, p.loQ, p.loGainDb);
    const double mHi = bandMag(p.hiType, true,  p.hiCutoff, p.hiQ, p.hiGainDb);
    return static_cast<float>(std::clamp(linToDb(mLo * mHi), -24.0, 24.0));
}

// ===================== REORDERABLE FX RACK =====================

FxRack::FxRack() {
    setOrder({ FxModuleId::Filter, FxModuleId::Distort, FxModuleId::OTT, FxModuleId::EQ });
}

void FxRack::prepare(double sr) {
    filter.prepare(sr);
    distort.prepare(sr);
    ott.prepare(sr);
    eq.prepare(sr);
}

void FxRack::reset() {
    filter.reset();
    distort.reset();
    ott.reset();
    eq.reset();
}

void FxRack::updateCoefficients(const FxRackParams& p) noexcept {
    filter.updateCoefficients(p.filter);
    eq.updateCoefficients(p.eq);
}

void FxRack::processSample(double& L, double& R, const FxRackParams& p) noexcept {
    const uint32_t ord = packedOrder.load(std::memory_order_relaxed);
    for (int slot = 0; slot < 4; ++slot) {
        const auto id = static_cast<FxModuleId>((ord >> (slot * 8)) & 0xFF);
        switch (id) {
            case FxModuleId::Filter:  filter.processSample(L, R, p.filter);   break;
            case FxModuleId::Distort: distort.processSample(L, R, p.distort); break;
            case FxModuleId::OTT:     ott.processSample(L, R, p.ott);         break;
            case FxModuleId::EQ:      eq.processSample(L, R, p.eq);           break;
            default: break;
        }
    }
}

std::array<FxModuleId, 4> FxRack::getOrder() const noexcept {
    const uint32_t ord = packedOrder.load(std::memory_order_acquire);
    return {
        static_cast<FxModuleId>((ord >> 0)  & 0xFF),
        static_cast<FxModuleId>((ord >> 8)  & 0xFF),
        static_cast<FxModuleId>((ord >> 16) & 0xFF),
        static_cast<FxModuleId>((ord >> 24) & 0xFF)
    };
}

void FxRack::setOrder(const std::array<FxModuleId, 4>& newOrder) noexcept {
    uint32_t packed = 0;
    for (int i = 0; i < 4; ++i)
        packed |= (static_cast<uint32_t>(newOrder[static_cast<size_t>(i)]) & 0xFFu) << (i * 8);
    packedOrder.store(packed, std::memory_order_release);
}

void FxRack::moveModule(int fromSlot, int toSlot) noexcept {
    if (fromSlot < 0 || fromSlot >= 4 || toSlot < 0 || toSlot >= 4 || fromSlot == toSlot)
        return;
    auto ord = getOrder();
    const auto moved = ord[static_cast<size_t>(fromSlot)];
    if (fromSlot < toSlot) {
        for (int i = fromSlot; i < toSlot; ++i)
            ord[static_cast<size_t>(i)] = ord[static_cast<size_t>(i + 1)];
    } else {
        for (int i = fromSlot; i > toSlot; --i)
            ord[static_cast<size_t>(i)] = ord[static_cast<size_t>(i - 1)];
    }
    ord[static_cast<size_t>(toSlot)] = moved;
    setOrder(ord);
}

} // namespace ultracomb
