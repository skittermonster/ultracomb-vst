#pragma once
#include "UltraLookAndFeel.h"
#include "../Parameters/ParamIDs.h"
#include "../Parameters/ModulationMatrix.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ultracomb {

// Drag-and-drop identifier prefix for modulation routing (e.g. "MOD_SRC:4" for LFO1)
inline juce::String makeModDragDesc(ModSource src) {
    return "MOD_SRC:" + juce::String(static_cast<int>(src));
}

inline bool parseModDragDesc(const juce::var& desc, ModSource& outSrc) {
    const juce::String s = desc.toString();
    if (!s.startsWith("MOD_SRC:")) return false;
    const int idx = s.fromFirstOccurrenceOf(":", false, false).getIntValue();
    if (idx < 0 || idx >= kNumModSources) return false;
    outSrc = static_cast<ModSource>(idx);
    return true;
}

// Small circular pie-chart modulation-amount mini-knob (appears under Macros, in LFO tabs, and around Width!)
// - Drag vertically to adjust bipolar modulation depth (-100% .. +100%)
// - Double-click (or right-click -> Remove) deletes the modulation route!
// - Hover displays tooltip "ParamName: +XX.X%"
class ModBadgeMiniKnob : public juce::Component, public juce::SettableTooltipClient {
public:
    ModBadgeMiniKnob(ModulationMatrix& matrix, ModSource src, ModDest dst);

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    ModSource getSource() const noexcept { return source; }
    ModDest   getDest()   const noexcept { return dest; }

private:
    void updateTooltip();

    ModulationMatrix& modMatrix;
    ModSource source;
    ModDest   dest;
    float dragStartAmt = 0.0f;
};

// Sleek Ultracomb rotary knob supporting:
// - Standard 270 deg unipolar, bipolar center-zero (like Delay, Out, Gain), or full 360 deg ring (like Phase!)
// - Real-time cyan modulation indicator arc
// - Drag-and-drop modulation drop target (drop any Macro or LFO directly onto it!)
// - Double-click to reset, Right-click menu (Reset + Clear Modulations)
// - Shift-drag fine adjustment
class UltraKnob : public juce::Component,
                  public juce::DragAndDropTarget,
                  public juce::SettableTooltipClient {
public:
    enum class Style { Unipolar, Bipolar, Full360 };

    UltraKnob(juce::AudioProcessorValueTreeState& apvts,
              ModulationMatrix& modMatrix,
              const char* paramID,
              ModDest modDest,
              const juce::String& labelText,
              Style knobStyle = Style::Unipolar);

    void setFormatFn(std::function<juce::String(float)> fn) { formatFn = std::move(fn); }
    void setEnabledVisual(bool active) { activeVisual = active; repaint(); }
    void setLabelVisible(bool vis) { showLabel = vis; repaint(); }
    void setLabelText(const juce::String& t) { label = t; repaint(); }
    void setAccentWhenZero(bool v) { accentAlways = v; repaint(); }

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    // DragAndDropTarget
    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDragEnter(const SourceDetails&) override { isDragHover = true; repaint(); }
    void itemDragExit(const SourceDetails&) override  { isDragHover = false; repaint(); }
    void itemDropped(const SourceDetails& details) override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    ModulationMatrix& modMatrix;
    juce::RangedAudioParameter* param = nullptr;
    ModDest modDest;
    juce::String label;
    Style style;
    bool activeVisual = true;
    bool showLabel = true;
    bool accentAlways = false;
    bool isDragHover = false;
    bool isDragging = false;
    float dragStartNorm = 0.0f;
    std::function<juce::String(float)> formatFn;
};

// Sleek horizontal capsule slider (used for Feedback Amount/Delay, LFO Offset/Smooth)
class UltraSlider : public juce::Component,
                    public juce::DragAndDropTarget,
                    public juce::SettableTooltipClient {
public:
    UltraSlider(juce::AudioProcessorValueTreeState& apvts,
                ModulationMatrix& modMatrix,
                const char* paramID,
                ModDest modDest,
                const juce::String& labelText);

    void setEnabledVisual(bool active) { activeVisual = active; repaint(); }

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
    juce::String label;
    bool activeVisual = true;
    bool isDragHover = false;
    float dragStartNorm = 0.0f;
};

// Draggable inline numeric readout (used for STRETCH, STACK, WET GAIN, MIX, Trigger Gain/Attack/Release)
class UltraReadout : public juce::Component,
                     public juce::DragAndDropTarget,
                     public juce::SettableTooltipClient {
public:
    UltraReadout(juce::AudioProcessorValueTreeState& apvts,
                 ModulationMatrix& modMatrix,
                 const char* paramID,
                 ModDest modDest,
                 const juce::String& labelText,
                 std::function<juce::String(float)> formatter,
                 bool discreteSteps = false,
                 bool labelOnTop = false);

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
    juce::String label;
    std::function<juce::String(float)> formatFn;
    bool discrete = false;
    bool lblTop = false;
    bool isDragHover = false;
    float dragStartNorm = 0.0f;
};

} // namespace ultracomb
