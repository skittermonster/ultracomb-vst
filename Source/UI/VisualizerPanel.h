#pragma once
#include "UltraLookAndFeel.h"
#include "ModWidgets.h"
#include "../PluginProcessor.h"
#include <array>
#include <memory>

namespace ultracomb {

// Scrolling waterfall spectrogram + Low/High Side-Band Bypass controls + STRETCH / STACK / WET GAIN / MIX readouts!
class VisualizerPanel : public juce::Component {
public:
    explicit VisualizerPanel(UltraCombAudioProcessor& proc);

    void tickVisualizer(); // called at 60 fps from Editor timer
    void seedDemoPattern(); // optional: fills initial waterfall with current filter transfer response so it's immediately alive!

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;

private:
    float freqToX(float hz) const noexcept;
    float xToFreq(float x) const noexcept;
    juce::Colour mapEnergyToColor(float energy, bool bypassed) const noexcept;
    void pushSpectrogramRow(const std::array<float, SpectrogramAnalyzer::kFFTSize / 2>* fftDb, float rms);

    UltraCombAudioProcessor& processor;

    // Scrolling waterfall image buffer (width = 320 log-freq columns, height = 112 time rows)
    static constexpr int kSpecW = 320;
    static constexpr int kSpecH = 112;
    juce::Image waterfallImg;
    std::array<float, SpectrogramAnalyzer::kFFTSize / 2> fftMags {};
    double previewPhaseRad = 0.0;

    std::unique_ptr<UltraReadout> stretchReadout;
    std::unique_ptr<UltraReadout> stackReadout;
    std::unique_ptr<UltraReadout> wetGainReadout;
    std::unique_ptr<UltraReadout> mixReadout;

    juce::Rectangle<float> specBounds;
    juce::Rectangle<float> lowToggleBtn, highToggleBtn;

    enum class DragHandle { None, LowCut, HighCut };
    DragHandle activeDrag = DragHandle::None;
};

} // namespace ultracomb
