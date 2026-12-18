#pragma once
#include "UltraLookAndFeel.h"
#include "ModWidgets.h"
#include "../PluginProcessor.h"
#include <array>
#include <memory>

namespace ultracomb {

enum class ActiveView { Main, FX, Presets };

// Horizontal stereo level meter + draggable output gain handle (top-right of header, also reused in Clipper!)
class StereoMeterSlider : public juce::Component,
                          public juce::DragAndDropTarget {
public:
    StereoMeterSlider(juce::AudioProcessorValueTreeState& apvts,
                      ModulationMatrix& modMatrix,
                      const char* paramID,
                      ModDest modDest,
                      std::function<std::pair<float, float>()> meterFn);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDragEnter(const SourceDetails&) override { isDragHover = true; repaint(); }
    void itemDragExit(const SourceDetails&) override  { isDragHover = false; repaint(); }
    void itemDropped(const SourceDetails& details) override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    ModulationMatrix& modMatrix;
    juce::RangedAudioParameter* param = nullptr;
    ModDest modDest;
    std::function<std::pair<float, float>()> getLevels;
    bool isDragHover = false;
    float dragStartNorm = 0.66f;
    float smoothL = 0.0f, smoothR = 0.0f;
};

// One macro slot: rotary knob + renamable label + drag-to-assign strip + mini mod-amount pie knobs!
class MacroSlotComponent : public juce::Component {
public:
    MacroSlotComponent(UltraCombAudioProcessor& proc, int macroIdx);

    void refreshModBadges();
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    void beginRename();

    UltraCombAudioProcessor& processor;
    int index = 0;
    std::unique_ptr<UltraKnob> knob;
    std::vector<std::unique_ptr<ModBadgeMiniKnob>> badges;
    std::unique_ptr<juce::TextEditor> renameEditor;
    bool dragStarted = false;
};

class HeaderPanel : public juce::Component {
public:
    HeaderPanel(UltraCombAudioProcessor& proc);

    void setActiveView(ActiveView view);
    void setSettingsOpen(bool open) { settingsOpen = open; repaint(); }
    void refreshFromState();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

    std::function<void(ActiveView)> onViewChanged;
    std::function<void()>           onToggleSettings;
    std::function<void()>           onOpenAbout;
    std::function<void()>           onRequestSavePreset;

private:
    void showPresetMenu();

    UltraCombAudioProcessor& processor;
    ActiveView currentView = ActiveView::Main;
    bool settingsOpen = false;
    uint32_t lastModVer = 0;

    std::unique_ptr<StereoMeterSlider> outMeter;
    std::array<std::unique_ptr<MacroSlotComponent>, 4> macros;

    // Click hit rects calculated in resized()
    juce::Rectangle<float> powerRect, settingsRect, emblemRect;
    juce::Rectangle<float> tabMainRect, tabFxRect, backBtnRect;
    juce::Rectangle<float> diceRect, prevRect, presetNameRect, nextRect, dotsRect;
};

} // namespace ultracomb
