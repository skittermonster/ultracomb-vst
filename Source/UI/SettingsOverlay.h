#pragma once
#include "UltraLookAndFeel.h"
#include "ModWidgets.h"
#include "../PluginProcessor.h"
#include <array>
#include <memory>

namespace ultracomb {

// Floating SETTINGS -> TRIGGER popover overlay matching settings.png!
class SettingsOverlay : public juce::Component {
public:
    explicit SettingsOverlay(UltraCombAudioProcessor& proc);

    void refreshVisuals();
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    UltraCombAudioProcessor& processor;
    std::unique_ptr<UltraReadout> gainReadout, attackReadout, releaseReadout;
    std::array<TriggerEngine::HistoryPoint, TriggerEngine::kHistorySize> envHist {};

    juce::Rectangle<float> lockRect, audioTabRect, midiTabRect, envGraphRect;
    bool draggingThresh = false;
};

} // namespace ultracomb
