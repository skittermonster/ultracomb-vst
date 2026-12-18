#include "FxRackPanel.h"
#include <cmath>

namespace ultracomb {

// ==================== FxModuleCard Base ====================

FxModuleCard::FxModuleCard(UltraCombAudioProcessor& proc, FxModuleId id, const char* enabledParamID)
    : processor(proc), moduleId(id) {
    pEnabled = proc.getAPVTS().getParameter(enabledParamID);
}

bool FxModuleCard::isModuleEnabled() const noexcept {
    return pEnabled && pEnabled->getValue() > 0.5f;
}

void FxModuleCard::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(b, 10.0f);
    g.setColour(draggingCard ? Colors::cyan : Colors::border);
    g.drawRoundedRectangle(b.reduced(0.5f), 10.0f, draggingCard ? 1.5f : 1.0f);

    const bool on = isModuleEnabled();
    powerDotRect = { 14.0f, 14.0f, 14.0f, 14.0f };
    gripRect     = { 14.0f, 44.0f, 92.0f, 14.0f };

    if (on) {
        g.setColour(Colors::cyan);
        g.fillEllipse(powerDotRect);
    } else {
        g.setColour(Colors::trackMid.withAlpha(0.6f));
        g.drawEllipse(powerDotRect, 1.3f);
    }

    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(on ? Colors::textPrimary : Colors::textSecondary);
    g.drawText(fxModuleName(moduleId), 36, 11, 78, 20, juce::Justification::centredLeft, false);

    // 2-row dot grip handle for drag-and-drop reordering (matching effects.png!)
    UltraLookAndFeel::drawDotGrip(g, gripRect, 11, 2, Colors::insetBg.brighter(0.14f));
}

void FxModuleCard::mouseDown(const juce::MouseEvent& e) {
    if (powerDotRect.expanded(5.0f).contains(e.position) && pEnabled) {
        pEnabled->beginChangeGesture();
        pEnabled->setValueNotifyingHost(isModuleEnabled() ? 0.0f : 1.0f);
        pEnabled->endChangeGesture();
        refreshVisuals();
        return;
    }
    if (e.position.x < 118.0f) {
        draggingCard = true;
        toFront(false);
        repaint();
    }
}

void FxModuleCard::mouseDrag(const juce::MouseEvent& e) {
    if (draggingCard && onDragReorder)
        onDragReorder(this, e.getDistanceFromDragStartY());
}

void FxModuleCard::mouseUp(const juce::MouseEvent&) {
    if (draggingCard) {
        draggingCard = false;
        if (onDragFinished) onDragFinished(this);
        repaint();
    }
}

// ==================== 1. FilterFxCard ====================

FilterFxCard::FilterFxCard(UltraCombAudioProcessor& proc)
    : FxModuleCard(proc, FxModuleId::Filter, ParamID::fxFilterOn) {
    auto& a = proc.getAPVTS();
    auto& m = proc.getModMatrix();
    cutoffKnob = std::make_unique<UltraKnob>(a, m, ParamID::fxFilterCutoff, ModDest::FxFilterCutoff, "Cutoff");
    resKnob    = std::make_unique<UltraKnob>(a, m, ParamID::fxFilterRes,    ModDest::FxFilterRes,    "Res");
    varKnob    = std::make_unique<UltraKnob>(a, m, ParamID::fxFilterVar,    ModDest::FxFilterVar,    "Morph");
    mixKnob    = std::make_unique<UltraKnob>(a, m, ParamID::fxFilterMix,    ModDest::FxFilterMix,    "Mix");
    for (auto* k : { cutoffKnob.get(), resKnob.get(), varKnob.get(), mixKnob.get() })
        addAndMakeVisible(*k);
}

void FilterFxCard::refreshVisuals() {
    const bool on = isModuleEnabled();
    const auto type = static_cast<FilterFxType>(static_cast<int>(
        processor.getAPVTS().getRawParameterValue(ParamID::fxFilterType)->load()));
    varKnob->setLabelText(filterFxVarLabel(type));
    for (auto* k : { cutoffKnob.get(), resKnob.get(), varKnob.get(), mixKnob.get() })
        k->setEnabledVisual(on);
    repaint();
}

void FilterFxCard::resized() {
    const float h = static_cast<float>(getHeight());
    dropdownRect = { 126.0f, 8.0f, 98.0f, (h - 16.0f) * 0.52f };
    prevTypeRect = { 126.0f, dropdownRect.getBottom(), 49.0f, (h - 16.0f) * 0.48f };
    nextTypeRect = { 175.0f, dropdownRect.getBottom(), 49.0f, (h - 16.0f) * 0.48f };
    graphRect    = { 224.0f, 8.0f, 96.0f, h - 16.0f };

    const int ky = 8;
    const int kh = getHeight() - 12;
    cutoffKnob->setBounds(334, ky, 48, kh);
    resKnob->setBounds(390, ky, 48, kh);
    varKnob->setBounds(446, ky, 48, kh);
    mixKnob->setBounds(getWidth() - 62, ky, 48, kh);
}

void FilterFxCard::paint(juce::Graphics& g) {
    FxModuleCard::paint(g);
    const bool on = isModuleEnabled();
    auto& apvts = processor.getAPVTS();
    const auto type = static_cast<FilterFxType>(static_cast<int>(apvts.getRawParameterValue(ParamID::fxFilterType)->load()));

    auto combined = dropdownRect.getUnion(prevTypeRect).getUnion(graphRect);
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(combined, 6.0f);

    // Dropdown text & arrows
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(on ? Colors::textPrimary : Colors::textSecondary);
    g.drawText(filterFxTypeName(type), dropdownRect.reduced(8.0f, 0.0f), juce::Justification::centredLeft, true);
    UltraLookAndFeel::drawChevronDown(g, dropdownRect.withLeft(dropdownRect.getRight() - 18.0f), on ? Colors::textSecondary : Colors::textMuted);

    g.setColour(Colors::textSecondary);
    g.drawText("<", prevTypeRect, juce::Justification::centred, false);
    g.drawText(">", nextTypeRect, juce::Justification::centred, false);

    // Live filter magnitude response curve
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(graphRect.reduced(1.0f), 5.0f);
        g.reduceClipRegion(clip);

        g.setColour(Colors::border.withAlpha(0.4f));
        g.drawVerticalLine(static_cast<int>(graphRect.getCentreX()), graphRect.getY(), graphRect.getBottom());
        g.drawHorizontalLine(static_cast<int>(graphRect.getCentreY()), graphRect.getX(), graphRect.getRight());

        FilterFxParams fp;
        fp.enabled = true;
        fp.type = type;
        auto& mod = processor.getModMatrix();
        auto getLive = [&](ModDest d, const char* id) {
            auto* p = apvts.getParameter(id);
            return p ? p->convertFrom0to1(!mod.getRoutesForDest(d).empty() ? mod.getLiveModValue(d) : p->getValue()) : 0.0f;
        };
        fp.cutoff = getLive(ModDest::FxFilterCutoff, ParamID::fxFilterCutoff);
        fp.res    = getLive(ModDest::FxFilterRes,    ParamID::fxFilterRes);
        fp.var    = getLive(ModDest::FxFilterVar,    ParamID::fxFilterVar);

        juce::Path curve, fill;
        fill.startNewSubPath(graphRect.getX(), graphRect.getBottom());
        const int steps = static_cast<int>(graphRect.getWidth());
        for (int i = 0; i <= steps; ++i) {
            const float nx = static_cast<float>(i) / static_cast<float>(std::max(1, steps));
            const float f = 20.0f * std::pow(1000.0f, nx);
            const float db = FilterFX::computeMagnitudeDb(f, fp, processor.getCurrentSampleRate());
            const float ny = std::clamp((db + 24.0f) / 42.0f, 0.0f, 1.0f);
            const float px = graphRect.getX() + nx * graphRect.getWidth();
            const float py = graphRect.getBottom() - ny * graphRect.getHeight();
            if (i == 0) curve.startNewSubPath(px, py); else curve.lineTo(px, py);
            fill.lineTo(px, py);
        }
        fill.lineTo(graphRect.getRight(), graphRect.getBottom());
        fill.closeSubPath();

        if (on) {
            g.setColour(Colors::cyanFill);
            g.fillPath(fill);
        }
        g.setColour(on ? Colors::cyan : Colors::textMuted);
        g.strokePath(curve, juce::PathStrokeType(1.4f));
    }

    g.setColour(Colors::border);
    g.drawRoundedRectangle(combined.reduced(0.5f), 6.0f, 1.0f);
    g.drawHorizontalLine(static_cast<int>(dropdownRect.getBottom()), combined.getX(), graphRect.getX());
    g.drawVerticalLine(static_cast<int>(prevTypeRect.getRight()), dropdownRect.getBottom(), combined.getBottom());
    g.drawVerticalLine(static_cast<int>(graphRect.getX()), combined.getY(), combined.getBottom());
}

void FilterFxCard::mouseDown(const juce::MouseEvent& e) {
    auto* pType = processor.getAPVTS().getParameter(ParamID::fxFilterType);
    const int count = static_cast<int>(FilterFxType::Count);
    if (dropdownRect.contains(e.position) && pType) {
        juce::PopupMenu menu;
        const int cur = static_cast<int>(std::lround(pType->convertFrom0to1(pType->getValue())));
        for (int i = 0; i < count; ++i)
            menu.addItem(i + 1, filterFxTypeName(static_cast<FilterFxType>(i)), true, i == cur);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, pType](int res) {
            if (res >= 1) {
                pType->setValueNotifyingHost(pType->convertTo0to1(static_cast<float>(res - 1)));
                refreshVisuals();
            }
        });
        return;
    }
    if ((prevTypeRect.contains(e.position) || nextTypeRect.contains(e.position)) && pType) {
        int cur = static_cast<int>(std::lround(pType->convertFrom0to1(pType->getValue())));
        cur = (cur + (nextTypeRect.contains(e.position) ? 1 : count - 1)) % count;
        pType->setValueNotifyingHost(pType->convertTo0to1(static_cast<float>(cur)));
        refreshVisuals();
        return;
    }
    FxModuleCard::mouseDown(e);
}

// ==================== 2. DistortFxCard ====================

DistortFxCard::DistortFxCard(UltraCombAudioProcessor& proc)
    : FxModuleCard(proc, FxModuleId::Distort, ParamID::fxDistortOn) {
    auto& a = proc.getAPVTS();
    auto& m = proc.getModMatrix();
    driveKnob = std::make_unique<UltraKnob>(a, m, ParamID::fxDistortDrive, ModDest::FxDistortDrive, "Drive");
    outKnob   = std::make_unique<UltraKnob>(a, m, ParamID::fxDistortOut,   ModDest::FxDistortOut,   "Out", UltraKnob::Style::Bipolar);
    mixKnob   = std::make_unique<UltraKnob>(a, m, ParamID::fxDistortMix,   ModDest::FxDistortMix,   "Mix");
    for (auto* k : { driveKnob.get(), outKnob.get(), mixKnob.get() })
        addAndMakeVisible(*k);
}

void DistortFxCard::refreshVisuals() {
    const bool on = isModuleEnabled();
    for (auto* k : { driveKnob.get(), outKnob.get(), mixKnob.get() })
        k->setEnabledVisual(on);
    repaint();
}

void DistortFxCard::resized() {
    const float h = static_cast<float>(getHeight());
    dropdownRect = { 126.0f, 8.0f, 98.0f, (h - 16.0f) * 0.52f };
    prevTypeRect = { 126.0f, dropdownRect.getBottom(), 49.0f, (h - 16.0f) * 0.48f };
    nextTypeRect = { 175.0f, dropdownRect.getBottom(), 49.0f, (h - 16.0f) * 0.48f };
    graphRect    = { 224.0f, 8.0f, 96.0f, h - 16.0f };

    const int ky = 8, kh = getHeight() - 12;
    driveKnob->setBounds(334, ky, 48, kh);
    outKnob->setBounds(390, ky, 48, kh);
    mixKnob->setBounds(getWidth() - 62, ky, 48, kh);
}

void DistortFxCard::paint(juce::Graphics& g) {
    FxModuleCard::paint(g);
    const bool on = isModuleEnabled();
    auto& apvts = processor.getAPVTS();
    const auto type = static_cast<DistortFxType>(static_cast<int>(apvts.getRawParameterValue(ParamID::fxDistortType)->load()));

    auto combined = dropdownRect.getUnion(prevTypeRect).getUnion(graphRect);
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(combined, 6.0f);

    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(on ? Colors::textPrimary : Colors::textSecondary);
    g.drawText(distortFxTypeName(type), dropdownRect.reduced(8.0f, 0.0f), juce::Justification::centredLeft, true);
    UltraLookAndFeel::drawChevronDown(g, dropdownRect.withLeft(dropdownRect.getRight() - 18.0f), on ? Colors::textSecondary : Colors::textMuted);

    g.setColour(Colors::textSecondary);
    g.drawText("<", prevTypeRect, juce::Justification::centred, false);
    g.drawText(">", nextTypeRect, juce::Justification::centred, false);

    // Live waveshaper transfer curve (matching distort.png!)
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(graphRect.reduced(1.0f), 5.0f);
        g.reduceClipRegion(clip);

        g.setColour(Colors::border.withAlpha(0.4f));
        g.drawVerticalLine(static_cast<int>(graphRect.getCentreX()), graphRect.getY(), graphRect.getBottom());
        g.drawHorizontalLine(static_cast<int>(graphRect.getCentreY()), graphRect.getX(), graphRect.getRight());

        auto& mod = processor.getModMatrix();
        auto* pDrv = apvts.getParameter(ParamID::fxDistortDrive);
        const float drv = pDrv ? pDrv->convertFrom0to1(!mod.getRoutesForDest(ModDest::FxDistortDrive).empty()
                                                       ? mod.getLiveModValue(ModDest::FxDistortDrive) : pDrv->getValue()) : 0.35f;

        juce::Path curve, fill;
        const float cy = graphRect.getCentreY();
        const float hh = graphRect.getHeight() * 0.44f;
        fill.startNewSubPath(graphRect.getX(), cy);
        const int steps = static_cast<int>(graphRect.getWidth());
        // Normalize visual scale so curve fills graph nicely
        const double autoComp = 1.0 / (1.0 + drv * 0.55);
        for (int i = 0; i <= steps; ++i) {
            const double x = -1.0 + 2.0 * static_cast<double>(i) / static_cast<double>(std::max(1, steps));
            const double y = std::clamp(DistortFX::shapeSample(x, type, drv) / autoComp, -1.05, 1.05);
            const float px = graphRect.getX() + static_cast<float>(i);
            const float py = cy - static_cast<float>(y) * hh;
            if (i == 0) curve.startNewSubPath(px, py); else curve.lineTo(px, py);
            fill.lineTo(px, py);
        }
        fill.lineTo(graphRect.getRight(), cy);
        fill.closeSubPath();

        if (on) {
            g.setColour(Colors::cyanFill);
            g.fillPath(fill);
        }
        g.setColour(on ? Colors::cyan : Colors::textMuted);
        g.strokePath(curve, juce::PathStrokeType(1.4f));
    }

    g.setColour(Colors::border);
    g.drawRoundedRectangle(combined.reduced(0.5f), 6.0f, 1.0f);
    g.drawHorizontalLine(static_cast<int>(dropdownRect.getBottom()), combined.getX(), graphRect.getX());
    g.drawVerticalLine(static_cast<int>(prevTypeRect.getRight()), dropdownRect.getBottom(), combined.getBottom());
    g.drawVerticalLine(static_cast<int>(graphRect.getX()), combined.getY(), combined.getBottom());
}

void DistortFxCard::mouseDown(const juce::MouseEvent& e) {
    auto* pType = processor.getAPVTS().getParameter(ParamID::fxDistortType);
    const int count = static_cast<int>(DistortFxType::Count);
    if (dropdownRect.contains(e.position) && pType) {
        juce::PopupMenu menu;
        const int cur = static_cast<int>(std::lround(pType->convertFrom0to1(pType->getValue())));
        for (int i = 0; i < count; ++i)
            menu.addItem(i + 1, distortFxTypeName(static_cast<DistortFxType>(i)), true, i == cur);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, pType](int res) {
            if (res >= 1) {
                pType->setValueNotifyingHost(pType->convertTo0to1(static_cast<float>(res - 1)));
                refreshVisuals();
            }
        });
        return;
    }
    if ((prevTypeRect.contains(e.position) || nextTypeRect.contains(e.position)) && pType) {
        int cur = static_cast<int>(std::lround(pType->convertFrom0to1(pType->getValue())));
        cur = (cur + (nextTypeRect.contains(e.position) ? 1 : count - 1)) % count;
        pType->setValueNotifyingHost(pType->convertTo0to1(static_cast<float>(cur)));
        refreshVisuals();
        return;
    }
    FxModuleCard::mouseDown(e);
}

// ==================== 3. OttFxCard ====================

OttFxCard::OttFxCard(UltraCombAudioProcessor& proc)
    : FxModuleCard(proc, FxModuleId::OTT, ParamID::fxOttOn) {
    auto& a = proc.getAPVTS();
    auto& m = proc.getModMatrix();
    driveKnob = std::make_unique<UltraKnob>(a, m, ParamID::fxOttDrive, ModDest::FxOttDrive, "Drive", UltraKnob::Style::Bipolar);
    upKnob    = std::make_unique<UltraKnob>(a, m, ParamID::fxOttUp,    ModDest::FxOttUp,    "Up",    UltraKnob::Style::Bipolar);
    downKnob  = std::make_unique<UltraKnob>(a, m, ParamID::fxOttDown,  ModDest::FxOttDown,  "Down",  UltraKnob::Style::Bipolar);
    timeKnob  = std::make_unique<UltraKnob>(a, m, ParamID::fxOttTime,  ModDest::FxOttTime,  "Time",  UltraKnob::Style::Bipolar);
    mixKnob   = std::make_unique<UltraKnob>(a, m, ParamID::fxOttMix,   ModDest::FxOttMix,   "Mix");
    for (auto* k : { driveKnob.get(), upKnob.get(), downKnob.get(), timeKnob.get(), mixKnob.get() })
        addAndMakeVisible(*k);
}

void OttFxCard::refreshVisuals() {
    const bool on = isModuleEnabled();
    for (auto* k : { driveKnob.get(), upKnob.get(), downKnob.get(), timeKnob.get(), mixKnob.get() })
        k->setEnabledVisual(on);
    repaint();
}

void OttFxCard::resized() {
    const float barX = 126.0f;
    const float barW = 148.0f;
    const float barH = 14.0f;
    const float startY = 10.0f;
    for (int i = 0; i < 3; ++i)
        bandRects[static_cast<size_t>(i)] = { barX, startY + static_cast<float>(i) * (barH + 4.0f), barW, barH };

    const int ky = 8, kh = getHeight() - 12;
    driveKnob->setBounds(284, ky, 46, kh);
    upKnob->setBounds(336, ky, 46, kh);
    downKnob->setBounds(388, ky, 46, kh);
    timeKnob->setBounds(440, ky, 46, kh);
    stackRect = { 494.0f, 12.0f, 38.0f, 36.0f };
    mixKnob->setBounds(getWidth() - 62, ky, 48, kh);
}

void OttFxCard::paint(juce::Graphics& g) {
    FxModuleCard::paint(g);
    const bool on = isModuleEnabled();
    auto& apvts = processor.getAPVTS();
    const auto& ott = processor.getFxRack().getOtt();

    const char* bandParamIDs[3] = { ParamID::fxOttHighGain, ParamID::fxOttMidGain, ParamID::fxOttLowGain };

    // 3 interactive multiband bars (High, Mid, Low — matching ott.png!)
    for (int i = 0; i < 3; ++i) {
        auto r = bandRects[static_cast<size_t>(i)];
        auto* p = apvts.getParameter(bandParamIDs[i]);
        const float threshNorm = p ? p->getValue() : 0.5f;
        const float lvl = on ? ott.getBandLevel(i) : 0.0f;

        g.setColour(Colors::insetBg);
        g.fillRoundedRectangle(r, 3.0f);

        // Operating window zone highlight
        if (on) {
            g.setColour(Colors::cyanFill);
            g.fillRoundedRectangle(r.withTrimmedLeft(r.getWidth() * std::max(0.0f, threshNorm - 0.14f)), 3.0f);
        }

        // Live cyan signal level strip
        if (lvl > 0.01f) {
            g.setColour(Colors::cyan);
            g.fillRoundedRectangle(r.getX() + 1.0f, r.getCentreY() - 1.5f, (r.getWidth() - 2.0f) * lvl, 3.0f, 1.5f);
        }

        // Draggable white threshold bar handle
        const float tx = r.getX() + 4.0f + threshNorm * (r.getWidth() - 8.0f);
        g.setColour(on ? Colors::textPrimary : Colors::textMuted);
        g.fillRect(tx - 1.0f, r.getY() + 2.5f, 2.0f, r.getHeight() - 5.0f);

        g.setColour(Colors::border);
        g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, 1.0f);
    }

    // Stack box ("x1" .. "x3")
    const int st = static_cast<int>(std::lround(apvts.getRawParameterValue(ParamID::fxOttStack)->load()));
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(stackRect, 5.0f);
    g.setColour(Colors::border);
    g.drawRoundedRectangle(stackRect.reduced(0.5f), 5.0f, 1.0f);
    g.setFont(juce::Font(juce::FontOptions(12.5f)));
    g.setColour(on ? Colors::textPrimary : Colors::textSecondary);
    g.drawText("x" + juce::String(st), stackRect, juce::Justification::centred, false);

    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.setColour(on ? Colors::textSecondary : Colors::textMuted);
    g.drawText("Stack", stackRect.getX() - 4.0f, stackRect.getBottom() + 2.0f, stackRect.getWidth() + 8.0f, 14.0f,
               juce::Justification::centred, false);
}

void OttFxCard::mouseDown(const juce::MouseEvent& e) {
    const char* bandParamIDs[3] = { ParamID::fxOttHighGain, ParamID::fxOttMidGain, ParamID::fxOttLowGain };
    for (int i = 0; i < 3; ++i) {
        if (bandRects[static_cast<size_t>(i)].contains(e.position)) {
            dragBand = i;
            if (auto* p = processor.getAPVTS().getParameter(bandParamIDs[i])) {
                p->beginChangeGesture();
                const float n = std::clamp((e.position.x - bandRects[static_cast<size_t>(i)].getX()) / bandRects[static_cast<size_t>(i)].getWidth(), 0.0f, 1.0f);
                p->setValueNotifyingHost(n);
            }
            repaint();
            return;
        }
    }
    if (stackRect.contains(e.position)) {
        draggingStack = true;
        if (auto* p = processor.getAPVTS().getParameter(ParamID::fxOttStack)) {
            dragStartStack = p->convertFrom0to1(p->getValue());
            p->beginChangeGesture();
            // Click cycles 1->2->3->1 if no drag
        }
        return;
    }
    FxModuleCard::mouseDown(e);
}

void OttFxCard::mouseDrag(const juce::MouseEvent& e) {
    const char* bandParamIDs[3] = { ParamID::fxOttHighGain, ParamID::fxOttMidGain, ParamID::fxOttLowGain };
    if (dragBand >= 0) {
        if (auto* p = processor.getAPVTS().getParameter(bandParamIDs[dragBand])) {
            const auto& r = bandRects[static_cast<size_t>(dragBand)];
            const float n = std::clamp((e.position.x - r.getX()) / r.getWidth(), 0.0f, 1.0f);
            p->setValueNotifyingHost(n);
            repaint();
        }
        return;
    }
    if (draggingStack) {
        if (auto* p = processor.getAPVTS().getParameter(ParamID::fxOttStack)) {
            const float next = std::clamp(std::round(dragStartStack - static_cast<float>(e.getDistanceFromDragStartY()) * 0.06f), 1.0f, 3.0f);
            p->setValueNotifyingHost(p->convertTo0to1(next));
            repaint();
        }
        return;
    }
    FxModuleCard::mouseDrag(e);
}

void OttFxCard::mouseUp(const juce::MouseEvent& e) {
    const char* bandParamIDs[3] = { ParamID::fxOttHighGain, ParamID::fxOttMidGain, ParamID::fxOttLowGain };
    if (dragBand >= 0) {
        if (auto* p = processor.getAPVTS().getParameter(bandParamIDs[dragBand])) p->endChangeGesture();
        dragBand = -1;
        return;
    }
    if (draggingStack) {
        if (auto* p = processor.getAPVTS().getParameter(ParamID::fxOttStack)) {
            if (e.getDistanceFromDragStart() < 4) {
                int cur = static_cast<int>(std::lround(p->convertFrom0to1(p->getValue())));
                cur = (cur % 3) + 1;
                p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(cur)));
            }
            p->endChangeGesture();
        }
        draggingStack = false;
        repaint();
        return;
    }
    FxModuleCard::mouseUp(e);
}

void OttFxCard::mouseDoubleClick(const juce::MouseEvent& e) {
    const char* bandParamIDs[3] = { ParamID::fxOttHighGain, ParamID::fxOttMidGain, ParamID::fxOttLowGain };
    for (int i = 0; i < 3; ++i) {
        if (bandRects[static_cast<size_t>(i)].contains(e.position)) {
            if (auto* p = processor.getAPVTS().getParameter(bandParamIDs[i]))
                p->setValueNotifyingHost(p->getDefaultValue());
            repaint();
            return;
        }
    }
}

// ==================== 4. EqFxCard ====================

EqFxCard::EqFxCard(UltraCombAudioProcessor& proc)
    : FxModuleCard(proc, FxModuleId::EQ, ParamID::fxEqOn) {
    auto& a = proc.getAPVTS();
    auto& m = proc.getModMatrix();
    loCutKnob  = std::make_unique<UltraKnob>(a, m, ParamID::fxEqLoCutoff, ModDest::FxEqLoCutoff, "Cutoff");
    loQKnob    = std::make_unique<UltraKnob>(a, m, ParamID::fxEqLoQ,      ModDest::FxEqLoQ,      "Q",    UltraKnob::Style::Bipolar);
    loGainKnob = std::make_unique<UltraKnob>(a, m, ParamID::fxEqLoGain,   ModDest::FxEqLoGain,   "Gain", UltraKnob::Style::Bipolar);

    hiCutKnob  = std::make_unique<UltraKnob>(a, m, ParamID::fxEqHiCutoff, ModDest::FxEqHiCutoff, "Cutoff");
    hiQKnob    = std::make_unique<UltraKnob>(a, m, ParamID::fxEqHiQ,      ModDest::FxEqHiQ,      "Q",    UltraKnob::Style::Bipolar);
    hiGainKnob = std::make_unique<UltraKnob>(a, m, ParamID::fxEqHiGain,   ModDest::FxEqHiGain,   "Gain", UltraKnob::Style::Bipolar);

    for (auto* k : { loCutKnob.get(), loQKnob.get(), loGainKnob.get(), hiCutKnob.get(), hiQKnob.get(), hiGainKnob.get() })
        addChildComponent(*k);

    selectBand(true);
}

void EqFxCard::selectBand(bool hi) {
    selectedHi = hi;
    hiCutKnob->setVisible(hi);  hiQKnob->setVisible(hi);  hiGainKnob->setVisible(hi);
    loCutKnob->setVisible(!hi); loQKnob->setVisible(!hi); loGainKnob->setVisible(!hi);
    refreshVisuals();
}

void EqFxCard::refreshVisuals() {
    const bool on = isModuleEnabled();
    auto& apvts = processor.getAPVTS();
    const auto loT = static_cast<EqBandType>(static_cast<int>(apvts.getRawParameterValue(ParamID::fxEqLoType)->load()));
    const auto hiT = static_cast<EqBandType>(static_cast<int>(apvts.getRawParameterValue(ParamID::fxEqHiType)->load()));

    loCutKnob->setEnabledVisual(on);
    loQKnob->setEnabledVisual(on);
    loGainKnob->setEnabledVisual(on && (loT == EqBandType::Shelf || loT == EqBandType::Bell));

    hiCutKnob->setEnabledVisual(on);
    hiQKnob->setEnabledVisual(on);
    hiGainKnob->setEnabledVisual(on && (hiT == EqBandType::Shelf || hiT == EqBandType::Bell));
    repaint();
}

void EqFxCard::resized() {
    const float h = static_cast<float>(getHeight());
    hiTabRect = { 126.0f, 8.0f, 32.0f, (h - 16.0f) * 0.5f };
    loTabRect = { 126.0f, hiTabRect.getBottom(), 32.0f, (h - 16.0f) * 0.5f };
    graphRect = { 158.0f, 8.0f, 162.0f, h - 16.0f };

    // 2x2 filter type shape icon buttons right of EQ graph (matching eq.png item 3!)
    const float sx = 330.0f, sy = 12.0f, sw = 24.0f, sh = 24.0f;
    shapeRects[0] = { sx,      sy,      sw, sh }; // Cut 12
    shapeRects[1] = { sx + 26, sy,      sw, sh }; // Cut 24
    shapeRects[2] = { sx,      sy + 26, sw, sh }; // Shelf
    shapeRects[3] = { sx + 26, sy + 26, sw, sh }; // Bell

    const int ky = 8, kh = getHeight() - 12;
    for (auto* k : { loCutKnob.get(), hiCutKnob.get() })  k->setBounds(390, ky, 48, kh);
    for (auto* k : { loQKnob.get(),   hiQKnob.get() })    k->setBounds(446, ky, 48, kh);
    for (auto* k : { loGainKnob.get(), hiGainKnob.get() }) k->setBounds(502, ky, 48, kh);
}

juce::Point<float> EqFxCard::bandNodePos(bool hi) const noexcept {
    auto& apvts = processor.getAPVTS();
    const float cut = apvts.getRawParameterValue(hi ? ParamID::fxEqHiCutoff : ParamID::fxEqLoCutoff)->load();
    const float gain = apvts.getRawParameterValue(hi ? ParamID::fxEqHiGain : ParamID::fxEqLoGain)->load();
    const auto type = static_cast<EqBandType>(static_cast<int>(
        apvts.getRawParameterValue(hi ? ParamID::fxEqHiType : ParamID::fxEqLoType)->load()));
    const float nx = std::clamp(std::log10(std::clamp(cut, 20.0f, 20000.0f) / 20.0f) / 3.0f, 0.0f, 1.0f);
    const float effGain = (type == EqBandType::Cut12 || type == EqBandType::Cut24) ? 0.0f : gain;
    const float ny = std::clamp((effGain + 18.0f) / 36.0f, 0.05f, 0.95f);
    return { graphRect.getX() + nx * graphRect.getWidth(), graphRect.getBottom() - ny * graphRect.getHeight() };
}

void EqFxCard::paint(juce::Graphics& g) {
    FxModuleCard::paint(g);
    const bool on = isModuleEnabled();
    auto& apvts = processor.getAPVTS();

    auto combined = hiTabRect.getUnion(loTabRect).getUnion(graphRect);
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(combined, 6.0f);

    // Hi / Lo tabs
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(selectedHi ? (on ? Colors::cyan : Colors::textPrimary) : Colors::textMuted);
    g.drawText("Hi", hiTabRect, juce::Justification::centred, false);
    g.setColour(!selectedHi ? (on ? Colors::cyan : Colors::textPrimary) : Colors::textMuted);
    g.drawText("Lo", loTabRect, juce::Justification::centred, false);

    // EQ Response Graph
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(graphRect.reduced(1.0f), 5.0f);
        g.reduceClipRegion(clip);

        g.setColour(Colors::border.withAlpha(0.4f));
        for (int i = 1; i < 4; ++i)
            g.drawVerticalLine(static_cast<int>(graphRect.getX() + graphRect.getWidth() * (static_cast<float>(i) / 4.0f)),
                               graphRect.getY(), graphRect.getBottom());
        g.drawHorizontalLine(static_cast<int>(graphRect.getCentreY()), graphRect.getX(), graphRect.getRight());

        EqFxParams ep;
        ep.enabled  = true;
        ep.loType   = static_cast<EqBandType>(static_cast<int>(apvts.getRawParameterValue(ParamID::fxEqLoType)->load()));
        ep.hiType   = static_cast<EqBandType>(static_cast<int>(apvts.getRawParameterValue(ParamID::fxEqHiType)->load()));
        ep.loCutoff = apvts.getRawParameterValue(ParamID::fxEqLoCutoff)->load();
        ep.loQ      = apvts.getRawParameterValue(ParamID::fxEqLoQ)->load();
        ep.loGainDb = apvts.getRawParameterValue(ParamID::fxEqLoGain)->load();
        ep.hiCutoff = apvts.getRawParameterValue(ParamID::fxEqHiCutoff)->load();
        ep.hiQ      = apvts.getRawParameterValue(ParamID::fxEqHiQ)->load();
        ep.hiGainDb = apvts.getRawParameterValue(ParamID::fxEqHiGain)->load();

        juce::Path curve, fill;
        fill.startNewSubPath(graphRect.getX(), graphRect.getBottom());
        const int steps = static_cast<int>(graphRect.getWidth());
        for (int i = 0; i <= steps; ++i) {
            const float nx = static_cast<float>(i) / static_cast<float>(std::max(1, steps));
            const float f = 20.0f * std::pow(1000.0f, nx);
            const float db = EqFX::computeMagnitudeDb(f, ep, processor.getCurrentSampleRate());
            const float ny = std::clamp((db + 18.0f) / 36.0f, 0.0f, 1.0f);
            const float px = graphRect.getX() + nx * graphRect.getWidth();
            const float py = graphRect.getBottom() - ny * graphRect.getHeight();
            if (i == 0) curve.startNewSubPath(px, py); else curve.lineTo(px, py);
            fill.lineTo(px, py);
        }
        fill.lineTo(graphRect.getRight(), graphRect.getBottom());
        fill.closeSubPath();

        if (on) {
            g.setColour(Colors::cyanFill);
            g.fillPath(fill);
        }
        g.setColour(on ? Colors::cyan : Colors::textMuted);
        g.strokePath(curve, juce::PathStrokeType(1.4f));

        // Two draggable EQ band nodes (filled = selected, hollow = unselected, matching eq.png!)
        for (bool isHi : { false, true }) {
            const auto pos = bandNodePos(isHi);
            const bool sel = (isHi == selectedHi);
            if (sel) {
                g.setColour(on ? Colors::cyan : Colors::textSecondary);
                g.fillEllipse(pos.x - 4.0f, pos.y - 4.0f, 8.0f, 8.0f);
            } else {
                g.setColour(Colors::insetBg);
                g.fillEllipse(pos.x - 4.0f, pos.y - 4.0f, 8.0f, 8.0f);
                g.setColour(on ? Colors::cyan : Colors::textMuted);
                g.drawEllipse(pos.x - 4.0f, pos.y - 4.0f, 8.0f, 8.0f, 1.4f);
            }
        }
    }

    g.setColour(Colors::border);
    g.drawRoundedRectangle(combined.reduced(0.5f), 6.0f, 1.0f);
    g.drawHorizontalLine(static_cast<int>(hiTabRect.getBottom()), combined.getX(), graphRect.getX());
    g.drawVerticalLine(static_cast<int>(graphRect.getX()), combined.getY(), combined.getBottom());

    // 4 filter shape icon buttons
    const int curType = static_cast<int>(apvts.getRawParameterValue(selectedHi ? ParamID::fxEqHiType : ParamID::fxEqLoType)->load());
    for (int i = 0; i < 4; ++i) {
        const bool active = (i == curType);
        UltraLookAndFeel::drawEqShapeIcon(g, shapeRects[static_cast<size_t>(i)], i, selectedHi,
                                          active ? (on ? Colors::cyan : Colors::textPrimary) : Colors::textMuted);
    }
}

void EqFxCard::mouseDown(const juce::MouseEvent& e) {
    if (hiTabRect.contains(e.position)) { selectBand(true); return; }
    if (loTabRect.contains(e.position)) { selectBand(false); return; }

    for (int i = 0; i < 4; ++i) {
        if (shapeRects[static_cast<size_t>(i)].contains(e.position)) {
            if (auto* p = processor.getAPVTS().getParameter(selectedHi ? ParamID::fxEqHiType : ParamID::fxEqLoType))
                p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(i)));
            refreshVisuals();
            return;
        }
    }

    if (graphRect.contains(e.position)) {
        const float dHi = e.position.getDistanceFrom(bandNodePos(true));
        const float dLo = e.position.getDistanceFrom(bandNodePos(false));
        const bool pickHi = (dHi <= dLo);
        selectBand(pickHi);
        dragBandNode = pickHi ? 1 : 0;
        if (auto* p = processor.getAPVTS().getParameter(pickHi ? ParamID::fxEqHiCutoff : ParamID::fxEqLoCutoff)) p->beginChangeGesture();
        if (auto* p = processor.getAPVTS().getParameter(pickHi ? ParamID::fxEqHiGain   : ParamID::fxEqLoGain))   p->beginChangeGesture();
        mouseDrag(e);
        return;
    }

    FxModuleCard::mouseDown(e);
}

void EqFxCard::mouseDrag(const juce::MouseEvent& e) {
    if (dragBandNode >= 0) {
        const bool hi = (dragBandNode == 1);
        const float nx = std::clamp((e.position.x - graphRect.getX()) / std::max(1.0f, graphRect.getWidth()), 0.0f, 1.0f);
        const float ny = std::clamp(1.0f - (e.position.y - graphRect.getY()) / std::max(1.0f, graphRect.getHeight()), 0.0f, 1.0f);
        if (auto* p = processor.getAPVTS().getParameter(hi ? ParamID::fxEqHiCutoff : ParamID::fxEqLoCutoff)) p->setValueNotifyingHost(nx);
        if (auto* p = processor.getAPVTS().getParameter(hi ? ParamID::fxEqHiGain   : ParamID::fxEqLoGain))   p->setValueNotifyingHost(ny);
        repaint();
        return;
    }
    FxModuleCard::mouseDrag(e);
}

void EqFxCard::mouseUp(const juce::MouseEvent& e) {
    if (dragBandNode >= 0) {
        const bool hi = (dragBandNode == 1);
        if (auto* p = processor.getAPVTS().getParameter(hi ? ParamID::fxEqHiCutoff : ParamID::fxEqLoCutoff)) p->endChangeGesture();
        if (auto* p = processor.getAPVTS().getParameter(hi ? ParamID::fxEqHiGain   : ParamID::fxEqLoGain))   p->endChangeGesture();
        dragBandNode = -1;
        return;
    }
    FxModuleCard::mouseUp(e);
}

void EqFxCard::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (graphRect.contains(e.position)) {
        // Scroll-wheel over EQ graph adjusts Q of selected band (matching official docs!)
        if (auto* p = processor.getAPVTS().getParameter(selectedHi ? ParamID::fxEqHiQ : ParamID::fxEqLoQ)) {
            p->setValueNotifyingHost(std::clamp(p->getValue() + (wheel.deltaY >= 0 ? 0.04f : -0.04f), 0.0f, 1.0f));
            repaint();
        }
    }
}

// ==================== FxRackPanel ====================

FxRackPanel::FxRackPanel(UltraCombAudioProcessor& proc) : processor(proc) {
    filterCard  = std::make_unique<FilterFxCard>(proc);
    distortCard = std::make_unique<DistortFxCard>(proc);
    ottCard     = std::make_unique<OttFxCard>(proc);
    eqCard      = std::make_unique<EqFxCard>(proc);

    auto wireDrag = [this](FxModuleCard* card) {
        addAndMakeVisible(*card);
        card->onDragReorder = [this](FxModuleCard* dragged, int deltaY) {
            const auto ord = processor.getFxRack().getOrder();
            int curSlot = 0;
            for (int i = 0; i < 4; ++i)
                if (ord[static_cast<size_t>(i)] == dragged->getModuleId()) { curSlot = i; break; }

            const int slotH = (getHeight() - 30) / 4 + 10;
            if (deltaY > slotH / 2 && curSlot < 3) {
                processor.getFxRack().moveModule(curSlot, curSlot + 1);
                layoutSlots();
            } else if (deltaY < -slotH / 2 && curSlot > 0) {
                processor.getFxRack().moveModule(curSlot, curSlot - 1);
                layoutSlots();
            }
        };
        card->onDragFinished = [this](FxModuleCard*) { layoutSlots(); };
    };

    wireDrag(filterCard.get());
    wireDrag(distortCard.get());
    wireDrag(ottCard.get());
    wireDrag(eqCard.get());
}

FxModuleCard* FxRackPanel::cardForId(FxModuleId id) noexcept {
    switch (id) {
        case FxModuleId::Filter:  return filterCard.get();
        case FxModuleId::Distort: return distortCard.get();
        case FxModuleId::OTT:     return ottCard.get();
        case FxModuleId::EQ:      return eqCard.get();
        default: return nullptr;
    }
}

void FxRackPanel::layoutSlots() {
    const auto ord = processor.getFxRack().getOrder();
    const int gap = 10;
    const int cardH = (getHeight() - gap * 3) / 4;
    for (int slot = 0; slot < 4; ++slot) {
        if (auto* c = cardForId(ord[static_cast<size_t>(slot)]))
            c->setBounds(0, slot * (cardH + gap), getWidth(), cardH);
    }
}

void FxRackPanel::refreshVisuals() {
    filterCard->refreshVisuals();
    distortCard->refreshVisuals();
    ottCard->refreshVisuals();
    eqCard->refreshVisuals();
}

} // namespace ultracomb
