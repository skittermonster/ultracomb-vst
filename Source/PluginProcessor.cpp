#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

namespace ultracomb {

UltraCombAudioProcessor::UltraCombAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input",  juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ULTRACOMB_STATE", createParameterLayout()),
      presetManager(apvts, modMatrix, lfos, fxRack) {
    cacheParameterPointers();
    setLatencySamples(0); // Guaranteed ZERO LATENCY!
}

void UltraCombAudioProcessor::cacheParameterPointers() {
    for (int d = 0; d < kNumModDests; ++d) {
        modDestParams[static_cast<size_t>(d)] = apvts.getParameter(modDestToParamID(static_cast<ModDest>(d)));
    }

    pBypass          = apvts.getRawParameterValue(ParamID::bypass);
    pLowBypassOn     = apvts.getRawParameterValue(ParamID::lowBypassOn);
    pLowBypassFx     = apvts.getRawParameterValue(ParamID::lowBypassFx);
    pHighBypassOn    = apvts.getRawParameterValue(ParamID::highBypassOn);
    pHighBypassFx    = apvts.getRawParameterValue(ParamID::highBypassFx);
    pStack           = apvts.getRawParameterValue(ParamID::stack);
    pPhaserRateMode  = apvts.getRawParameterValue(ParamID::phaserRateMode);
    pPhaserTrigMode  = apvts.getRawParameterValue(ParamID::phaserTrigMode);
    pPhaserRateSync  = apvts.getRawParameterValue(ParamID::phaserRateSync);
    pFbEnabled       = apvts.getRawParameterValue(ParamID::fbEnabled);
    pFbPolarity      = apvts.getRawParameterValue(ParamID::fbPolarity);
    pClipperEnabled  = apvts.getRawParameterValue(ParamID::clipperEnabled);
    pDcFilterEnabled = apvts.getRawParameterValue(ParamID::dcFilterEnabled);

    for (int i = 0; i < 4; ++i) {
        pLfoRateMode[static_cast<size_t>(i)] = apvts.getRawParameterValue(ParamID::lfoRateMode[i]);
        pLfoTrigMode[static_cast<size_t>(i)] = apvts.getRawParameterValue(ParamID::lfoTrigMode[i]);
        pLfoRateSync[static_cast<size_t>(i)] = apvts.getRawParameterValue(ParamID::lfoRateSync[i]);
        pLfoOffset[static_cast<size_t>(i)]   = apvts.getRawParameterValue(ParamID::lfoOffset[i]);
        pLfoSmooth[static_cast<size_t>(i)]   = apvts.getRawParameterValue(ParamID::lfoSmooth[i]);
    }

    pFxFilterOn    = apvts.getRawParameterValue(ParamID::fxFilterOn);
    pFxFilterType  = apvts.getRawParameterValue(ParamID::fxFilterType);
    pFxDistortOn   = apvts.getRawParameterValue(ParamID::fxDistortOn);
    pFxDistortType = apvts.getRawParameterValue(ParamID::fxDistortType);
    pFxOttOn       = apvts.getRawParameterValue(ParamID::fxOttOn);
    pFxOttLowGain  = apvts.getRawParameterValue(ParamID::fxOttLowGain);
    pFxOttMidGain  = apvts.getRawParameterValue(ParamID::fxOttMidGain);
    pFxOttHighGain = apvts.getRawParameterValue(ParamID::fxOttHighGain);
    pFxOttStack    = apvts.getRawParameterValue(ParamID::fxOttStack);
    pFxEqOn        = apvts.getRawParameterValue(ParamID::fxEqOn);
    pFxEqLoType    = apvts.getRawParameterValue(ParamID::fxEqLoType);
    pFxEqHiType    = apvts.getRawParameterValue(ParamID::fxEqHiType);

    pTrigSource  = apvts.getRawParameterValue(ParamID::trigSource);
    pTrigGain    = apvts.getRawParameterValue(ParamID::trigAudioGain);
    pTrigAttack  = apvts.getRawParameterValue(ParamID::trigAudioAttack);
    pTrigRelease = apvts.getRawParameterValue(ParamID::trigAudioRelease);
    pTrigThresh  = apvts.getRawParameterValue(ParamID::trigAudioThresh);
}

void UltraCombAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = std::max(8000.0, sampleRate);
    for (auto& lfo : lfos) lfo.prepare(currentSampleRate);
    triggerEngine.prepare(currentSampleRate);
    combEngine.prepare(currentSampleRate, samplesPerBlock);
    fxRack.prepare(currentSampleRate);
    spectrogram.prepare(currentSampleRate);
    setLatencySamples(0);
}

void UltraCombAudioProcessor::releaseResources() {
    combEngine.reset();
    fxRack.reset();
}

bool UltraCombAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn  = layouts.getMainInputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    return mainIn == mainOut;
}

float UltraCombAudioProcessor::getModulatedValue(ModDest dst, float baseNorm, float modOffset) const noexcept {
    const float clampedNorm = std::clamp(baseNorm + modOffset, 0.0f, 1.0f);
    if (auto* p = modDestParams[static_cast<size_t>(dst)])
        return p->convertFrom0to1(clampedNorm);
    return clampedNorm;
}

void UltraCombAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0) return;

    // 1. Read DAW transport info (for sample-accurate timeline sync!)
    double bpm = 120.0;
    bool isPlaying = false;
    double ppqStart = 0.0;

    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = std::max(20.0, *b);
            isPlaying = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) ppqStart = *ppq;
        }
    }
    const double beatsPerSample = (bpm / 60.0) / currentSampleRate;

    // 2. Collect MIDI Note-On sample timestamps for sample-accurate MIDI triggering
    const bool useMidiTrigger = (pTrigSource->load(std::memory_order_relaxed) >= 0.5f);
    std::array<int, 32> midiNoteOnSamples {};
    int numMidiTrigs = 0;
    if (useMidiTrigger) {
        for (const auto metadata : midiMessages) {
            if (metadata.getMessage().isNoteOn() && numMidiTrigs < 32) {
                midiNoteOnSamples[static_cast<size_t>(numMidiTrigs++)] =
                    std::clamp(metadata.samplePosition, 0, numSamples - 1);
            }
        }
    }
    int nextMidiIdx = 0;

    // 3. Snapshot non-modulated discrete parameters once per block
    const bool  bypassed      = (pBypass->load(std::memory_order_relaxed) > 0.5f);
    const bool  lowBypassOn   = (pLowBypassOn->load(std::memory_order_relaxed) > 0.5f);
    const bool  lowBypassFx   = (pLowBypassFx->load(std::memory_order_relaxed) > 0.5f);
    const bool  highBypassOn  = (pHighBypassOn->load(std::memory_order_relaxed) > 0.5f);
    const bool  highBypassFx  = (pHighBypassFx->load(std::memory_order_relaxed) > 0.5f);
    const int   stackCount    = static_cast<int>(std::lround(pStack->load(std::memory_order_relaxed)));

    const auto  phaserRateMode = static_cast<RateMode>(static_cast<int>(pPhaserRateMode->load(std::memory_order_relaxed)));
    const auto  phaserTrigMode = static_cast<TriggerMode>(static_cast<int>(pPhaserTrigMode->load(std::memory_order_relaxed)));
    const int   phaserSyncIdx  = static_cast<int>(std::lround(pPhaserRateSync->load(std::memory_order_relaxed)));

    const bool  fbEnabled     = (pFbEnabled->load(std::memory_order_relaxed) > 0.5f);
    const bool  fbInvert      = (pFbPolarity->load(std::memory_order_relaxed) > 0.5f);
    const bool  clipperOn     = (pClipperEnabled->load(std::memory_order_relaxed) > 0.5f);
    const bool  dcFilterOn    = (pDcFilterEnabled->load(std::memory_order_relaxed) > 0.5f);

    const float trigGainDb    = pTrigGain->load(std::memory_order_relaxed);
    const float trigAttackMs  = pTrigAttack->load(std::memory_order_relaxed);
    const float trigReleaseMs = pTrigRelease->load(std::memory_order_relaxed);
    const float trigThresh    = pTrigThresh->load(std::memory_order_relaxed);

    std::array<RateMode, 4>    lfoRateModes {};
    std::array<TriggerMode, 4> lfoTrigModes {};
    std::array<int, 4>         lfoSyncIdxs  {};
    std::array<float, 4>       lfoOffsets   {};
    std::array<float, 4>       lfoSmooths   {};
    for (int i = 0; i < 4; ++i) {
        lfoRateModes[static_cast<size_t>(i)] = static_cast<RateMode>(static_cast<int>(pLfoRateMode[static_cast<size_t>(i)]->load(std::memory_order_relaxed)));
        lfoTrigModes[static_cast<size_t>(i)] = static_cast<TriggerMode>(static_cast<int>(pLfoTrigMode[static_cast<size_t>(i)]->load(std::memory_order_relaxed)));
        lfoSyncIdxs[static_cast<size_t>(i)]  = static_cast<int>(std::lround(pLfoRateSync[static_cast<size_t>(i)]->load(std::memory_order_relaxed)));
        lfoOffsets[static_cast<size_t>(i)]   = pLfoOffset[static_cast<size_t>(i)]->load(std::memory_order_relaxed);
        lfoSmooths[static_cast<size_t>(i)]   = pLfoSmooth[static_cast<size_t>(i)]->load(std::memory_order_relaxed);
    }

    // Snapshot normalized base values for all modulatable destinations
    std::array<float, kNumModDests> baseNorm {};
    for (int d = 0; d < kNumModDests; ++d) {
        if (auto* p = modDestParams[static_cast<size_t>(d)])
            baseNorm[static_cast<size_t>(d)] = p->getValue();
    }

    // Prepare reusable structs
    UltraCombParams combP;
    combP.lowBypassOn    = lowBypassOn;
    combP.highBypassOn   = highBypassOn;
    combP.stack          = stackCount;
    combP.phaserRateMode = phaserRateMode;
    combP.phaserTrigMode = phaserTrigMode;
    combP.fbEnabled      = fbEnabled;
    combP.fbInvert       = fbInvert;
    combP.clipperEnabled = clipperOn;
    combP.dcFilterEnabled = dcFilterOn;
    combP.bpm            = bpm;
    combP.isPlaying      = isPlaying;

    FxRackParams fxP;
    fxP.filter.enabled   = (pFxFilterOn->load(std::memory_order_relaxed) > 0.5f);
    fxP.filter.type      = static_cast<FilterFxType>(static_cast<int>(pFxFilterType->load(std::memory_order_relaxed)));
    fxP.distort.enabled  = (pFxDistortOn->load(std::memory_order_relaxed) > 0.5f);
    fxP.distort.type     = static_cast<DistortFxType>(static_cast<int>(pFxDistortType->load(std::memory_order_relaxed)));
    fxP.ott.enabled      = (pFxOttOn->load(std::memory_order_relaxed) > 0.5f);
    fxP.ott.lowGainDb    = pFxOttLowGain->load(std::memory_order_relaxed);
    fxP.ott.midGainDb    = pFxOttMidGain->load(std::memory_order_relaxed);
    fxP.ott.highGainDb   = pFxOttHighGain->load(std::memory_order_relaxed);
    fxP.ott.stack        = static_cast<int>(std::lround(pFxOttStack->load(std::memory_order_relaxed)));
    fxP.eq.enabled       = (pFxEqOn->load(std::memory_order_relaxed) > 0.5f);
    fxP.eq.loType        = static_cast<EqBandType>(static_cast<int>(pFxEqLoType->load(std::memory_order_relaxed)));
    fxP.eq.hiType        = static_cast<EqBandType>(static_cast<int>(pFxEqHiType->load(std::memory_order_relaxed)));

    float* chL = buffer.getWritePointer(0);
    float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : chL;

    std::array<float, kNumModSources> modSrcVals {};
    // Initialize LFO values to their last output for self/cross-LFO rate modulation
    for (int i = 0; i < 4; ++i)
        modSrcVals[static_cast<size_t>(4 + i)] = lfos[static_cast<size_t>(i)].getCurrentValue();

    auto evalDest = [&](ModDest d) noexcept -> float {
        const int idx = static_cast<int>(d);
        const float off = modMatrix.computeModOffset(d, modSrcVals);
        const float n = std::clamp(baseNorm[static_cast<size_t>(idx)] + off, 0.0f, 1.0f);
        modMatrix.setLiveModValue(d, n);
        return modDestParams[static_cast<size_t>(idx)]->convertFrom0to1(n);
    };

    // Sub-block coefficient refresh rate (every 16 samples -> 3000 Hz control rate! Ultra-fast & ultra-smooth!)
    constexpr int kCtrlStep = 16;

    for (int i = 0; i < numSamples; ++i) {
        const float dryInL = chL[i];
        const float dryInR = (numChannels > 1) ? chR[i] : dryInL;
        const double curPpq = ppqStart + static_cast<double>(i) * beatsPerSample;

        // 4. Trigger detection (Audio transient detector runs continuously for Settings waveform!)
        bool trigFired = triggerEngine.processAudioSample(dryInL, dryInR, trigGainDb, trigAttackMs, trigReleaseMs, trigThresh);
        if (useMidiTrigger) {
            trigFired = false;
            while (nextMidiIdx < numMidiTrigs && midiNoteOnSamples[static_cast<size_t>(nextMidiIdx)] <= i) {
                trigFired = true;
                triggerEngine.notifyMidiTrigger();
                ++nextMidiIdx;
            }
        }

        if (trigFired) {
            for (auto& lfo : lfos) lfo.trigger();
            combEngine.triggerPhaser();
        }

        // 5. Evaluate 4 Macros (first pass: base + LFO modulation from previous sample so LFOs can modulate Macros!)
        for (int m = 0; m < 4; ++m) {
            const auto d = static_cast<ModDest>(static_cast<int>(ModDest::Macro1) + m);
            const float off = modMatrix.computeModOffset(d, modSrcVals);
            const float n = std::clamp(baseNorm[static_cast<size_t>(d)] + off, 0.0f, 1.0f);
            modSrcVals[static_cast<size_t>(m)] = n;
            modMatrix.setLiveModValue(d, n);
        }

        // 6. Advance all 4 sample-accurate LFOs (supporting LFO-to-LFO rate modulation!)
        for (int l = 0; l < 4; ++l) {
            const auto rateDest = static_cast<ModDest>(static_cast<int>(ModDest::Lfo1Rate) + l);
            const float rateHz = evalDest(rateDest);
            const double cpb = lfoSyncIndexToCyclesPerBeat(lfoSyncIdxs[static_cast<size_t>(l)],
                                                           lfoRateModes[static_cast<size_t>(l)]);
            modSrcVals[static_cast<size_t>(4 + l)] = lfos[static_cast<size_t>(l)].processSample(
                rateHz, cpb,
                lfoRateModes[static_cast<size_t>(l)],
                lfoTrigModes[static_cast<size_t>(l)],
                lfoOffsets[static_cast<size_t>(l)],
                lfoSmooths[static_cast<size_t>(l)],
                bpm, isPlaying, curPpq, currentSampleRate);
        }

        // 7. Recompute modulated targets & filter coefficients every 16 samples (3 kHz control rate!)
        if ((i & (kCtrlStep - 1)) == 0) {
            combP.lowBypassFreq  = evalDest(ModDest::LowBypassFreq);
            combP.highBypassFreq = evalDest(ModDest::HighBypassFreq);
            combP.stretchHz      = evalDest(ModDest::Stretch);
            combP.wetGainDb      = evalDest(ModDest::WetGain);
            combP.mix            = evalDest(ModDest::Mix);

            combP.phaserRateHz   = evalDest(ModDest::PhaserRate);
            // If tempo-synced and modulated, allow mod to shift speed proportionally
            const float phaserRateMod = modMatrix.computeModOffset(ModDest::PhaserRate, modSrcVals);
            int modSyncIdx = std::clamp(phaserSyncIdx + static_cast<int>(std::lround(phaserRateMod * 8.0f)),
                                        0, kPhaserSyncCount - 1);
            combP.phaserCyclesPerBeat = phaserSyncIndexToCyclesPerBeat(modSyncIdx, phaserRateMode);

            combP.phaserPhase     = evalDest(ModDest::PhaserPhase);
            combP.phaserDelayMs   = evalDest(ModDest::PhaserDelay);
            combP.widthFreqHz     = evalDest(ModDest::WidthFreq);
            combP.widthPinch      = evalDest(ModDest::WidthPinch);
            combP.widthAmount     = evalDest(ModDest::WidthAmount);
            combP.fbAmount        = evalDest(ModDest::FbAmount);
            combP.fbDelayMs       = evalDest(ModDest::FbDelay);
            combP.clipperThreshDb = evalDest(ModDest::ClipperThresh);

            combEngine.updateCoefficients(combP);

            fxP.filter.cutoff  = evalDest(ModDest::FxFilterCutoff);
            fxP.filter.res     = evalDest(ModDest::FxFilterRes);
            fxP.filter.var     = evalDest(ModDest::FxFilterVar);
            fxP.filter.mix     = evalDest(ModDest::FxFilterMix);

            fxP.distort.drive  = evalDest(ModDest::FxDistortDrive);
            fxP.distort.outDb  = evalDest(ModDest::FxDistortOut);
            fxP.distort.mix    = evalDest(ModDest::FxDistortMix);

            fxP.ott.driveDb    = evalDest(ModDest::FxOttDrive);
            fxP.ott.upAmount   = evalDest(ModDest::FxOttUp);
            fxP.ott.downAmount = evalDest(ModDest::FxOttDown);
            fxP.ott.timeScale  = evalDest(ModDest::FxOttTime);
            fxP.ott.mix        = evalDest(ModDest::FxOttMix);

            fxP.eq.loCutoff    = evalDest(ModDest::FxEqLoCutoff);
            fxP.eq.loQ         = evalDest(ModDest::FxEqLoQ);
            fxP.eq.loGainDb    = evalDest(ModDest::FxEqLoGain);
            fxP.eq.hiCutoff    = evalDest(ModDest::FxEqHiCutoff);
            fxP.eq.hiQ         = evalDest(ModDest::FxEqHiQ);
            fxP.eq.hiGainDb    = evalDest(ModDest::FxEqHiGain);

            fxRack.updateCoefficients(fxP);

            const float outGainDb = evalDest(ModDest::OutputGain);
            const double targetOutLin = std::pow(10.0, static_cast<double>(outGainDb) / 20.0);
            smoothOutGain += 0.15 * (targetOutLin - smoothOutGain);
        }

        combP.ppqPos = curPpq;

        // 8. Core UltraComb Engine
        double mainL = 0.0, mainR = 0.0;
        double bypassFxL = 0.0, bypassFxR = 0.0;
        combEngine.processSample(static_cast<double>(dryInL), static_cast<double>(dryInR),
                                 combP, mainL, mainR, bypassFxL, bypassFxR,
                                 lowBypassFx, highBypassFx);

        // 9. Reorderable Post-FX Rack
        fxRack.processSample(mainL, mainR, fxP);

        // Re-add bands that also bypassed FX rack
        double outL = (mainL + bypassFxL) * smoothOutGain;
        double outR = (mainR + bypassFxR) * smoothOutGain;

        // Clickless global bypass crossfade
        const double targetActive = bypassed ? 0.0 : 1.0;
        smoothBypassMix += 0.005 * (targetActive - smoothBypassMix);
        outL = static_cast<double>(dryInL) * (1.0 - smoothBypassMix) + outL * smoothBypassMix;
        outR = static_cast<double>(dryInR) * (1.0 - smoothBypassMix) + outR * smoothBypassMix;

        // Final NaN safety
        const float fL = std::isfinite(outL) ? static_cast<float>(outL) : 0.0f;
        const float fR = std::isfinite(outR) ? static_cast<float>(outR) : 0.0f;

        chL[i] = fL;
        if (numChannels > 1) chR[i] = fR;

        // 10. Feed live spectrogram & stereo output meters
        spectrogram.pushSample(0.5f * (fL + fR));
        meterHoldL = std::max(meterHoldL, std::abs(fL));
        meterHoldR = std::max(meterHoldR, std::abs(fR));
        if (++meterCount >= 256) {
            outPeakL.store(meterHoldL, std::memory_order_relaxed);
            outPeakR.store(meterHoldR, std::memory_order_relaxed);
            meterHoldL *= 0.84f;
            meterHoldR *= 0.84f;
            meterCount = 0;
        }
    }
}

void UltraCombAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    const juce::String json = presetManager.serializeCurrentStateToJson();
    destData.reset();
    destData.append(json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void UltraCombAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (!data || sizeInBytes <= 0) return;
    const juce::String json = juce::String::fromUTF8(static_cast<const char*>(data), sizeInBytes);
    presetManager.restoreStateFromJson(json, false);
}

juce::AudioProcessorEditor* UltraCombAudioProcessor::createEditor() {
    return new UltraCombAudioProcessorEditor(*this);
}

} // namespace ultracomb

#if !defined(ULTRACOMB_HEADLESS_TEST)
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new ultracomb::UltraCombAudioProcessor();
}
#endif
