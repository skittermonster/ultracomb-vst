#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/UltraLookAndFeel.h"
#include "UI/HeaderPanel.h"
#include "UI/VisualizerPanel.h"
#include "UI/MainControlsPanel.h"
#include "UI/LFOPanel.h"
#include "UI/FxRackPanel.h"
#include "UI/PresetsPanel.h"
#include "UI/SettingsOverlay.h"
#include "UI/AboutOverlay.h"

namespace ultracomb {

class UltraCombAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::DragAndDropContainer,
                                      private juce::Timer {
public:
    static constexpr int kBaseW = 640;
    static constexpr int kBaseH = 722;

    explicit UltraCombAudioProcessorEditor(UltraCombAudioProcessor& proc);
    ~UltraCombAudioProcessorEditor() override;

    void setActiveView(ActiveView view);
    void setMainSubTab(MainControlsPanel::SubTab tab);
    void setSettingsOpen(bool open);
    void setAboutOpen(bool open);

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void timerCallback() override;

    UltraCombAudioProcessor& processor;
    UltraLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 500 };

    // Scalable root canvas (renders cleanly at 640x722 base and scales proportionally on window resize!)
    juce::Component rootCanvas;
    HeaderPanel       headerPanel;
    VisualizerPanel   visualizerPanel;
    MainControlsPanel mainControlsPanel;
    LFOPanel          lfoPanel;
    FxRackPanel       fxRackPanel;
    PresetsPanel      presetsPanel;
    SettingsOverlay   settingsOverlay;
    AboutOverlay      aboutOverlay;

    ActiveView currentView = ActiveView::Main;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UltraCombAudioProcessorEditor)
};

} // namespace ultracomb
