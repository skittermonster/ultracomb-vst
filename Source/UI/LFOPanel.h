#pragma once
#include "UltraLookAndFeel.h"
#include "ModWidgets.h"
#include "MainControlsPanel.h"
#include "../PluginProcessor.h"
#include <array>
#include <memory>

namespace ultracomb {

// Interactive breakpoint + tension curve editor for CustomLFO
class LFOCurveEditor : public juce::Component {
public:
    LFOCurveEditor(UltraCombAudioProcessor& proc, int lfoIdx);

    void setLfoIndex(int idx);
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    juce::Point<float> ptToScreen(float x, float y) const noexcept;
    juce::Point<float> screenToPt(juce::Point<float> s) const noexcept;
    void showContextMenu();

    UltraCombAudioProcessor& processor;
    int lfoIndex = 0;

    enum class DragKind { None, Anchor, Tension };
    DragKind dragKind = DragKind::None;
    int dragIdx = -1;
    float dragStartTension = 0.0f;

    static inline std::vector<LFOPoint> clipboardCurve;
};

// Individual LFO Tab header (clickable to select, draggable to assign modulation, displays mod mini-knobs!)
class LFOTabHeader : public juce::Component {
public:
    LFOTabHeader(UltraCombAudioProcessor& proc, int lfoIdx);

    void setSelected(bool sel) { selected = sel; repaint(); }
    void refreshModBadges();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    std::function<void(int)> onSelect;

private:
    UltraCombAudioProcessor& processor;
    int index = 0;
    bool selected = false;
    bool dragStarted = false;
    std::vector<std::unique_ptr<ModBadgeMiniKnob>> badges;
};

class LFOPanel : public juce::Component {
public:
    explicit LFOPanel(UltraCombAudioProcessor& proc);

    void selectLFO(int idx);
    void refreshVisuals();

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    UltraCombAudioProcessor& processor;
    int selectedIdx = 0;
    uint32_t lastModVer = 0;

    std::array<std::unique_ptr<LFOTabHeader>, 4>   tabs;
    std::array<std::unique_ptr<RateControlBox>, 4> rateBoxes;
    std::array<std::unique_ptr<UltraSlider>, 4>    offsetSliders;
    std::array<std::unique_ptr<UltraSlider>, 4>    smoothSliders;
    std::unique_ptr<LFOCurveEditor>                curveEditor;
};

} // namespace ultracomb
