#pragma once
#include "UltraLookAndFeel.h"
#include "ModWidgets.h"
#include "../PluginProcessor.h"
#include <array>
#include <memory>

namespace ultracomb {

// Base draggable FX module card (handles power dot, dot-grip drag reorder, card frame)
class FxModuleCard : public juce::Component {
public:
    FxModuleCard(UltraCombAudioProcessor& proc, FxModuleId id, const char* enabledParamID);

    FxModuleId getModuleId() const noexcept { return moduleId; }
    bool isModuleEnabled() const noexcept;

    virtual void refreshVisuals() { repaint(); }

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

    std::function<void(FxModuleCard*, int deltaY)> onDragReorder;
    std::function<void(FxModuleCard*)>             onDragFinished;

protected:
    UltraCombAudioProcessor& processor;
    FxModuleId moduleId;
    juce::RangedAudioParameter* pEnabled = nullptr;
    juce::Rectangle<float> powerDotRect, gripRect;
    bool draggingCard = false;
};

// 1. FILTER FX Card
class FilterFxCard : public FxModuleCard {
public:
    explicit FilterFxCard(UltraCombAudioProcessor& proc);
    void refreshVisuals() override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    std::unique_ptr<UltraKnob> cutoffKnob, resKnob, varKnob, mixKnob;
    juce::Rectangle<float> dropdownRect, prevTypeRect, nextTypeRect, graphRect;
};

// 2. DISTORT FX Card
class DistortFxCard : public FxModuleCard {
public:
    explicit DistortFxCard(UltraCombAudioProcessor& proc);
    void refreshVisuals() override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    std::unique_ptr<UltraKnob> driveKnob, outKnob, mixKnob;
    juce::Rectangle<float> dropdownRect, prevTypeRect, nextTypeRect, graphRect;
};

// 3. OTT FX Card
class OttFxCard : public FxModuleCard {
public:
    explicit OttFxCard(UltraCombAudioProcessor& proc);
    void refreshVisuals() override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    std::unique_ptr<UltraKnob> driveKnob, upKnob, downKnob, timeKnob, mixKnob;
    std::array<juce::Rectangle<float>, 3> bandRects; // 0=High, 1=Mid, 2=Low
    juce::Rectangle<float> stackRect;
    int dragBand = -1;
    bool draggingStack = false;
    float dragStartStack = 1.0f;
};

// 4. EQ FX Card
class EqFxCard : public FxModuleCard {
public:
    explicit EqFxCard(UltraCombAudioProcessor& proc);
    void refreshVisuals() override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    void selectBand(bool hi);
    juce::Point<float> bandNodePos(bool hi) const noexcept;

    bool selectedHi = true;
    std::unique_ptr<UltraKnob> loCutKnob, loQKnob, loGainKnob;
    std::unique_ptr<UltraKnob> hiCutKnob, hiQKnob, hiGainKnob;

    juce::Rectangle<float> hiTabRect, loTabRect, graphRect;
    std::array<juce::Rectangle<float>, 4> shapeRects;
    int dragBandNode = -1; // 0=Lo, 1=Hi
};

// Container managing the 4 reorderable FX cards top -> down
class FxRackPanel : public juce::Component {
public:
    explicit FxRackPanel(UltraCombAudioProcessor& proc);

    void refreshVisuals();
    void layoutSlots();
    void resized() override { layoutSlots(); }

private:
    UltraCombAudioProcessor& processor;
    std::unique_ptr<FilterFxCard>  filterCard;
    std::unique_ptr<DistortFxCard> distortCard;
    std::unique_ptr<OttFxCard>     ottCard;
    std::unique_ptr<EqFxCard>      eqCard;
    FxModuleCard* cardForId(FxModuleId id) noexcept;
};

} // namespace ultracomb
