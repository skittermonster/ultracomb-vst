#pragma once
#include "UltraLookAndFeel.h"
#include "ModWidgets.h"
#include "HeaderPanel.h"
#include "../PluginProcessor.h"
#include <memory>

namespace ultracomb {

// Reusable Rate Box (used in both Phaser Rate and LFO Rate!)
class RateControlBox : public juce::Component,
                       public juce::DragAndDropTarget {
public:
    RateControlBox(juce::AudioProcessorValueTreeState& apvts,
                   ModulationMatrix& modMatrix,
                   const char* rateModeID,
                   const char* trigModeID,
                   const char* rateHzID,
                   const char* rateSyncID,
                   ModDest rateModDest,
                   bool isBipolarPhaser);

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
    juce::RangedAudioParameter* pMode = nullptr;
    juce::RangedAudioParameter* pTrig = nullptr;
    juce::RangedAudioParameter* pHz   = nullptr;
    juce::RangedAudioParameter* pSync = nullptr;
    ModDest modDest;
    bool bipolar = false;
    bool isDragHover = false;
    bool draggingVal = false;
    float dragStartNorm = 0.0f;

    juce::Rectangle<float> modeBtnRect, trigBtnRect, valAreaRect;
};

// Interactive 3-in-1 WIDTH control (Allpass Phase Curve + Freq/Pinch XY + x0..32 Fractional Stage Box + mod drop targets!)
class WidthControlWidget : public juce::Component,
                           public juce::DragAndDropTarget {
public:
    explicit WidthControlWidget(UltraCombAudioProcessor& proc);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDragEnter(const SourceDetails& d) override { updateDragHoverZone(d.localPosition); }
    void itemDragMove(const SourceDetails& d) override  { updateDragHoverZone(d.localPosition); }
    void itemDragExit(const SourceDetails&) override    { dragZone = HoverZone::None; repaint(); }
    void itemDropped(const SourceDetails& details) override;

private:
    enum class HoverZone { None, Freq, Pinch, Amount };
    void updateDragHoverZone(juce::Point<int> pt);

    UltraCombAudioProcessor& processor;
    juce::Rectangle<float> curveRect, stackRect, pinchDotRect, freqDotRect;
    HoverZone dragZone = HoverZone::None;
    enum class ActiveDrag { None, XY, Stack } activeDrag = ActiveDrag::None;
    float dragStartStack = 8.0f;
};

// Interactive Feedback X-Y Pad (Delay X, Amount Y — displays gray unmodulated ring + glowing cyan modulated ring!)
class FeedbackXYPad : public juce::Component {
public:
    explicit FeedbackXYPad(UltraCombAudioProcessor& proc);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    void setFromPoint(juce::Point<float> pt);
    UltraCombAudioProcessor& processor;
};

// Main Controls section with PHASER | FEEDBACK sub-tabs
class MainControlsPanel : public juce::Component {
public:
    explicit MainControlsPanel(UltraCombAudioProcessor& proc);

    enum class SubTab { Phaser, Feedback };
    void setSubTab(SubTab t);
    SubTab getSubTab() const noexcept { return subTab; }

    void refreshVisuals();
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    UltraCombAudioProcessor& processor;
    SubTab subTab = SubTab::Phaser;

    // Phaser controls
    std::unique_ptr<RateControlBox>     rateBox;
    std::unique_ptr<UltraKnob>          phaseKnob;
    std::unique_ptr<UltraKnob>          delayKnob;
    std::unique_ptr<WidthControlWidget> widthWidget;

    // Feedback controls
    std::unique_ptr<FeedbackXYPad>     fbPad;
    std::unique_ptr<UltraSlider>       fbAmountSlider;
    std::unique_ptr<UltraSlider>       fbDelaySlider;
    std::unique_ptr<StereoMeterSlider> clipperSlider;

    // Click rects
    juce::Rectangle<float> tabPhaserRect, tabFeedbackRect, cardRect;
    juce::Rectangle<float> fbPowerDotRect, fbPlusRect, fbMinusRect;
    juce::Rectangle<float> clipPowerDotRect, dcToggleRect;
};

} // namespace ultracomb
