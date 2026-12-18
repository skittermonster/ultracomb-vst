#include "MainControlsPanel.h"
#include "../DSP/FastSVF.h"
#include <cmath>

namespace ultracomb {

// ==================== RateControlBox ====================

RateControlBox::RateControlBox(juce::AudioProcessorValueTreeState& a, ModulationMatrix& m,
                               const char* rateModeID, const char* trigModeID,
                               const char* rateHzID, const char* rateSyncID,
                               ModDest dst, bool isBipolarPhaser)
    : apvts(a), modMatrix(m), modDest(dst), bipolar(isBipolarPhaser) {
    pMode = apvts.getParameter(rateModeID);
    pTrig = apvts.getParameter(trigModeID);
    pHz   = apvts.getParameter(rateHzID);
    pSync = apvts.getParameter(rateSyncID);
}

void RateControlBox::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(b, 7.0f);
    g.setColour(isDragHover ? Colors::cyan : Colors::border);
    g.drawRoundedRectangle(b.reduced(0.5f), 7.0f, isDragHover ? 1.5f : 1.0f);

    const float leftW = 30.0f;
    modeBtnRect = { b.getX(), b.getY(), leftW, b.getHeight() * 0.5f };
    trigBtnRect = { b.getX(), b.getCentreY(), leftW, b.getHeight() * 0.5f };
    valAreaRect = { b.getX() + leftW, b.getY(), b.getWidth() - leftW, b.getHeight() };

    // Divider lines
    g.setColour(Colors::border);
    g.drawVerticalLine(static_cast<int>(leftW), b.getY() + 1.0f, b.getBottom() - 1.0f);
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 1.0f, leftW);

    const int modeIdx = pMode ? static_cast<int>(std::lround(pMode->convertFrom0to1(pMode->getValue()))) : 0;
    const int trigIdx = pTrig ? static_cast<int>(std::lround(pTrig->convertFrom0to1(pTrig->getValue()))) : 0;

    UltraLookAndFeel::drawRateModeIcon(g, modeBtnRect.reduced(3.0f), modeIdx, Colors::cyan);
    UltraLookAndFeel::drawTrigModeIcon(g, trigBtnRect.reduced(3.0f), trigIdx, Colors::cyan);

    // Left vertical modulation indicator inside value area
    const bool hasMod = (modDest != ModDest::Count) && !modMatrix.getRoutesForDest(modDest).empty();
    if (hasMod && pHz) {
        const float baseN = pHz->getValue();
        const float liveN = modMatrix.getLiveModValue(modDest);
        const float barX  = valAreaRect.getX() + 4.0f;
        const float barT  = valAreaRect.getY() + 8.0f;
        const float barH  = valAreaRect.getHeight() - 16.0f;
        g.setColour(Colors::trackDark);
        g.fillRect(barX, barT, 2.0f, barH);
        const float y0 = barT + barH * (1.0f - std::max(baseN, liveN));
        const float y1 = barT + barH * (1.0f - std::min(baseN, liveN));
        g.setColour(Colors::cyan);
        g.fillRect(barX, y0, 2.0f, std::max(3.0f, y1 - y0));
    }

    // Format value & unit
    juce::String valStr;
    juce::String unitStr;
    const auto mode = static_cast<RateMode>(modeIdx);

    if (mode == RateMode::Freeze) {
        valStr = "Freeze";
        unitStr = "TEMPO";
    } else if (mode == RateMode::Hertz) {
        const float hz = pHz ? pHz->convertFrom0to1(pHz->getValue()) : 0.25f;
        valStr = (std::abs(hz) < 10.0f) ? juce::String(hz, 2) : juce::String(hz, 1);
        unitStr = "HERTZ";
    } else {
        const int sIdx = pSync ? static_cast<int>(std::lround(pSync->convertFrom0to1(pSync->getValue()))) : 4;
        if (bipolar)
            valStr = phaserSyncIndexToString(sIdx);
        else
            valStr = kOrderedTempoDivs[std::clamp(sIdx, 0, 9)].label;

        if (mode == RateMode::Tempo) unitStr = "TEMPO";
        else if (mode == RateMode::TempoDotted) unitStr = "DOTTED";
        else unitStr = "TRIPLET";
    }

    auto textArea = valAreaRect.reduced(5.0f, 5.0f);
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.setColour(Colors::cyan);
    g.drawText(valStr, textArea.removeFromTop(textArea.getHeight() * 0.62f), juce::Justification::centredBottom, false);

    g.setFont(juce::Font(juce::FontOptions(9.5f)));
    g.setColour(Colors::textSecondary);
    g.drawText(unitStr, textArea, juce::Justification::centred, false);
}

void RateControlBox::mouseDown(const juce::MouseEvent& e) {
    const auto pt = e.position;
    if (modeBtnRect.contains(pt) && pMode) {
        juce::PopupMenu menu;
        const int cur = static_cast<int>(std::lround(pMode->convertFrom0to1(pMode->getValue())));
        menu.addItem(1, "Hertz", true, cur == 0);
        menu.addItem(2, "Tempo", true, cur == 1);
        menu.addItem(3, "Tempo Dotted", true, cur == 2);
        menu.addItem(4, "Tempo Triplet", true, cur == 3);
        if (bipolar)
            menu.addItem(5, "Freeze", true, cur == 4);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            if (res >= 1 && pMode) {
                pMode->setValueNotifyingHost(pMode->convertTo0to1(static_cast<float>(res - 1)));
                repaint();
            }
        });
        return;
    }

    if (trigBtnRect.contains(pt) && pTrig) {
        juce::PopupMenu menu;
        const int cur = static_cast<int>(std::lround(pTrig->convertFrom0to1(pTrig->getValue())));
        menu.addItem(1, "Sync", true, cur == 0);
        menu.addItem(2, "Retrigger", true, cur == 1);
        menu.addItem(3, "Envelope", true, cur == 2);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            if (res >= 1 && pTrig) {
                pTrig->setValueNotifyingHost(pTrig->convertTo0to1(static_cast<float>(res - 1)));
                repaint();
            }
        });
        return;
    }

    if (e.mods.isRightButtonDown()) {
        juce::PopupMenu menu;
        menu.addItem(1, "Reset");
        if (modDest != ModDest::Count && !modMatrix.getRoutesForDest(modDest).empty())
            menu.addItem(2, "Remove All Modulations");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            if (res == 1) {
                if (pHz) pHz->setValueNotifyingHost(pHz->getDefaultValue());
                if (pSync) pSync->setValueNotifyingHost(pSync->getDefaultValue());
            } else if (res == 2) {
                modMatrix.clearForDest(modDest);
            }
            repaint();
        });
        return;
    }

    const int modeIdx = pMode ? static_cast<int>(std::lround(pMode->convertFrom0to1(pMode->getValue()))) : 0;
    auto* targetP = (modeIdx == 0) ? pHz : pSync;
    if (targetP && modeIdx != 4) {
        draggingVal = true;
        dragStartNorm = targetP->getValue();
        targetP->beginChangeGesture();
    }
}

void RateControlBox::mouseDrag(const juce::MouseEvent& e) {
    if (!draggingVal) return;
    const int modeIdx = pMode ? static_cast<int>(std::lround(pMode->convertFrom0to1(pMode->getValue()))) : 0;
    auto* targetP = (modeIdx == 0) ? pHz : pSync;
    if (!targetP) return;

    const float sens = (modeIdx == 0) ? (e.mods.isShiftDown() ? 0.0015f : 0.0045f) : 0.007f;
    const float next = std::clamp(dragStartNorm - static_cast<float>(e.getDistanceFromDragStartY()) * sens, 0.0f, 1.0f);
    targetP->setValueNotifyingHost(next);
    repaint();
}

void RateControlBox::mouseUp(const juce::MouseEvent&) {
    if (!draggingVal) return;
    const int modeIdx = pMode ? static_cast<int>(std::lround(pMode->convertFrom0to1(pMode->getValue()))) : 0;
    auto* targetP = (modeIdx == 0) ? pHz : pSync;
    if (targetP) targetP->endChangeGesture();
    draggingVal = false;
}

void RateControlBox::mouseDoubleClick(const juce::MouseEvent& e) {
    if (!valAreaRect.contains(e.position)) return;
    const int modeIdx = pMode ? static_cast<int>(std::lround(pMode->convertFrom0to1(pMode->getValue()))) : 0;
    if (modeIdx == 0 && pHz) {
        pHz->setValueNotifyingHost(pHz->convertTo0to1(bipolar ? 0.0f : 0.25f));
    } else if (pSync) {
        pSync->setValueNotifyingHost(pSync->getDefaultValue());
    }
    repaint();
}

bool RateControlBox::isInterestedInDragSource(const SourceDetails& details) {
    ModSource src;
    return modDest != ModDest::Count && parseModDragDesc(details.description, src);
}

void RateControlBox::itemDropped(const SourceDetails& details) {
    isDragHover = false;
    ModSource src;
    if (modDest != ModDest::Count && parseModDragDesc(details.description, src)) {
        if (!modMatrix.isActive(src, modDest))
            modMatrix.setAmount(src, modDest, 0.25f);
    }
    repaint();
}

// ==================== WidthControlWidget ====================

WidthControlWidget::WidthControlWidget(UltraCombAudioProcessor& proc) : processor(proc) {}

void WidthControlWidget::paint(juce::Graphics& g) {
    auto full = getLocalBounds().toFloat();
    // Leave 9px margin on left and bottom for the circular pie-chart modulation badges (matching phaser-controls.png!)
    auto box = full.withTrimmedLeft(9.0f).withTrimmedBottom(9.0f);
    const float stackW = 40.0f;
    curveRect = box.withTrimmedRight(stackW);
    stackRect = box.withLeft(curveRect.getRight());

    pinchDotRect = { box.getX() - 8.0f, curveRect.getCentreY() - 8.0f, 16.0f, 16.0f };
    freqDotRect  = { curveRect.getCentreX() - 8.0f, box.getBottom() - 8.0f, 16.0f, 16.0f };

    // Background rounded box
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(box, 7.0f);

    // Subtle grid lines inside curve box
    g.setColour(Colors::border.withAlpha(0.45f));
    for (int i = 1; i <= 3; ++i) {
        const float gx = curveRect.getX() + curveRect.getWidth() * (static_cast<float>(i) / 4.0f);
        g.drawVerticalLine(static_cast<int>(gx), curveRect.getY() + 1.0f, curveRect.getBottom() - 1.0f);
    }
    g.drawHorizontalLine(static_cast<int>(curveRect.getCentreY()), curveRect.getX() + 1.0f, curveRect.getRight());

    // Fetch base & live modulated values
    auto& apvts = processor.getAPVTS();
    auto& mod   = processor.getModMatrix();
    auto* pFreq  = apvts.getParameter(ParamID::widthFreq);
    auto* pPinch = apvts.getParameter(ParamID::widthPinch);
    auto* pAmt   = apvts.getParameter(ParamID::widthAmount);

    const float baseFreqN  = pFreq  ? pFreq->getValue()  : 0.5f;
    const float basePinchN = pPinch ? pPinch->getValue() : 0.45f;
    const float baseAmt    = pAmt   ? pAmt->convertFrom0to1(pAmt->getValue()) : 8.0f;

    const bool hasFreqMod  = !mod.getRoutesForDest(ModDest::WidthFreq).empty();
    const bool hasPinchMod = !mod.getRoutesForDest(ModDest::WidthPinch).empty();
    const bool hasAmtMod   = !mod.getRoutesForDest(ModDest::WidthAmount).empty();

    const float liveFreqN  = hasFreqMod  ? mod.getLiveModValue(ModDest::WidthFreq)  : baseFreqN;
    const float livePinchN = hasPinchMod ? mod.getLiveModValue(ModDest::WidthPinch) : basePinchN;
    const float liveAmt    = (hasAmtMod && pAmt) ? pAmt->convertFrom0to1(mod.getLiveModValue(ModDest::WidthAmount)) : baseAmt;

    const float liveFreqHz = pFreq ? pFreq->convertFrom0to1(liveFreqN) : 800.0f;
    const double Q = 0.25 * std::pow(40.0, static_cast<double>(livePinchN));
    const double sr = processor.getCurrentSampleRate();

    // Draw real-time wrapped allpass phase response curve (matching phaser-controls.png item 5!)
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(curveRect.reduced(1.0f), 6.0f);
        g.reduceClipRegion(clip);

        juce::Path strokePath;
        juce::Path fillPath;
        const int steps = static_cast<int>(curveRect.getWidth());
        const float midY = curveRect.getCentreY();
        const float halfH = curveRect.getHeight() * 0.48f;

        fillPath.startNewSubPath(curveRect.getX(), curveRect.getBottom());
        for (int i = 0; i <= steps; ++i) {
            const float normX = static_cast<float>(i) / static_cast<float>(std::max(1, steps));
            const double freq = 20.0 * std::pow(1000.0, static_cast<double>(normX));
            const double ph = FastSVF::allpassPhaseRad(freq, liveFreqHz, Q, sr); // -pi .. +pi
            const float px = curveRect.getX() + normX * curveRect.getWidth();
            const float py = midY - static_cast<float>(ph / 3.14159265358979323846) * halfH;
            if (i == 0) strokePath.startNewSubPath(px, py);
            else strokePath.lineTo(px, py);
            fillPath.lineTo(px, py);
        }
        fillPath.lineTo(curveRect.getRight(), curveRect.getBottom());
        fillPath.closeSubPath();

        g.setColour(Colors::cyanFill);
        g.fillPath(fillPath);
        g.setColour(Colors::cyan);
        g.strokePath(strokePath, juce::PathStrokeType(1.4f));

        // Base XY circle handle (hollow cyan ring)
        const float hx = curveRect.getX() + baseFreqN * curveRect.getWidth();
        const float hy = curveRect.getBottom() - basePinchN * curveRect.getHeight();
        g.setColour(Colors::cyan);
        g.drawEllipse(hx - 4.5f, hy - 4.5f, 9.0f, 9.0f, 1.6f);
    }

    // Stack box ("x8") on right side with vertical fill bar
    g.setColour(Colors::border);
    g.drawVerticalLine(static_cast<int>(stackRect.getX()), box.getY() + 1.0f, box.getBottom() - 1.0f);
    const float fillH = (std::clamp(liveAmt, 0.0f, 32.0f) / 32.0f) * stackRect.getHeight();
    if (fillH > 1.0f) {
        g.setColour(Colors::cyanFill.brighter(0.1f));
        g.fillRect(stackRect.getX() + 1.0f, stackRect.getBottom() - fillH, stackRect.getWidth() - 2.0f, fillH - 1.0f);
        g.setColour(Colors::borderBright);
        g.drawHorizontalLine(static_cast<int>(stackRect.getBottom() - fillH), stackRect.getX() + 1.0f, stackRect.getRight() - 1.0f);
    }

    const bool isInt = std::abs(baseAmt - std::round(baseAmt)) < 0.05f;
    const juce::String amtStr = isInt
        ? ("x" + juce::String(static_cast<int>(std::round(baseAmt))))
        : ("x" + juce::String(baseAmt, 1));
    g.setFont(juce::Font(juce::FontOptions(13.0f)));
    g.setColour(Colors::cyan);
    g.drawText(amtStr, stackRect, juce::Justification::centred, false);

    // Outer border (highlights targeted zone during modulation drag-and-drop!)
    g.setColour(dragZone != HoverZone::None ? Colors::cyan : Colors::border);
    g.drawRoundedRectangle(box.reduced(0.5f), 7.0f, dragZone != HoverZone::None ? 1.5f : 1.0f);

    if (dragZone == HoverZone::Amount) {
        g.setColour(Colors::cyan.withAlpha(0.25f));
        g.fillRect(stackRect.reduced(1.0f));
    }

    // Draw circular pie-chart indicator badges on left (Pinch) and bottom (Freq) when modulated or hovered!
    auto drawAxisBadge = [&](juce::Rectangle<float> r, ModDest dst, bool highlight) {
        auto routes = mod.getRoutesForDest(dst);
        if (routes.empty() && !highlight) return;
        g.setColour(juce::Colour(0xFF3A3D44));
        g.fillEllipse(r);
        if (!routes.empty()) {
            const float amt = std::clamp(routes[0].amount, -1.0f, 1.0f);
            juce::Path pie;
            pie.addPieSegment(r, std::min(0.0f, amt * juce::MathConstants<float>::twoPi),
                              std::max(0.0f, amt * juce::MathConstants<float>::twoPi), 0.0f);
            g.setColour(Colors::cyan);
            g.fillPath(pie);
        }
        g.setColour(highlight ? Colors::cyanBright : Colors::bgOuter);
        g.drawEllipse(r, highlight ? 1.5f : 1.0f);
    };

    drawAxisBadge(pinchDotRect, ModDest::WidthPinch, dragZone == HoverZone::Pinch);
    drawAxisBadge(freqDotRect,  ModDest::WidthFreq,  dragZone == HoverZone::Freq);
}

void WidthControlWidget::mouseDown(const juce::MouseEvent& e) {
    auto& apvts = processor.getAPVTS();
    if (e.mods.isRightButtonDown()) {
        juce::PopupMenu menu;
        menu.addItem(1, "Reset Width");
        menu.addItem(2, "Clear Width Modulations");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            auto& a = processor.getAPVTS();
            if (res == 1) {
                for (auto* id : { ParamID::widthFreq, ParamID::widthPinch, ParamID::widthAmount })
                    if (auto* p = a.getParameter(id)) p->setValueNotifyingHost(p->getDefaultValue());
            } else if (res == 2) {
                processor.getModMatrix().clearForDest(ModDest::WidthFreq);
                processor.getModMatrix().clearForDest(ModDest::WidthPinch);
                processor.getModMatrix().clearForDest(ModDest::WidthAmount);
            }
            repaint();
        });
        return;
    }

    if (stackRect.contains(e.position)) {
        activeDrag = ActiveDrag::Stack;
        if (auto* p = apvts.getParameter(ParamID::widthAmount)) {
            dragStartStack = p->convertFrom0to1(p->getValue());
            p->beginChangeGesture();
        }
    } else if (curveRect.contains(e.position)) {
        activeDrag = ActiveDrag::XY;
        if (auto* pf = apvts.getParameter(ParamID::widthFreq))  pf->beginChangeGesture();
        if (auto* pp = apvts.getParameter(ParamID::widthPinch)) pp->beginChangeGesture();
        mouseDrag(e);
    }
}

void WidthControlWidget::mouseDrag(const juce::MouseEvent& e) {
    auto& apvts = processor.getAPVTS();
    if (activeDrag == ActiveDrag::XY) {
        const float nx = std::clamp((e.position.x - curveRect.getX()) / std::max(1.0f, curveRect.getWidth()), 0.0f, 1.0f);
        const float ny = std::clamp(1.0f - (e.position.y - curveRect.getY()) / std::max(1.0f, curveRect.getHeight()), 0.0f, 1.0f);
        if (auto* pf = apvts.getParameter(ParamID::widthFreq))  pf->setValueNotifyingHost(nx);
        if (auto* pp = apvts.getParameter(ParamID::widthPinch)) pp->setValueNotifyingHost(ny);
        repaint();
    } else if (activeDrag == ActiveDrag::Stack) {
        if (auto* p = apvts.getParameter(ParamID::widthAmount)) {
            const float sens = e.mods.isShiftDown() ? 0.04f : 0.18f;
            float val = std::clamp(dragStartStack - static_cast<float>(e.getDistanceFromDragStartY()) * sens, 0.0f, 32.0f);
            // Snap to integer UNLESS Shift is held (matches docs: "Adjust while holding shift to select fractional values"!)
            if (!e.mods.isShiftDown())
                val = std::round(val);
            p->setValueNotifyingHost(p->convertTo0to1(val));
            repaint();
        }
    }
}

void WidthControlWidget::mouseUp(const juce::MouseEvent&) {
    auto& apvts = processor.getAPVTS();
    if (activeDrag == ActiveDrag::XY) {
        if (auto* pf = apvts.getParameter(ParamID::widthFreq))  pf->endChangeGesture();
        if (auto* pp = apvts.getParameter(ParamID::widthPinch)) pp->endChangeGesture();
    } else if (activeDrag == ActiveDrag::Stack) {
        if (auto* p = apvts.getParameter(ParamID::widthAmount)) p->endChangeGesture();
    }
    activeDrag = ActiveDrag::None;
}

void WidthControlWidget::mouseDoubleClick(const juce::MouseEvent& e) {
    auto& apvts = processor.getAPVTS();
    if (stackRect.contains(e.position)) {
        if (auto* p = apvts.getParameter(ParamID::widthAmount)) p->setValueNotifyingHost(p->getDefaultValue());
    } else if (curveRect.contains(e.position)) {
        if (auto* pf = apvts.getParameter(ParamID::widthFreq))  pf->setValueNotifyingHost(pf->getDefaultValue());
        if (auto* pp = apvts.getParameter(ParamID::widthPinch)) pp->setValueNotifyingHost(pp->getDefaultValue());
    }
    repaint();
}

void WidthControlWidget::updateDragHoverZone(juce::Point<int> pt) {
    const auto p = pt.toFloat();
    if (stackRect.contains(p)) dragZone = HoverZone::Amount;
    else if (p.x < curveRect.getX() + 26.0f) dragZone = HoverZone::Pinch;
    else dragZone = HoverZone::Freq;
    repaint();
}

bool WidthControlWidget::isInterestedInDragSource(const SourceDetails& details) {
    ModSource src;
    return parseModDragDesc(details.description, src);
}

void WidthControlWidget::itemDropped(const SourceDetails& details) {
    ModSource src;
    if (parseModDragDesc(details.description, src)) {
        ModDest target = ModDest::WidthFreq;
        if (dragZone == HoverZone::Amount) target = ModDest::WidthAmount;
        else if (dragZone == HoverZone::Pinch) target = ModDest::WidthPinch;
        if (!processor.getModMatrix().isActive(src, target))
            processor.getModMatrix().setAmount(src, target, 0.30f);
    }
    dragZone = HoverZone::None;
    repaint();
}

// ==================== FeedbackXYPad ====================

FeedbackXYPad::FeedbackXYPad(UltraCombAudioProcessor& proc) : processor(proc) {}

void FeedbackXYPad::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(b, 7.0f);
    g.setColour(Colors::border);
    g.drawRoundedRectangle(b.reduced(0.5f), 7.0f, 1.0f);

    // 2x2 crosshair grid (matching feedback-controls.png item 2!)
    g.setColour(Colors::border.withAlpha(0.6f));
    g.drawVerticalLine(static_cast<int>(b.getCentreX()), b.getY() + 1.0f, b.getBottom() - 1.0f);
    g.drawHorizontalLine(static_cast<int>(b.getCentreY()), b.getX() + 1.0f, b.getRight() - 1.0f);

    auto& apvts = processor.getAPVTS();
    auto& mod   = processor.getModMatrix();
    const bool fbOn = apvts.getRawParameterValue(ParamID::fbEnabled)->load() > 0.5f;

    auto* pDel = apvts.getParameter(ParamID::fbDelay);
    auto* pAmt = apvts.getParameter(ParamID::fbAmount);
    const float baseX = pDel ? pDel->getValue() : 0.25f;
    const float baseY = pAmt ? pAmt->getValue() : 0.35f;

    const bool hasModX = !mod.getRoutesForDest(ModDest::FbDelay).empty();
    const bool hasModY = !mod.getRoutesForDest(ModDest::FbAmount).empty();
    const float liveX = hasModX ? mod.getLiveModValue(ModDest::FbDelay)  : baseX;
    const float liveY = hasModY ? mod.getLiveModValue(ModDest::FbAmount) : baseY;

    auto inner = b.reduced(7.0f);
    const float bx = inner.getX() + baseX * inner.getWidth();
    const float by = inner.getBottom() - baseY * inner.getHeight();
    const float lx = inner.getX() + liveX * inner.getWidth();
    const float ly = inner.getBottom() - liveY * inner.getHeight();

    // Unmodulated gray ring
    if (hasModX || hasModY) {
        g.setColour(Colors::textSecondary.withAlpha(0.65f));
        g.drawEllipse(bx - 4.5f, by - 4.5f, 9.0f, 9.0f, 1.5f);
    }

    // Active / live cyan ring
    g.setColour(fbOn ? Colors::cyan : Colors::textMuted);
    g.drawEllipse(lx - 4.5f, ly - 4.5f, 9.0f, 9.0f, 1.7f);
}

void FeedbackXYPad::setFromPoint(juce::Point<float> pt) {
    auto inner = getLocalBounds().toFloat().reduced(7.0f);
    const float nx = std::clamp((pt.x - inner.getX()) / std::max(1.0f, inner.getWidth()), 0.0f, 1.0f);
    const float ny = std::clamp(1.0f - (pt.y - inner.getY()) / std::max(1.0f, inner.getHeight()), 0.0f, 1.0f);
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbDelay))  p->setValueNotifyingHost(nx);
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbAmount)) p->setValueNotifyingHost(ny);
    repaint();
}

void FeedbackXYPad::mouseDown(const juce::MouseEvent& e) {
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbDelay))  p->beginChangeGesture();
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbAmount)) p->beginChangeGesture();
    setFromPoint(e.position);
}

void FeedbackXYPad::mouseDrag(const juce::MouseEvent& e) { setFromPoint(e.position); }

void FeedbackXYPad::mouseUp(const juce::MouseEvent&) {
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbDelay))  p->endChangeGesture();
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbAmount)) p->endChangeGesture();
}

void FeedbackXYPad::mouseDoubleClick(const juce::MouseEvent&) {
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbDelay))  p->setValueNotifyingHost(p->getDefaultValue());
    if (auto* p = processor.getAPVTS().getParameter(ParamID::fbAmount)) p->setValueNotifyingHost(p->getDefaultValue());
    repaint();
}

// ==================== MainControlsPanel ====================

MainControlsPanel::MainControlsPanel(UltraCombAudioProcessor& proc) : processor(proc) {
    auto& apvts = proc.getAPVTS();
    auto& mod   = proc.getModMatrix();

    // Phaser tab controls
    rateBox = std::make_unique<RateControlBox>(
        apvts, mod, ParamID::phaserRateMode, ParamID::phaserTrigMode,
        ParamID::phaserRateHz, ParamID::phaserRateSync, ModDest::PhaserRate, true);

    phaseKnob = std::make_unique<UltraKnob>(apvts, mod, ParamID::phaserPhase, ModDest::PhaserPhase, "", UltraKnob::Style::Full360);
    phaseKnob->setLabelVisible(false);
    phaseKnob->setFormatFn([](float v) { return juce::String(v * 360.0f, 0) + juce::String(juce::CharPointer_UTF8("\xc2\xb0")); });

    delayKnob = std::make_unique<UltraKnob>(apvts, mod, ParamID::phaserDelay, ModDest::PhaserDelay, "", UltraKnob::Style::Bipolar);
    delayKnob->setLabelVisible(false);
    delayKnob->setFormatFn([](float v) { return juce::String(v, 2) + " ms"; });

    widthWidget = std::make_unique<WidthControlWidget>(proc);

    addAndMakeVisible(*rateBox);
    addAndMakeVisible(*phaseKnob);
    addAndMakeVisible(*delayKnob);
    addAndMakeVisible(*widthWidget);

    // Feedback tab controls
    fbPad = std::make_unique<FeedbackXYPad>(proc);
    fbAmountSlider = std::make_unique<UltraSlider>(apvts, mod, ParamID::fbAmount, ModDest::FbAmount, "AMOUNT");
    fbDelaySlider  = std::make_unique<UltraSlider>(apvts, mod, ParamID::fbDelay,  ModDest::FbDelay,  "DELAY");
    clipperSlider  = std::make_unique<StereoMeterSlider>(
        apvts, mod, ParamID::clipperThresh, ModDest::ClipperThresh,
        [&proc]() { return std::pair<float, float>{ proc.getCombEngine().getClipperPeakL(),
                                                    proc.getCombEngine().getClipperPeakR() }; });

    addChildComponent(*fbPad);
    addChildComponent(*fbAmountSlider);
    addChildComponent(*fbDelaySlider);
    addChildComponent(*clipperSlider);
}

void MainControlsPanel::setSubTab(SubTab t) {
    subTab = t;
    const bool isPhaser = (subTab == SubTab::Phaser);
    rateBox->setVisible(isPhaser);
    phaseKnob->setVisible(isPhaser);
    delayKnob->setVisible(isPhaser);
    widthWidget->setVisible(isPhaser);

    fbPad->setVisible(!isPhaser);
    fbAmountSlider->setVisible(!isPhaser);
    fbDelaySlider->setVisible(!isPhaser);
    clipperSlider->setVisible(!isPhaser);
    repaint();
}

void MainControlsPanel::refreshVisuals() {
    const bool fbOn = processor.getAPVTS().getRawParameterValue(ParamID::fbEnabled)->load() > 0.5f;
    fbAmountSlider->setEnabledVisual(fbOn);
    fbDelaySlider->setEnabledVisual(fbOn);
    if (subTab == SubTab::Phaser) {
        rateBox->repaint();
        phaseKnob->repaint();
        delayKnob->repaint();
        widthWidget->repaint();
    } else {
        fbPad->repaint();
        fbAmountSlider->repaint();
        fbDelaySlider->repaint();
        clipperSlider->repaint();
    }
    repaint();
}

void MainControlsPanel::resized() {
    const float w = static_cast<float>(getWidth());
    const float cx = w * 0.5f;

    // Centered PHASER | FEEDBACK pill above the card
    tabPhaserRect   = { cx - 88.0f, 0.0f, 88.0f, 22.0f };
    tabFeedbackRect = { cx,         0.0f, 88.0f, 22.0f };
    cardRect = { 0.0f, 28.0f, w, static_cast<float>(getHeight()) - 28.0f };

    const int bodyY = static_cast<int>(cardRect.getY()) + 28;
    const int bodyH = static_cast<int>(cardRect.getHeight()) - 34;

    // Phaser layout
    rateBox->setBounds(14, bodyY + 8, 108, bodyH - 12);
    phaseKnob->setBounds(152, bodyY + 4, 70, 70);
    delayKnob->setBounds(268, bodyY + 4, 70, 70);
    widthWidget->setBounds(376, bodyY + 6, getWidth() - 390, bodyH - 4);

    // Feedback layout (left half = Feedback, right half = Utility)
    const int midX = static_cast<int>(w * 0.54f);
    fbPowerDotRect = { 108.0f, cardRect.getY() + 7.0f, 11.0f, 11.0f };
    fbPad->setBounds(14, bodyY + 6, 108, bodyH - 12);
    fbAmountSlider->setBounds(132, bodyY + 12, 114, 28);
    fbDelaySlider->setBounds(132, bodyY + 48, 114, 28);
    fbPlusRect  = { 264.0f, static_cast<float>(bodyY + 8),  36.0f, 28.0f };
    fbMinusRect = { 264.0f, static_cast<float>(bodyY + 36), 36.0f, 28.0f };

    // Right half: Clipper box + DC Filter switch
    const float clipBoxX = static_cast<float>(midX) + 18.0f;
    clipPowerDotRect = { clipBoxX + 10.0f, static_cast<float>(bodyY + 14), 10.0f, 10.0f };
    clipperSlider->setBounds(static_cast<int>(clipBoxX) + 10, bodyY + 40, 124, 26);
    dcToggleRect = { w - 66.0f, static_cast<float>(bodyY + 14), 18.0f, 34.0f };
}

void MainControlsPanel::paint(juce::Graphics& g) {
    // 1. Sub-tab switcher pill (PHASER | FEEDBACK)
    auto pill = tabPhaserRect.getUnion(tabFeedbackRect);
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(pill, 5.0f);
    g.setColour(Colors::cardBgLight);
    g.fillRoundedRectangle(subTab == SubTab::Phaser ? tabPhaserRect : tabFeedbackRect, 5.0f);
    g.setColour(Colors::border);
    g.drawRoundedRectangle(pill, 5.0f, 1.0f);
    g.drawVerticalLine(static_cast<int>(tabPhaserRect.getRight()), pill.getY(), pill.getBottom());

    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.setColour(subTab == SubTab::Phaser ? Colors::cyan : Colors::textSecondary);
    g.drawText("PHASER", tabPhaserRect, juce::Justification::centred, false);
    g.setColour(subTab == SubTab::Feedback ? Colors::cyan : Colors::textSecondary);
    g.drawText("FEEDBACK", tabFeedbackRect, juce::Justification::centred, false);

    // 2. Main card shell
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(cardRect, 10.0f);

    // Header band inside card
    auto hdrBand = cardRect.withHeight(25.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(cardRect, 10.0f);
        g.reduceClipRegion(clip);
        g.setColour(Colors::cardHeader);
        g.fillRect(hdrBand);
    }
    g.setColour(Colors::border);
    g.drawHorizontalLine(static_cast<int>(hdrBand.getBottom()), cardRect.getX() + 1.0f, cardRect.getRight() - 1.0f);
    g.drawRoundedRectangle(cardRect.reduced(0.5f), 10.0f, 1.0f);

    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(Colors::textPrimary);

    if (subTab == SubTab::Phaser) {
        g.drawText("RATE",  14,  static_cast<int>(hdrBand.getY()), 108, 25, juce::Justification::centred, false);
        g.drawText("PHASE", 152, static_cast<int>(hdrBand.getY()), 70,  25, juce::Justification::centred, false);
        g.drawText("DELAY", 268, static_cast<int>(hdrBand.getY()), 70,  25, juce::Justification::centred, false);
        g.drawText("WIDTH", 376, static_cast<int>(hdrBand.getY()), getWidth() - 390, 25, juce::Justification::centred, false);
    } else {
        auto& apvts = processor.getAPVTS();
        const float midX = cardRect.getWidth() * 0.54f;

        // Vertical divider between FEEDBACK and UTILITY
        g.setColour(Colors::border);
        g.drawVerticalLine(static_cast<int>(midX), cardRect.getY() + 1.0f, cardRect.getBottom() - 1.0f);

        // Feedback header + cyan power dot
        const bool fbOn = apvts.getRawParameterValue(ParamID::fbEnabled)->load() > 0.5f;
        g.setColour(fbOn ? Colors::cyan : Colors::trackMid);
        g.fillEllipse(fbPowerDotRect);
        if (!fbOn) {
            g.setColour(Colors::cardHeader);
            g.fillEllipse(fbPowerDotRect.reduced(2.0f));
        }
        g.setColour(Colors::textPrimary);
        g.drawText("FEEDBACK", 0, static_cast<int>(hdrBand.getY()), static_cast<int>(midX), 25, juce::Justification::centred, false);
        g.drawText("UTILITY", static_cast<int>(midX), static_cast<int>(hdrBand.getY()),
                   static_cast<int>(cardRect.getWidth() - midX), 25, juce::Justification::centred, false);

        // Polarity +/- stacked buttons
        const bool fbNeg = apvts.getRawParameterValue(ParamID::fbPolarity)->load() > 0.5f;
        auto polBox = fbPlusRect.getUnion(fbMinusRect);
        g.setColour(Colors::insetBg);
        g.fillRoundedRectangle(polBox, 5.0f);
        g.setColour(Colors::border);
        g.drawRoundedRectangle(polBox, 5.0f, 1.0f);
        g.drawHorizontalLine(static_cast<int>(fbPlusRect.getBottom()), polBox.getX(), polBox.getRight());
        g.setFont(juce::Font(juce::FontOptions(15.0f).withStyle("Bold")));
        g.setColour(!fbNeg ? Colors::cyan : Colors::textMuted);
        g.drawText("+", fbPlusRect, juce::Justification::centred, false);
        g.setColour(fbNeg ? Colors::cyan : Colors::textMuted);
        g.drawText("-", fbMinusRect, juce::Justification::centred, false);
        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.setColour(Colors::textSecondary);
        g.drawText("POLARITY", polBox.getX() - 12.0f, polBox.getBottom() + 4.0f, polBox.getWidth() + 24.0f, 14.0f,
                   juce::Justification::centred, false);

        // Utility -> Clipper card
        const bool clipOn = apvts.getRawParameterValue(ParamID::clipperEnabled)->load() > 0.5f;
        const juce::Rectangle<float> clipCard(midX + 18.0f, cardRect.getY() + 34.0f, 144.0f, 68.0f);
        g.setColour(Colors::insetBg);
        g.fillRoundedRectangle(clipCard, 7.0f);
        g.setColour(Colors::border);
        g.drawRoundedRectangle(clipCard, 7.0f, 1.0f);
        g.setColour(clipOn ? Colors::cyan : Colors::trackMid);
        g.fillEllipse(clipPowerDotRect);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.setColour(clipOn ? Colors::textPrimary : Colors::textSecondary);
        g.drawText("CLIPPER", clipCard.withHeight(24.0f), juce::Justification::centred, false);

        // Utility -> DC Filter vertical pill toggle
        const bool dcOn = apvts.getRawParameterValue(ParamID::dcFilterEnabled)->load() > 0.5f;
        g.setColour(dcOn ? Colors::cyanDim : Colors::trackMid);
        g.fillRoundedRectangle(dcToggleRect, dcToggleRect.getWidth() * 0.5f);
        const float thumbY = dcOn ? (dcToggleRect.getBottom() - dcToggleRect.getWidth() + 1.5f)
                                  : (dcToggleRect.getY() + 1.5f);
        g.setColour(Colors::textPrimary);
        g.fillEllipse(dcToggleRect.getX() + 1.5f, thumbY, dcToggleRect.getWidth() - 3.0f, dcToggleRect.getWidth() - 3.0f);

        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.setColour(Colors::textSecondary);
        g.drawText("DC FILTER", dcToggleRect.getCentreX() - 34.0f, dcToggleRect.getBottom() + 10.0f,
                   68.0f, 14.0f, juce::Justification::centred, false);
    }
}

void MainControlsPanel::mouseDown(const juce::MouseEvent& e) {
    const auto pt = e.position;
    if (tabPhaserRect.contains(pt))   { setSubTab(SubTab::Phaser);   return; }
    if (tabFeedbackRect.contains(pt)) { setSubTab(SubTab::Feedback); return; }

    if (subTab == SubTab::Feedback) {
        auto& apvts = processor.getAPVTS();
        if (fbPowerDotRect.expanded(6.0f).contains(pt)) {
            if (auto* p = apvts.getParameter(ParamID::fbEnabled))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            repaint();
            return;
        }
        if (fbPlusRect.contains(pt)) {
            if (auto* p = apvts.getParameter(ParamID::fbPolarity)) p->setValueNotifyingHost(0.0f);
            repaint();
            return;
        }
        if (fbMinusRect.contains(pt)) {
            if (auto* p = apvts.getParameter(ParamID::fbPolarity)) p->setValueNotifyingHost(1.0f);
            repaint();
            return;
        }
        if (clipPowerDotRect.expanded(6.0f).contains(pt)) {
            if (auto* p = apvts.getParameter(ParamID::clipperEnabled))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            repaint();
            return;
        }
        if (dcToggleRect.expanded(6.0f).contains(pt)) {
            if (auto* p = apvts.getParameter(ParamID::dcFilterEnabled))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            repaint();
            return;
        }
    }
}

} // namespace ultracomb
