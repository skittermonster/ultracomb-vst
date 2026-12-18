#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters/ParamIDs.h"
#include "Parameters/ModulationMatrix.h"
#include "Parameters/PresetManager.h"
#include "DSP/LFOEngine.h"
#include "DSP/UltraCombEngine.h"
#include "DSP/FxRack.h"
#include "DSP/SpectrogramAnalyzer.h"
#include <array>
#include <atomic>

namespace ultracomb {

class UltraCombAudioProcessor : public juce::AudioProcessor {
public:
    UltraCombAudioProcessor();
    ~UltraCombAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "UltraComb"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Accessors for UI & tests
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    ModulationMatrix&                   getModMatrix() noexcept { return modMatrix; }
    std::array<CustomLFO, 4>&           getLFOs() noexcept { return lfos; }
    TriggerEngine&                      getTriggerEngine() noexcept { return triggerEngine; }
    UltraCombEngine&                    getCombEngine() noexcept { return combEngine; }
    FxRack&                             getFxRack() noexcept { return fxRack; }
    SpectrogramAnalyzer&                getSpectrogram() noexcept { return spectrogram; }
    PresetManager&                      getPresetManager() noexcept { return presetManager; }

    // Live stereo output meters (0..1+ linear peak)
    float getOutputPeakL() const noexcept { return outPeakL.load(std::memory_order_relaxed); }
    float getOutputPeakR() const noexcept { return outPeakR.load(std::memory_order_relaxed); }
    double getCurrentSampleRate() const noexcept { return currentSampleRate; }

    // Evaluate modulated physical value of any destination given current normalized base + mod offset
    float getModulatedValue(ModDest dst, float baseNorm, float modOffset) const noexcept;

private:
    void cacheParameterPointers();

    juce::AudioProcessorValueTreeState apvts;
    ModulationMatrix modMatrix;
    std::array<CustomLFO, 4> lfos;
    TriggerEngine triggerEngine;
    UltraCombEngine combEngine;
    FxRack fxRack;
    SpectrogramAnalyzer spectrogram;
    PresetManager presetManager;

    double currentSampleRate = 48000.0;
    double smoothBypassMix = 1.0; // 1.0 = active, 0.0 = bypassed (clickless crossfade)
    double smoothOutGain = 1.0;

    // Cached ranged parameter pointers for O(1) lock-free audio-thread normalization/denormalization
    std::array<juce::RangedAudioParameter*, kNumModDests> modDestParams {};

    // Fast raw atomic parameter pointers
    std::atomic<float>* pBypass = nullptr;
    std::atomic<float>* pLowBypassOn = nullptr;
    std::atomic<float>* pLowBypassFx = nullptr;
    std::atomic<float>* pHighBypassOn = nullptr;
    std::atomic<float>* pHighBypassFx = nullptr;
    std::atomic<float>* pStack = nullptr;
    std::atomic<float>* pPhaserRateMode = nullptr;
    std::atomic<float>* pPhaserTrigMode = nullptr;
    std::atomic<float>* pPhaserRateSync = nullptr;
    std::atomic<float>* pFbEnabled = nullptr;
    std::atomic<float>* pFbPolarity = nullptr;
    std::atomic<float>* pClipperEnabled = nullptr;
    std::atomic<float>* pDcFilterEnabled = nullptr;

    std::array<std::atomic<float>*, 4> pLfoRateMode {};
    std::array<std::atomic<float>*, 4> pLfoTrigMode {};
    std::array<std::atomic<float>*, 4> pLfoRateSync {};
    std::array<std::atomic<float>*, 4> pLfoOffset {};
    std::array<std::atomic<float>*, 4> pLfoSmooth {};

    std::atomic<float>* pFxFilterOn = nullptr;
    std::atomic<float>* pFxFilterType = nullptr;
    std::atomic<float>* pFxDistortOn = nullptr;
    std::atomic<float>* pFxDistortType = nullptr;
    std::atomic<float>* pFxOttOn = nullptr;
    std::atomic<float>* pFxOttLowGain = nullptr;
    std::atomic<float>* pFxOttMidGain = nullptr;
    std::atomic<float>* pFxOttHighGain = nullptr;
    std::atomic<float>* pFxOttStack = nullptr;
    std::atomic<float>* pFxEqOn = nullptr;
    std::atomic<float>* pFxEqLoType = nullptr;
    std::atomic<float>* pFxEqHiType = nullptr;

    std::atomic<float>* pTrigSource = nullptr;
    std::atomic<float>* pTrigGain = nullptr;
    std::atomic<float>* pTrigAttack = nullptr;
    std::atomic<float>* pTrigRelease = nullptr;
    std::atomic<float>* pTrigThresh = nullptr;

    // Output meters
    float meterHoldL = 0.0f, meterHoldR = 0.0f;
    int   meterCount = 0;
    std::atomic<float> outPeakL { 0.0f };
    std::atomic<float> outPeakR { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UltraCombAudioProcessor)
};

} // namespace ultracomb
