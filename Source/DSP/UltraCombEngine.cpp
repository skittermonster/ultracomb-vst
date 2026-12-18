#include "UltraCombEngine.h"
#include <cmath>
#include <algorithm>

namespace ultracomb {

namespace {
constexpr double kTwoPi = 6.283185307179586476925286766559;

inline double pinchToQ(double pinch) noexcept {
    // Pinch 0.0 -> wide dispersion Q = 0.25, Pinch 0.5 -> Q = 1.4, Pinch 1.0 -> tight Q = 10.0
    const double p = std::clamp(pinch, 0.0, 1.0);
    return 0.25 * std::pow(40.0, p);
}
} // namespace

void UltraCombEngine::prepare(double sr, int /*maxBlockSize*/) {
    sampleRate = std::max(8000.0, sr);
    const int maxChannelDelay = static_cast<int>(std::ceil(0.025 * sampleRate)) + 16; // > 20 ms
    const int maxFbDelay      = static_cast<int>(std::ceil(0.060 * sampleRate)) + 16; // > 50 ms

    for (auto& st : stages)
        st.prepare(maxChannelDelay);

    fbDelayL.prepare(maxFbDelay);
    fbDelayR.prepare(maxFbDelay);

    dcR = std::exp(-kTwoPi * 7.0 / sampleRate);
    allpassCoeffs = FastSVF::makeCore(800.0, pinchToQ(0.45), sampleRate);

    reset();
}

void UltraCombEngine::reset() {
    lowSplit.reset();
    highSplit.reset();
    threeBandSplit.reset();
    stretchUpL.reset(); stretchUpR.reset();
    stretchDownL.reset(); stretchDownR.reset();
    stretchPhasor.setAngle(0.0);
    stretchSmooth = 0.0;

    for (auto& st : stages)
        st.reset();

    fbDelayL.reset();
    fbDelayR.reset();

    dcX1L = dcY1L = dcX1R = dcY1R = 0.0;
    phaserFreePhase = 0.0;
    phaserTrigPhase = 0.0;
    phaserEnvDone = false;
    peakHoldL = peakHoldR = 0.0f;
    meterCounter = 0;
    clipperMeterL.store(0.0f, std::memory_order_relaxed);
    clipperMeterR.store(0.0f, std::memory_order_relaxed);
}

void UltraCombEngine::updateCoefficients(const UltraCombParams& p) noexcept {
    // Crossover filters
    if (p.lowBypassOn && p.highBypassOn) {
        threeBandSplit.setCrossovers(p.lowBypassFreq, p.highBypassFreq, sampleRate);
    } else if (p.lowBypassOn) {
        lowSplit.setCutoff(p.lowBypassFreq, sampleRate);
    } else if (p.highBypassOn) {
        highSplit.setCutoff(p.highBypassFreq, sampleRate);
    }

    // Shared allpass coefficients across all 32 stages and 4 stacks
    const double Q = pinchToQ(static_cast<double>(p.widthPinch));
    allpassCoeffs = FastSVF::makeCore(static_cast<double>(p.widthFreqHz), Q, sampleRate);

    // Channel delay target in samples (signed: positive = delay wet, negative = delay dry)
    cachedDelayTarget = static_cast<double>(p.phaserDelayMs) * 0.001 * sampleRate;

    // Feedback delay & gain + automatic RMS gain compensation
    cachedFbDelayTarget = std::max(1.0, static_cast<double>(p.fbDelayMs) * 0.001 * sampleRate);
    const double fbMag = p.fbEnabled ? std::clamp(static_cast<double>(p.fbAmount), 0.0, 1.0) * 0.965 : 0.0;
    cachedFbGainTarget = p.fbInvert ? -fbMag : fbMag;
    cachedFbCompGain   = std::sqrt(std::max(0.15, 1.0 - 0.82 * fbMag * fbMag));

    cachedWetGainTarget    = std::pow(10.0, static_cast<double>(p.wetGainDb) / 20.0);
    cachedClipThreshTarget = std::pow(10.0, static_cast<double>(p.clipperThreshDb) / 20.0);
}

void UltraCombEngine::processSample(double inL, double inR,
                                    const UltraCombParams& p,
                                    double& outMainL, double& outMainR,
                                    double& outBypassFxL, double& outBypassFxR,
                                    bool lowBypassFx, bool highBypassFx) noexcept {
    // 1. Advance Phaser rotation phase (bipolar Hz or tempo-synced or frozen)
    double rateHz = 0.0;
    if (p.phaserRateMode == RateMode::Freeze) {
        rateHz = 0.0;
    } else if (p.phaserRateMode == RateMode::Hertz) {
        rateHz = p.phaserRateHz;
    } else {
        rateHz = (p.bpm / 60.0) * p.phaserCyclesPerBeat;
    }

    double dynPhaseCycles = 0.0;
    if (p.phaserTrigMode == TriggerMode::Sync) {
        if (p.phaserRateMode != RateMode::Hertz && p.phaserRateMode != RateMode::Freeze && p.isPlaying) {
            dynPhaseCycles = std::fmod(p.ppqPos * p.phaserCyclesPerBeat, 1.0);
            if (dynPhaseCycles < 0.0) dynPhaseCycles += 1.0;
            phaserFreePhase = dynPhaseCycles;
        } else {
            dynPhaseCycles = phaserFreePhase;
            phaserFreePhase += rateHz / sampleRate;
            phaserFreePhase -= std::floor(phaserFreePhase);
        }
    } else if (p.phaserTrigMode == TriggerMode::Retrigger) {
        dynPhaseCycles = phaserTrigPhase;
        phaserTrigPhase += rateHz / sampleRate;
        phaserTrigPhase -= std::floor(phaserTrigPhase);
    } else { // Envelope
        if (!phaserEnvDone) {
            dynPhaseCycles = phaserTrigPhase;
            phaserTrigPhase += rateHz / sampleRate;
            if (std::abs(phaserTrigPhase) >= 1.0) {
                phaserTrigPhase = (rateHz >= 0.0) ? 1.0 : -1.0;
                phaserEnvDone = true;
            }
        } else {
            dynPhaseCycles = phaserTrigPhase;
        }
    }

    const double totalPhaseRad = (dynPhaseCycles + static_cast<double>(p.phaserPhase)) * kTwoPi;
    lastTotalPhaseRad = totalPhaseRad;

    // 2. Smooth key continuous parameters to eliminate zipper noise
    const double smoothAlpha = 0.008; // ~2.5 ms @ 48 kHz
    smoothDelaySamples   += smoothAlpha * (cachedDelayTarget - smoothDelaySamples);
    smoothFbDelaySamples += smoothAlpha * (cachedFbDelayTarget - smoothFbDelaySamples);
    smoothFbGain         += smoothAlpha * (cachedFbGainTarget - smoothFbGain);
    smoothWetGain        += smoothAlpha * (cachedWetGainTarget - smoothWetGain);
    smoothMix            += smoothAlpha * (static_cast<double>(p.mix) - smoothMix);
    smoothWidthAmount    += smoothAlpha * (static_cast<double>(p.widthAmount) - smoothWidthAmount);
    smoothClipThresh     += smoothAlpha * (cachedClipThreshTarget - smoothClipThresh);
    stretchSmooth        += smoothAlpha * (static_cast<double>(p.stretchHz) - stretchSmooth);

    // 3. Band-split side-bands (Linkwitz-Riley 4th-order phase-coherent crossover!)
    double lowL = 0.0, lowR = 0.0;
    double midL = inL, midR = inR;
    double highL = 0.0, highR = 0.0;

    if (p.lowBypassOn && p.highBypassOn) {
        threeBandSplit.processStereo(inL, inR, lowL, lowR, midL, midR, highL, highR);
    } else if (p.lowBypassOn) {
        lowSplit.processStereo(inL, inR, lowL, lowR, midL, midR);
    } else if (p.highBypassOn) {
        highSplit.processStereo(inL, inR, midL, midR, highL, highR);
    }

    // Fast path when Stack == x0 (bypass main comb/phaser processing completely!)
    double processedL = midL;
    double processedR = midR;

    if (p.stack > 0) {
        // 4. Stretch UP (+f_stretch Hz single-sideband frequency shift)
        const bool useStretch = (stretchSmooth > 0.05);
        double procInL = midL;
        double procInR = midR;

        if (useStretch) {
            stretchPhasor.setPhaseIncrement(kTwoPi * stretchSmooth / sampleRate);
            double upIL, upQL, upIR, upQR;
            stretchUpL.process(midL, upIL, upQL);
            stretchUpR.process(midR, upIR, upQR);
            procInL = upIL * stretchPhasor.re - upQL * stretchPhasor.im;
            procInR = upIR * stretchPhasor.re - upQR * stretchPhasor.im;
        }

        // 5. Inject Feedback return (causal delay >= 1 sample)
        const double fbTapL = fbDelayL.readBeforePush(smoothFbDelaySamples);
        const double fbTapR = fbDelayR.readBeforePush(smoothFbDelaySamples);

        double curL = procInL * cachedFbCompGain + fbTapL * smoothFbGain;
        double curR = procInR * cachedFbCompGain + fbTapR * smoothFbGain;

        // Precompute phase rotation cos/sin ONCE for all stacks (shared coherent phase!)
        const double cosPhi = std::cos(totalPhaseRad);
        const double sinPhi = std::sin(totalPhaseRad);

        // Positive delay -> wet delayed; Negative delay -> dry delayed
        const double wetDelaySamps = (smoothDelaySamples > 0.0) ?  smoothDelaySamples : 0.0;
        const double dryDelaySamps = (smoothDelaySamples < 0.0) ? -smoothDelaySamples : 0.0;

        // Fractional allpass stage count (0..32)
        const double clampedW = std::clamp(smoothWidthAmount, 0.0, static_cast<double>(kMaxAllpassStages));
        const int    intStages = static_cast<int>(clampedW);
        const double fracStage = clampedW - static_cast<double>(intStages);
        const bool   hasFrac   = (fracStage > 1e-5 && intStages < kMaxAllpassStages);

        const int numStacks = std::clamp(p.stack, 1, kMaxStacks);

        // 6. Run Stacked UltraComb Stages (x1..x4)
        for (int s = 0; s < numStacks; ++s) {
            auto& st = stages[static_cast<size_t>(s)];

            // Dry parallel path: optional dry delay + matched Hilbert-I branch (exact phase alignment!)
            st.dryDelayL.push(curL);
            st.dryDelayR.push(curR);
            const double dDelayedL = (dryDelaySamps > 1e-4) ? st.dryDelayL.read(dryDelaySamps) : curL;
            const double dDelayedR = (dryDelaySamps > 1e-4) ? st.dryDelayR.read(dryDelaySamps) : curR;
            const double dryAlignedL = st.dryHilbertL.process(dDelayedL);
            const double dryAlignedR = st.dryHilbertR.process(dDelayedR);

            // Wet parallel path: Allpass Disperser cascade (0..32, fractional crossfaded)
            double apOutL = curL;
            double apOutR = curR;
            for (int k = 0; k < intStages; ++k) {
                apOutL = st.apL[static_cast<size_t>(k)].processAllpass(apOutL, allpassCoeffs);
                apOutR = st.apR[static_cast<size_t>(k)].processAllpass(apOutR, allpassCoeffs);
            }
            if (hasFrac) {
                const double nextL = st.apL[static_cast<size_t>(intStages)].processAllpass(apOutL, allpassCoeffs);
                const double nextR = st.apR[static_cast<size_t>(intStages)].processAllpass(apOutR, allpassCoeffs);
                apOutL += fracStage * (nextL - apOutL);
                apOutR += fracStage * (nextR - apOutR);
            }

            // Optional wet channel delay
            st.wetDelayL.push(apOutL);
            st.wetDelayR.push(apOutR);
            const double wDelayedL = (wetDelaySamps > 1e-4) ? st.wetDelayL.read(wetDelaySamps) : apOutL;
            const double wDelayedR = (wetDelaySamps > 1e-4) ? st.wetDelayR.read(wetDelaySamps) : apOutR;

            // Hilbert analytic signal + continuous barberpole phase rotation!
            double wIL, wQL, wIR, wQR;
            st.wetHilbertL.process(wDelayedL, wIL, wQL);
            st.wetHilbertR.process(wDelayedR, wIR, wQR);

            const double wRotL = wIL * cosPhi - wQL * sinPhi;
            const double wRotR = wIR * cosPhi - wQR * sinPhi;

            // Recombine dry & wet parallel paths (0.5 normalization = 0 dB unity at Phase=0, Delay=0, Width=0!)
            curL = 0.5 * (dryAlignedL + wRotL);
            curR = 0.5 * (dryAlignedR + wRotR);
        }

        // 7. Utility: Hard Clipper (applied to Ultracomb's wet signal BEFORE feedback return!)
        peakHoldL = std::max(peakHoldL, static_cast<float>(std::abs(curL)));
        peakHoldR = std::max(peakHoldR, static_cast<float>(std::abs(curR)));
        if (++meterCounter >= 256) {
            clipperMeterL.store(peakHoldL, std::memory_order_relaxed);
            clipperMeterR.store(peakHoldR, std::memory_order_relaxed);
            peakHoldL *= 0.85f;
            peakHoldR *= 0.85f;
            meterCounter = 0;
        }

        if (p.clipperEnabled) {
            curL = std::clamp(curL, -smoothClipThresh, smoothClipThresh);
            curR = std::clamp(curR, -smoothClipThresh, smoothClipThresh);
        } else {
            // NaN/Inf & speaker protection ceiling (+24 dBFS) even when clipper is disabled
            if (!std::isfinite(curL)) curL = 0.0;
            if (!std::isfinite(curR)) curR = 0.0;
            curL = std::clamp(curL, -16.0, 16.0);
            curR = std::clamp(curR, -16.0, 16.0);
        }

        // 8. Utility: DC Blocker on wet signal
        if (p.dcFilterEnabled) {
            const double yL = curL - dcX1L + dcR * dcY1L;
            dcX1L = curL; dcY1L = yL; curL = yL;
            const double yR = curR - dcX1R + dcR * dcY1R;
            dcX1R = curR; dcY1R = yR; curR = yR;
        }

        // Push into feedback delay line for next cycle
        fbDelayL.push(curL);
        fbDelayR.push(curR);

        // 9. Stretch DOWN (-f_stretch Hz) back to exact original pitch!
        if (useStretch) {
            double dnIL, dnQL, dnIR, dnQR;
            stretchDownL.process(curL, dnIL, dnQL);
            stretchDownR.process(curR, dnIR, dnQR);
            curL = dnIL * stretchPhasor.re + dnQL * stretchPhasor.im;
            curR = dnIR * stretchPhasor.re + dnQR * stretchPhasor.im;
            stretchPhasor.advance();
        }

        // 10. Wet Gain & Dry/Wet Mix (applies ONLY to processed band!)
        const double wetOutL = curL * smoothWetGain;
        const double wetOutR = curR * smoothWetGain;
        processedL = midL * (1.0 - smoothMix) + wetOutL * smoothMix;
        processedR = midR * (1.0 - smoothMix) + wetOutR * smoothMix;
    } else {
        // Keep feedback lines flushed when stack == 0
        fbDelayL.push(0.0);
        fbDelayR.push(0.0);
    }

    // 11. Recombine side-bands (optionally routing bypassed side-bands around the FX rack!)
    outMainL = processedL;
    outMainR = processedR;
    outBypassFxL = 0.0;
    outBypassFxR = 0.0;

    if (p.lowBypassOn) {
        if (lowBypassFx) { outBypassFxL += lowL; outBypassFxR += lowR; }
        else             { outMainL     += lowL; outMainR     += lowR; }
    }
    if (p.highBypassOn) {
        if (highBypassFx) { outBypassFxL += highL; outBypassFxR += highR; }
        else              { outMainL     += highL; outMainR     += highR; }
    }
}

} // namespace ultracomb
