#include "ModWidgets.h"
#include <cmath>

namespace ultracomb {

// ==================== ModBadgeMiniKnob ====================

ModBadgeMiniKnob::ModBadgeMiniKnob(ModulationMatrix& matrix, ModSource src, ModDest dst)
    : modMatrix(matrix), source(src), dest(dst) {
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    updateTooltip();
}

void ModBadgeMiniKnob::updateTooltip() {
    const float pct = modMatrix.getAmount(source, dest) * 100.0f;
    setTooltip(juce::String(modDestDisplayName(dest)) + ": "
               + (pct >= 0.0f ? "+" : "") + juce::String(pct, 1) + "%  (Double-click to remove)");
}

void ModBadgeMiniKnob::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat().reduced(1.5f);
    const float amt = modMatrix.getAmount(source, dest);

    g.setColour(juce::Colour(0xFF3A3D44));
    g.fillEllipse(b);

    // Draw cyan pie wedge from 12 o'clock clockwise (positive) or counter-clockwise (negative)
    if (std::abs(amt) > 0.005f) {
        juce::Path pie;
        const float startAng = 0.0f;
        const float endAng   = amt * juce::MathConstants<float>::twoPi;
        pie.addPieSegment(b, std::min(startAng, endAng), std::max(startAng, endAng), 0.0f);
        g.setColour(Colors::cyan);
        g.fillPath(pie);
    }

    g.setColour(juce::Colour(0x66101014));
    g.drawEllipse(b, 0.8f);
}

void ModBadgeMiniKnob::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown()) {
        juce::PopupMenu menu;
        menu.addItem(1, juce::String("Remove ") + modDestDisplayName(dest) + " modulation");
        menu.addItem(2, "Invert modulation");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            if (res == 1) modMatrix.removeRoute(source, dest);
            else if (res == 2) modMatrix.setAmount(source, dest, -modMatrix.getAmount(source, dest));
        });
        return;
    }
    dragStartAmt = modMatrix.getAmount(source, dest);
}

void ModBadgeMiniKnob::mouseDrag(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown()) return;
    const float sens = e.mods.isShiftDown() ? 0.0025f : 0.008f;
    const float newAmt = std::clamp(dragStartAmt - static_cast<float>(e.getDistanceFromDragStartY()) * sens, -1.0f, 1.0f);
    modMatrix.setAmount(source, dest, newAmt);
    updateTooltip();
    repaint();
}

void ModBadgeMiniKnob::mouseDoubleClick(const juce::MouseEvent&) {
    modMatrix.removeRoute(source, dest);
}

// ==================== UltraKnob ====================

UltraKnob::UltraKnob(juce::AudioProcessorValueTreeState& a, ModulationMatrix& m,
                     const char* paramID, ModDest dst, const juce::String& labelText, Style knobStyle)
    : apvts(a), modMatrix(m), modDest(dst), label(labelText), style(knobStyle) {
    param = apvts.getParameter(paramID);
    setRepaintsOnMouseActivity(true);
}

void UltraKnob::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();
    const float labelH = showLabel ? 15.0f : 0.0f;
    auto knobArea = bounds.withTrimmedBottom(labelH).reduced(2.0f);
    const float diam = std::min(knobArea.getWidth(), knobArea.getHeight());
    auto circle = juce::Rectangle<float>(diam, diam).withCentre(knobArea.getCentre());
    const auto centre = circle.getCentre();
    const float rad = diam * 0.5f - 2.0f;

    const float baseNorm = param ? param->getValue() : 0.0f;
    const bool hasMod = (modDest != ModDest::Count) && !modMatrix.getRoutesForDest(modDest).empty();
    const float liveNorm = hasMod ? modMatrix.getLiveModValue(modDest) : baseNorm;

    const float startAng = (style == Style::Full360) ? 0.0f : juce::MathConstants<float>::pi * 1.25f;
    const float endAng   = (style == Style::Full360) ? juce::MathConstants<float>::twoPi
                                                     : juce::MathConstants<float>::pi * 2.75f;
    auto normToAng = [&](float n) { return startAng + n * (endAng - startAng); };

    // Subtle dark knob center fill
    g.setColour(Colors::insetBg.withAlpha(0.75f));
    g.fillEllipse(circle.reduced(2.0f));

    // Background arc track
    const float strokeW = std::clamp(diam * 0.08f, 2.2f, 3.6f);
    juce::Path bgTrack;
    if (style == Style::Full360) {
        bgTrack.addEllipse(centre.x - rad, centre.y - rad, rad * 2.0f, rad * 2.0f);
    } else {
        bgTrack.addCentredArc(centre.x, centre.y, rad, rad, 0.0f, startAng, endAng, true);
    }
    g.setColour(isDragHover ? Colors::cyan.withAlpha(0.55f) : Colors::trackMid.withAlpha(activeVisual ? 0.85f : 0.45f));
    g.strokePath(bgTrack, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float valAng  = normToAng(baseNorm);
    const float liveAng = normToAng(liveNorm);
    const bool drawCyan = activeVisual && (accentAlways || hasMod || style == Style::Full360
                                           || (style == Style::Unipolar && baseNorm > 0.002f)
                                           || (style == Style::Bipolar && std::abs(baseNorm - 0.5f) > 0.005f));

    // Value arc (not drawn as full ring in Full360 unless modulated)
    if (style != Style::Full360) {
        const float anchorNorm = (style == Style::Bipolar) ? 0.5f : 0.0f;
        const float anchorAng  = normToAng(anchorNorm);

        if (std::abs(valAng - anchorAng) > 0.01f) {
            juce::Path valArc;
            valArc.addCentredArc(centre.x, centre.y, rad, rad, 0.0f,
                                 std::min(anchorAng, valAng), std::max(anchorAng, valAng), true);
            g.setColour(drawCyan ? Colors::cyan : Colors::textSecondary);
            g.strokePath(valArc, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // Live modulation excursion ring (glowing outer accent!)
    if (hasMod && std::abs(liveAng - valAng) > 0.01f) {
        juce::Path modArc;
        modArc.addCentredArc(centre.x, centre.y, rad + 2.5f, rad + 2.5f, 0.0f,
                             std::min(valAng, liveAng), std::max(valAng, liveAng), true);
        g.setColour(Colors::cyanBright.withAlpha(0.85f));
        g.strokePath(modArc, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Pointer indicator needle from inner radius to rim
    const float pointerAng = valAng - juce::MathConstants<float>::halfPi;
    const float innerR = (style == Style::Full360) ? 0.0f : rad * 0.36f;
    const float px0 = centre.x + std::cos(pointerAng) * innerR;
    const float py0 = centre.y + std::sin(pointerAng) * innerR;
    const float px1 = centre.x + std::cos(pointerAng) * (rad + 0.5f);
    const float py1 = centre.y + std::sin(pointerAng) * (rad + 0.5f);

    g.setColour(drawCyan ? Colors::cyan : Colors::textSecondary);
    g.drawLine(px0, py0, px1, py1, strokeW * 0.92f);

    // Drag-and-drop glow border
    if (isDragHover) {
        g.setColour(Colors::cyan);
        g.drawEllipse(circle.expanded(2.0f), 1.6f);
    }

    // Label or live value while dragging
    if (showLabel) {
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        juce::String text = label;
        if (isDragging && param) {
            const float val = param->convertFrom0to1(baseNorm);
            text = formatFn ? formatFn(val) : param->getText(baseNorm, 12);
        }
        g.setColour(isDragging ? Colors::cyan : (activeVisual ? Colors::textSecondary : Colors::textMuted));
        g.drawText(text, bounds.removeFromBottom(labelH), juce::Justification::centred, false);
    }
}

void UltraKnob::mouseDown(const juce::MouseEvent& e) {
    if (!param) return;
    if (e.mods.isRightButtonDown()) {
        juce::PopupMenu menu;
        menu.addItem(1, "Reset");
        if (modDest != ModDest::Count && !modMatrix.getRoutesForDest(modDest).empty())
            menu.addItem(2, "Remove All Modulations");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            if (res == 1 && param) {
                param->beginChangeGesture();
                param->setValueNotifyingHost(param->getDefaultValue());
                param->endChangeGesture();
                repaint();
            } else if (res == 2) {
                modMatrix.clearForDest(modDest);
            }
        });
        return;
    }
    dragStartNorm = param->getValue();
    isDragging = true;
    param->beginChangeGesture();
    repaint();
}

void UltraKnob::mouseDrag(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    const float sens = e.mods.isShiftDown() ? 0.0018f : 0.0055f;
    const float delta = -static_cast<float>(e.getDistanceFromDragStartY()) * sens;
    float next = dragStartNorm + delta;
    if (style == Style::Full360) {
        next = std::fmod(next, 1.0f);
        if (next < 0.0f) next += 1.0f;
    } else {
        next = std::clamp(next, 0.0f, 1.0f);
    }
    param->setValueNotifyingHost(next);
    repaint();
}

void UltraKnob::mouseUp(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    isDragging = false;
    param->endChangeGesture();
    repaint();
}

void UltraKnob::mouseDoubleClick(const juce::MouseEvent&) {
    if (!param) return;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->getDefaultValue());
    param->endChangeGesture();
    repaint();
}

void UltraKnob::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (!param) return;
    const float step = (e.mods.isShiftDown() ? 0.01f : 0.04f) * (wheel.deltaY >= 0.0f ? 1.0f : -1.0f);
    param->beginChangeGesture();
    param->setValueNotifyingHost(std::clamp(param->getValue() + step, 0.0f, 1.0f));
    param->endChangeGesture();
    repaint();
}

bool UltraKnob::isInterestedInDragSource(const SourceDetails& details) {
    ModSource src;
    return modDest != ModDest::Count && parseModDragDesc(details.description, src);
}

void UltraKnob::itemDropped(const SourceDetails& details) {
    isDragHover = false;
    ModSource src;
    if (modDest != ModDest::Count && parseModDragDesc(details.description, src)) {
        if (!modMatrix.isActive(src, modDest))
            modMatrix.setAmount(src, modDest, 0.35f);
    }
    repaint();
}

// ==================== UltraSlider ====================

UltraSlider::UltraSlider(juce::AudioProcessorValueTreeState& a, ModulationMatrix& m,
                         const char* paramID, ModDest dst, const juce::String& labelText)
    : apvts(a), modMatrix(m), modDest(dst), label(labelText) {
    param = apvts.getParameter(paramID);
}

void UltraSlider::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    auto trackArea = b.removeFromTop(12.0f).reduced(2.0f, 2.5f);
    const float norm = param ? param->getValue() : 0.0f;
    const bool hasMod = (modDest != ModDest::Count) && !modMatrix.getRoutesForDest(modDest).empty();
    const float liveNorm = hasMod ? modMatrix.getLiveModValue(modDest) : norm;

    g.setColour(isDragHover ? Colors::cyan.withAlpha(0.45f) : Colors::trackMid.withAlpha(0.75f));
    g.fillRoundedRectangle(trackArea, trackArea.getHeight() * 0.5f);

    if (norm > 0.002f) {
        auto fill = trackArea.withWidth(std::max(trackArea.getHeight(), trackArea.getWidth() * norm));
        g.setColour(activeVisual ? Colors::cyan : Colors::textSecondary);
        g.fillRoundedRectangle(fill, trackArea.getHeight() * 0.5f);
    }

    // Thin cyan modulation range bar along top edge (matching feedback-controls.png!)
    if (hasMod) {
        const float x0 = trackArea.getX() + trackArea.getWidth() * std::min(norm, liveNorm);
        const float x1 = trackArea.getX() + trackArea.getWidth() * std::max(norm, liveNorm);
        g.setColour(Colors::cyanBright);
        g.fillRect(x0, trackArea.getY() - 2.0f, std::max(2.0f, x1 - x0), 1.8f);
    }

    if (isDragHover) {
        g.setColour(Colors::cyan);
        g.drawRoundedRectangle(trackArea.expanded(2.0f), 4.0f, 1.4f);
    }

    g.setFont(juce::Font(juce::FontOptions(10.5f)));
    g.setColour(activeVisual ? Colors::textSecondary : Colors::textMuted);
    g.drawText(label, b, juce::Justification::centred, false);
}

void UltraSlider::mouseDown(const juce::MouseEvent& e) {
    if (!param) return;
    if (e.mods.isRightButtonDown()) {
        juce::PopupMenu menu;
        menu.addItem(1, "Reset");
        if (modDest != ModDest::Count && !modMatrix.getRoutesForDest(modDest).empty())
            menu.addItem(2, "Remove All Modulations");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            if (res == 1 && param) {
                param->beginChangeGesture();
                param->setValueNotifyingHost(param->getDefaultValue());
                param->endChangeGesture();
            } else if (res == 2) {
                modMatrix.clearForDest(modDest);
            }
        });
        return;
    }
    dragStartNorm = param->getValue();
    param->beginChangeGesture();
    const float clickNorm = std::clamp((e.position.x - 2.0f) / std::max(1.0f, static_cast<float>(getWidth() - 4)), 0.0f, 1.0f);
    param->setValueNotifyingHost(clickNorm);
    dragStartNorm = clickNorm;
    repaint();
}

void UltraSlider::mouseDrag(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    const float dx = static_cast<float>(e.getDistanceFromDragStartX()) / std::max(1.0f, static_cast<float>(getWidth() - 4));
    const float sens = e.mods.isShiftDown() ? 0.25f : 1.0f;
    param->setValueNotifyingHost(std::clamp(dragStartNorm + dx * sens, 0.0f, 1.0f));
    repaint();
}

void UltraSlider::mouseUp(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    param->endChangeGesture();
}

void UltraSlider::mouseDoubleClick(const juce::MouseEvent&) {
    if (!param) return;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->getDefaultValue());
    param->endChangeGesture();
    repaint();
}

bool UltraSlider::isInterestedInDragSource(const SourceDetails& details) {
    ModSource src;
    return modDest != ModDest::Count && parseModDragDesc(details.description, src);
}

void UltraSlider::itemDropped(const SourceDetails& details) {
    isDragHover = false;
    ModSource src;
    if (modDest != ModDest::Count && parseModDragDesc(details.description, src)) {
        if (!modMatrix.isActive(src, modDest))
            modMatrix.setAmount(src, modDest, 0.35f);
    }
    repaint();
}

// ==================== UltraReadout ====================

UltraReadout::UltraReadout(juce::AudioProcessorValueTreeState& a, ModulationMatrix& m,
                           const char* paramID, ModDest dst, const juce::String& labelText,
                           std::function<juce::String(float)> formatter, bool discreteSteps, bool labelOnTop)
    : apvts(a), modMatrix(m), modDest(dst), label(labelText), formatFn(std::move(formatter)),
      discrete(discreteSteps), lblTop(labelOnTop) {
    param = apvts.getParameter(paramID);
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
}

void UltraReadout::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    const float norm = param ? param->getValue() : 0.0f;
    const float val  = param ? param->convertFrom0to1(norm) : 0.0f;
    const bool hasMod = (modDest != ModDest::Count) && !modMatrix.getRoutesForDest(modDest).empty();
    const float liveNorm = hasMod ? modMatrix.getLiveModValue(modDest) : norm;

    if (isDragHover) {
        g.setColour(Colors::cyan.withAlpha(0.18f));
        g.fillRoundedRectangle(b.reduced(4.0f, 2.0f), 5.0f);
        g.setColour(Colors::cyan);
        g.drawRoundedRectangle(b.reduced(4.0f, 2.0f), 5.0f, 1.2f);
    }

    // Left vertical cyan modulation indicator bar (matches STRETCH in visualizer.png!)
    if (hasMod) {
        const float barX = b.getX() + 10.0f;
        const float barTop = b.getY() + 6.0f;
        const float barH = b.getHeight() - 12.0f;
        g.setColour(Colors::trackDark);
        g.fillRect(barX, barTop, 2.0f, barH);
        const float y0 = barTop + barH * (1.0f - std::max(norm, liveNorm));
        const float y1 = barTop + barH * (1.0f - std::min(norm, liveNorm));
        g.setColour(Colors::cyan);
        g.fillRect(barX, y0, 2.0f, std::max(3.0f, y1 - y0));
    }

    if (lblTop) {
        auto topHalf = b.removeFromTop(b.getHeight() * 0.45f);
        g.setFont(juce::Font(juce::FontOptions(9.5f)));
        g.setColour(Colors::textSecondary);
        g.drawText(label, topHalf, juce::Justification::centredBottom, false);

        g.setFont(juce::Font(juce::FontOptions(12.5f).withStyle("Bold")));
        g.setColour(Colors::textPrimary);
        g.drawText(formatFn ? formatFn(val) : juce::String(val, 1), b, juce::Justification::centredTop, false);
    } else {
        auto topHalf = b.removeFromTop(b.getHeight() * 0.54f);
        g.setFont(juce::Font(juce::FontOptions(13.0f).withStyle("Bold")));
        g.setColour(Colors::textPrimary);
        g.drawText(formatFn ? formatFn(val) : juce::String(val, 1), topHalf, juce::Justification::centredBottom, false);

        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.setColour(Colors::textSecondary);
        g.drawText(label, b, juce::Justification::centredTop, false);
    }
}

void UltraReadout::mouseDown(const juce::MouseEvent& e) {
    if (!param) return;
    if (e.mods.isRightButtonDown()) {
        juce::PopupMenu menu;
        menu.addItem(1, "Reset");
        if (modDest != ModDest::Count && !modMatrix.getRoutesForDest(modDest).empty())
            menu.addItem(2, "Remove All Modulations");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
            if (res == 1 && param) {
                param->beginChangeGesture();
                param->setValueNotifyingHost(param->getDefaultValue());
                param->endChangeGesture();
            } else if (res == 2) {
                modMatrix.clearForDest(modDest);
            }
        });
        return;
    }
    dragStartNorm = param->getValue();
    param->beginChangeGesture();
}

void UltraReadout::mouseDrag(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    const float sens = discrete ? 0.012f : (e.mods.isShiftDown() ? 0.0015f : 0.0055f);
    const float next = std::clamp(dragStartNorm - static_cast<float>(e.getDistanceFromDragStartY()) * sens, 0.0f, 1.0f);
    param->setValueNotifyingHost(next);
    repaint();
}

void UltraReadout::mouseUp(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    param->endChangeGesture();
}

void UltraReadout::mouseDoubleClick(const juce::MouseEvent&) {
    if (!param) return;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->getDefaultValue());
    param->endChangeGesture();
    repaint();
}

bool UltraReadout::isInterestedInDragSource(const SourceDetails& details) {
    ModSource src;
    return modDest != ModDest::Count && parseModDragDesc(details.description, src);
}

void UltraReadout::itemDropped(const SourceDetails& details) {
    isDragHover = false;
    ModSource src;
    if (modDest != ModDest::Count && parseModDragDesc(details.description, src)) {
        if (!modMatrix.isActive(src, modDest))
            modMatrix.setAmount(src, modDest, 0.35f);
    }
    repaint();
}

} // namespace ultracomb
