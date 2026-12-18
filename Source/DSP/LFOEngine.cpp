#include "LFOEngine.h"
#include <cmath>
#include <algorithm>

namespace ultracomb {

std::vector<LFOPoint> makeLFOCurvePreset(LFOCurvePreset preset) {
    switch (preset) {
        case LFOCurvePreset::Sine:
            return {
                { 0.0f,  0.5f,  0.25f },
                { 0.25f, 1.0f, -0.25f },
                { 0.5f,  0.5f,  0.25f },
                { 0.75f, 0.0f, -0.25f },
                { 1.0f,  0.5f,  0.0f  }
            };
        case LFOCurvePreset::RampDown:
            return {
                { 0.0f, 1.0f, 0.0f },
                { 1.0f, 0.0f, 0.0f }
            };
        case LFOCurvePreset::RampUp:
            return {
                { 0.0f, 0.0f, 0.0f },
                { 1.0f, 1.0f, 0.0f }
            };
        case LFOCurvePreset::Triangle:
            return {
                { 0.0f, 0.0f, 0.0f },
                { 0.5f, 1.0f, 0.0f },
                { 1.0f, 0.0f, 0.0f }
            };
        case LFOCurvePreset::Square:
            return {
                { 0.0f,    1.0f, 0.0f },
                { 0.499f,  1.0f, 0.0f },
                { 0.501f,  0.0f, 0.0f },
                { 1.0f,    0.0f, 0.0f }
            };
        case LFOCurvePreset::Pluck:
            return {
                { 0.0f, 1.0f, -0.65f },
                { 1.0f, 0.0f,  0.0f  }
            };
        case LFOCurvePreset::HalfSine:
            return {
                { 0.0f, 0.0f,  0.45f },
                { 0.5f, 1.0f, -0.45f },
                { 1.0f, 0.0f,  0.0f  }
            };
        case LFOCurvePreset::Bump:
            return {
                { 0.0f,  0.0f,  0.0f  },
                { 0.25f, 0.0f,  0.5f  },
                { 0.5f,  1.0f, -0.5f  },
                { 0.75f, 0.0f,  0.0f  },
                { 1.0f,  0.0f,  0.0f  }
            };
        case LFOCurvePreset::DoublePeak:
            return {
                { 0.0f,  0.0f,  0.35f },
                { 0.25f, 1.0f, -0.35f },
                { 0.5f,  0.2f,  0.35f },
                { 0.75f, 0.85f,-0.35f },
                { 1.0f,  0.0f,  0.0f  }
            };
        case LFOCurvePreset::RandomSteps:
            return {
                { 0.0f,   0.85f, 0.0f }, { 0.249f, 0.85f, 0.0f },
                { 0.251f, 0.30f, 0.0f }, { 0.499f, 0.30f, 0.0f },
                { 0.501f, 0.95f, 0.0f }, { 0.749f, 0.95f, 0.0f },
                { 0.751f, 0.15f, 0.0f }, { 1.0f,   0.15f, 0.0f }
            };
    }
    return makeLFOCurvePreset(LFOCurvePreset::Sine);
}

CustomLFO::CustomLFO() {
    points = makeLFOCurvePreset(LFOCurvePreset::Sine);
    bakeTableLocked();
}

void CustomLFO::prepare(double sr) {
    sampleRate = std::max(8000.0, sr);
}

void CustomLFO::reset() {
    freePhase = 0.0;
    triggeredPhase = 0.0;
    envelopeDone = false;
    const auto& tbl = tables[static_cast<size_t>(activeTableIdx.load(std::memory_order_acquire))];
    smoothedVal = tbl[0];
}

void CustomLFO::setPoints(const std::vector<LFOPoint>& newPts) {
    juce::ScopedLock sl(pointLock);
    points = newPts;
    if (points.size() < 2)
        points = makeLFOCurvePreset(LFOCurvePreset::Sine);
    std::sort(points.begin(), points.end(), [](const LFOPoint& a, const LFOPoint& b) {
        return a.x < b.x;
    });
    points.front().x = 0.0f;
    points.back().x  = 1.0f;
    for (auto& pt : points) {
        pt.x = std::clamp(pt.x, 0.0f, 1.0f);
        pt.y = std::clamp(pt.y, 0.0f, 1.0f);
        pt.tension = std::clamp(pt.tension, -0.99f, 0.99f);
    }
    bakeTableLocked();
}

std::vector<LFOPoint> CustomLFO::getPoints() const {
    juce::ScopedLock sl(pointLock);
    return points;
}

void CustomLFO::bakeTableLocked() {
    const int nextIdx = 1 - activeTableIdx.load(std::memory_order_relaxed);
    auto& dst = tables[static_cast<size_t>(nextIdx)];
    for (int i = 0; i <= kTableSize; ++i) {
        const float ph = static_cast<float>(i) / static_cast<float>(kTableSize);
        dst[static_cast<size_t>(i)] = evaluateLFOCurve(points, ph);
    }
    activeTableIdx.store(nextIdx, std::memory_order_release);
}

float CustomLFO::processSample(double rateHz, double cyclesPerBeat, RateMode rateMode,
                               TriggerMode trigMode, float offset, float smooth,
                               double bpm, bool isPlaying, double ppqPos, double sr) noexcept {
    const double effHz = (rateMode == RateMode::Hertz)
        ? std::max(0.001, rateHz)
        : std::max(0.001, (bpm / 60.0) * cyclesPerBeat);

    const double phaseInc = effHz / std::max(8000.0, sr);
    double phase = 0.0;

    if (trigMode == TriggerMode::Sync) {
        if (rateMode != RateMode::Hertz && isPlaying) {
            phase = std::fmod(ppqPos * cyclesPerBeat, 1.0);
            if (phase < 0.0) phase += 1.0;
            freePhase = phase;
        } else {
            phase = freePhase;
            freePhase += phaseInc;
            if (freePhase >= 1.0) freePhase -= std::floor(freePhase);
        }
        phase = std::fmod(phase + static_cast<double>(offset), 1.0);
    } else if (trigMode == TriggerMode::Retrigger) {
        phase = std::fmod(triggeredPhase + static_cast<double>(offset), 1.0);
        triggeredPhase += phaseInc;
        if (triggeredPhase >= 1.0) triggeredPhase -= std::floor(triggeredPhase);
    } else { // Envelope: single shot from offset -> end, holds final point!
        if (!envelopeDone) {
            phase = std::min(1.0, triggeredPhase + static_cast<double>(offset));
            triggeredPhase += phaseInc;
            if (triggeredPhase + static_cast<double>(offset) >= 1.0) {
                phase = 1.0;
                envelopeDone = true;
            }
        } else {
            phase = 1.0;
        }
    }

    // Lock-free O(1) wavetable lookup
    const auto& tbl = tables[static_cast<size_t>(activeTableIdx.load(std::memory_order_acquire))];
    const double fIdx = std::clamp(phase, 0.0, 1.0) * static_cast<double>(kTableSize);
    const int i0 = std::min(kTableSize - 1, static_cast<int>(fIdx));
    const double frac = fIdx - static_cast<double>(i0);
    const double rawVal = tbl[static_cast<size_t>(i0)] * (1.0 - frac)
                        + tbl[static_cast<size_t>(i0 + 1)] * frac;

    // Optional smoothing (0.0 = sample-accurate instantaneous!)
    if (smooth <= 0.0005f) {
        smoothedVal = rawVal;
    } else {
        // Exponential mapping: smooth 0..1 -> time constant 0.2ms .. 80ms
        const double tauSec = 0.0002 * std::pow(400.0, static_cast<double>(smooth));
        const double coeff = 1.0 - std::exp(-1.0 / (tauSec * std::max(8000.0, sr)));
        smoothedVal += coeff * (rawVal - smoothedVal);
    }

    uiPhase.store(static_cast<float>(phase), std::memory_order_relaxed);
    uiValue.store(static_cast<float>(smoothedVal), std::memory_order_relaxed);
    return static_cast<float>(smoothedVal);
}

juce::var CustomLFO::toVar() const {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("grid", gridDivs.load(std::memory_order_relaxed));
    juce::Array<juce::var> ptsArr;
    auto pts = getPoints();
    for (const auto& pt : pts) {
        auto* p = new juce::DynamicObject();
        p->setProperty("x", static_cast<double>(pt.x));
        p->setProperty("y", static_cast<double>(pt.y));
        p->setProperty("t", static_cast<double>(pt.tension));
        ptsArr.add(juce::var(p));
    }
    obj->setProperty("points", ptsArr);
    return juce::var(obj);
}

void CustomLFO::fromVar(const juce::var& v) {
    if (auto* obj = v.getDynamicObject()) {
        if (obj->hasProperty("grid"))
            setGridDivisions(static_cast<int>(obj->getProperty("grid")));
        if (auto* arr = obj->getProperty("points").getArray()) {
            std::vector<LFOPoint> pts;
            pts.reserve(static_cast<size_t>(arr->size()));
            for (const auto& item : *arr) {
                if (auto* p = item.getDynamicObject()) {
                    pts.push_back({
                        static_cast<float>(static_cast<double>(p->getProperty("x"))),
                        static_cast<float>(static_cast<double>(p->getProperty("y"))),
                        static_cast<float>(static_cast<double>(p->getProperty("t")))
                    });
                }
            }
            if (pts.size() >= 2)
                setPoints(pts);
        }
    }
}

// ---------------- TriggerEngine ----------------

void TriggerEngine::prepare(double sr) {
    sampleRate = std::max(8000.0, sr);
    histStride = std::max(64, static_cast<int>(sampleRate / 90.0)); // ~90 columns/sec -> ~2.8s window
    reset();
}

void TriggerEngine::reset() {
    envState = 0.0;
    aboveThreshold = false;
    retriggerCooldown = 0;
    midiPulseCounter = 0;
    histSampleAccum = 0;
    histPeakEnv = 0.0f;
    histAnyTrig = false;
    history.fill({});
    histWriteIdx.store(0, std::memory_order_relaxed);
}

bool TriggerEngine::processAudioSample(float inL, float inR, float gainDb,
                                       float attackMs, float releaseMs, float threshold) noexcept {
    if (midiPulseCounter > 0) --midiPulseCounter;

    const double gainLin = std::pow(10.0, static_cast<double>(gainDb) / 20.0);
    const double peak = std::max(std::abs(static_cast<double>(inL)),
                                 std::abs(static_cast<double>(inR))) * gainLin;
    const double clampedPeak = std::min(1.0, peak);

    const double attCoeff = 1.0 - std::exp(-1.0 / (std::max(0.1, static_cast<double>(attackMs)) * 0.001 * sampleRate));
    const double relCoeff = 1.0 - std::exp(-1.0 / (std::max(1.0, static_cast<double>(releaseMs)) * 0.001 * sampleRate));

    if (clampedPeak > envState)
        envState += attCoeff * (clampedPeak - envState);
    else
        envState += relCoeff * (clampedPeak - envState);

    if (retriggerCooldown > 0)
        --retriggerCooldown;

    const double thr = std::clamp(static_cast<double>(threshold), 0.01, 0.99);
    const double hysteresis = thr * 0.80;

    bool fired = false;
    if (!aboveThreshold && envState >= thr && retriggerCooldown == 0) {
        aboveThreshold = true;
        fired = true;
        retriggerCooldown = static_cast<int>(sampleRate * 0.015); // 15 ms minimum debounce
    } else if (aboveThreshold && envState < hysteresis) {
        aboveThreshold = false;
    }

    histPeakEnv = std::max(histPeakEnv, static_cast<float>(envState));
    histAnyTrig = histAnyTrig || fired;
    if (++histSampleAccum >= histStride) {
        const int idx = histWriteIdx.load(std::memory_order_relaxed);
        history[static_cast<size_t>(idx)] = { histPeakEnv, histAnyTrig };
        histWriteIdx.store((idx + 1) % kHistorySize, std::memory_order_release);
        histSampleAccum = 0;
        histPeakEnv = 0.0f;
        histAnyTrig = false;
    }

    return fired;
}

void TriggerEngine::copyHistory(std::array<HistoryPoint, kHistorySize>& dest) const noexcept {
    const int head = histWriteIdx.load(std::memory_order_acquire);
    for (int i = 0; i < kHistorySize; ++i) {
        dest[static_cast<size_t>(i)] = history[static_cast<size_t>((head + i) % kHistorySize)];
    }
}

} // namespace ultracomb
