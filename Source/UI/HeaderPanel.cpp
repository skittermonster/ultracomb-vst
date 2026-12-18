#include "HeaderPanel.h"
#include <cmath>

namespace ultracomb {

// ==================== StereoMeterSlider ====================

StereoMeterSlider::StereoMeterSlider(juce::AudioProcessorValueTreeState& a, ModulationMatrix& m,
                                     const char* paramID, ModDest dst,
                                     std::function<std::pair<float, float>()> meterFn)
    : apvts(a), modMatrix(m), modDest(dst), getLevels(std::move(meterFn)) {
    param = apvts.getParameter(paramID);
}

void StereoMeterSlider::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    auto meterArea = b.withTrimmedBottom(9.0f);
    const float barH = (meterArea.getHeight() - 3.0f) * 0.5f;
    auto topBar = meterArea.withHeight(barH);
    auto botBar = meterArea.withTop(meterArea.getY() + barH + 3.0f).withHeight(barH);

    auto [lvlL, lvlR] = getLevels ? getLevels() : std::pair<float, float>{ 0.0f, 0.0f };
    // Map peak to perceptual meter scale (-48 dB .. +6 dB)
    auto peakToNorm = [](float lin) {
        if (lin <= 1e-4f) return 0.0f;
        const float db = 20.0f * std::log10(lin);
        return std::clamp((db + 48.0f) / 54.0f, 0.0f, 1.0f);
    };
    const float tL = peakToNorm(lvlL);
    const float tR = peakToNorm(lvlR);
    smoothL = (tL > smoothL) ? tL : (smoothL * 0.86f + tL * 0.14f);
    smoothR = (tR > smoothR) ? tR : (smoothR * 0.86f + tR * 0.14f);

    // Draw background capsules
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(topBar, barH * 0.5f);
    g.fillRoundedRectangle(botBar, barH * 0.5f);
    g.setColour(isDragHover ? Colors::cyan : Colors::borderBright);
    g.drawRoundedRectangle(topBar, barH * 0.5f, 1.0f);
    g.drawRoundedRectangle(botBar, barH * 0.5f, 1.0f);

    // Fill cyan peak bars
    if (smoothL > 0.005f) {
        g.setColour(smoothL > 0.92f ? Colors::dangerRed : Colors::cyan);
        g.fillRoundedRectangle(topBar.withWidth(topBar.getWidth() * smoothL), barH * 0.5f);
    }
    if (smoothR > 0.005f) {
        g.setColour(smoothR > 0.92f ? Colors::dangerRed : Colors::cyan);
        g.fillRoundedRectangle(botBar.withWidth(botBar.getWidth() * smoothR), barH * 0.5f);
    }

    // Gain / Threshold vertical line + triangle pointer underneath
    const float norm = param ? param->getValue() : 0.667f;
    const bool hasMod = (modDest != ModDest::Count) && !modMatrix.getRoutesForDest(modDest).empty();
    const float liveNorm = hasMod ? modMatrix.getLiveModValue(modDest) : norm;

    const float xHandle = meterArea.getX() + norm * meterArea.getWidth();
    g.setColour(Colors::textSecondary.withAlpha(0.75f));
    g.drawVerticalLine(static_cast<int>(xHandle), topBar.getY(), botBar.getBottom());

    if (hasMod) {
        const float xLive = meterArea.getX() + liveNorm * meterArea.getWidth();
        g.setColour(Colors::cyanBright);
        g.drawVerticalLine(static_cast<int>(xLive), topBar.getY(), botBar.getBottom());
    }

    juce::Path tri;
    const float ty = botBar.getBottom() + 2.0f;
    tri.addTriangle(xHandle, ty, xHandle - 4.2f, ty + 6.0f, xHandle + 4.2f, ty + 6.0f);
    g.setColour(Colors::textPrimary.withAlpha(0.85f));
    g.fillPath(tri);
}

void StereoMeterSlider::mouseDown(const juce::MouseEvent& e) {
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
    param->beginChangeGesture();
    const float n = std::clamp(e.position.x / std::max(1.0f, static_cast<float>(getWidth())), 0.0f, 1.0f);
    param->setValueNotifyingHost(n);
    dragStartNorm = n;
    repaint();
}

void StereoMeterSlider::mouseDrag(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    const float sens = e.mods.isShiftDown() ? 0.25f : 1.0f;
    const float dx = static_cast<float>(e.getDistanceFromDragStartX()) / std::max(1.0f, static_cast<float>(getWidth()));
    param->setValueNotifyingHost(std::clamp(dragStartNorm + dx * sens, 0.0f, 1.0f));
    repaint();
}

void StereoMeterSlider::mouseUp(const juce::MouseEvent& e) {
    if (!param || e.mods.isRightButtonDown()) return;
    param->endChangeGesture();
}

void StereoMeterSlider::mouseDoubleClick(const juce::MouseEvent&) {
    if (!param) return;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->getDefaultValue());
    param->endChangeGesture();
    repaint();
}

bool StereoMeterSlider::isInterestedInDragSource(const SourceDetails& details) {
    ModSource src;
    return modDest != ModDest::Count && parseModDragDesc(details.description, src);
}

void StereoMeterSlider::itemDropped(const SourceDetails& details) {
    isDragHover = false;
    ModSource src;
    if (modDest != ModDest::Count && parseModDragDesc(details.description, src)) {
        if (!modMatrix.isActive(src, modDest))
            modMatrix.setAmount(src, modDest, 0.35f);
    }
    repaint();
}

// ==================== MacroSlotComponent ====================

MacroSlotComponent::MacroSlotComponent(UltraCombAudioProcessor& proc, int macroIdx)
    : processor(proc), index(macroIdx) {
    const char* pids[4] = { ParamID::macro1, ParamID::macro2, ParamID::macro3, ParamID::macro4 };
    const auto dst = static_cast<ModDest>(static_cast<int>(ModDest::Macro1) + macroIdx);
    knob = std::make_unique<UltraKnob>(proc.getAPVTS(), proc.getModMatrix(), pids[macroIdx], dst, "", UltraKnob::Style::Unipolar);
    knob->setLabelVisible(false);
    addAndMakeVisible(*knob);
    refreshModBadges();
}

void MacroSlotComponent::refreshModBadges() {
    for (auto& b : badges) removeChildComponent(b.get());
    badges.clear();

    const auto src = static_cast<ModSource>(static_cast<int>(ModSource::Macro1) + index);
    auto routes = processor.getModMatrix().getRoutesForSource(src);
    for (const auto& r : routes) {
        auto badge = std::make_unique<ModBadgeMiniKnob>(processor.getModMatrix(), src, r.dest);
        addAndMakeVisible(*badge);
        badges.push_back(std::move(badge));
    }
    resized();
    repaint();
}

void MacroSlotComponent::paint(juce::Graphics& g) {
    const auto src = static_cast<ModSource>(static_cast<int>(ModSource::Macro1) + index);
    const bool hasRoutes = !processor.getModMatrix().getRoutesForSource(src).empty();
    const juce::String name = processor.getModMatrix().getMacroName(index);

    auto rightArea = getLocalBounds().withTrimmedLeft(44);
    auto nameArea = rightArea.removeFromTop(20);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(hasRoutes ? Colors::cyan : Colors::textSecondary);
    g.drawText(name, nameArea, juce::Justification::centredLeft, true);

    // Subtle drag hint on empty space if hovered
    if (isMouseOver(true) && badges.empty()) {
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.setColour(Colors::textMuted);
        g.drawText("Drag to assign", rightArea, juce::Justification::centredLeft, false);
    }
}

void MacroSlotComponent::resized() {
    knob->setBounds(4, (getHeight() - 36) / 2, 36, 36);
    int bx = 44;
    const int by = 22;
    for (auto& b : badges) {
        b->setBounds(bx, by, 16, 16);
        bx += 18;
    }
    if (renameEditor)
        renameEditor->setBounds(42, 2, getWidth() - 44, 19);
}

void MacroSlotComponent::beginRename() {
    renameEditor = std::make_unique<juce::TextEditor>();
    renameEditor->setText(processor.getModMatrix().getMacroName(index), false);
    renameEditor->selectAll();
    renameEditor->onReturnKey = [this]() {
        processor.getModMatrix().setMacroName(index, renameEditor->getText());
        renameEditor.reset();
        repaint();
    };
    renameEditor->onEscapeKey = [this]() { renameEditor.reset(); };
    renameEditor->onFocusLost = [this]() {
        if (renameEditor) {
            processor.getModMatrix().setMacroName(index, renameEditor->getText());
            renameEditor.reset();
            repaint();
        }
    };
    addAndMakeVisible(*renameEditor);
    resized();
    renameEditor->grabKeyboardFocus();
}

void MacroSlotComponent::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown()) {
        juce::PopupMenu menu;
        menu.addItem(1, "Rename Macro");
        const auto src = static_cast<ModSource>(static_cast<int>(ModSource::Macro1) + index);
        if (!processor.getModMatrix().getRoutesForSource(src).empty())
            menu.addItem(2, "Clear Macro Assignments");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, src](int res) {
            if (res == 1) beginRename();
            else if (res == 2) processor.getModMatrix().clearForSource(src);
        });
        return;
    }
    dragStarted = false;
}

void MacroSlotComponent::mouseDrag(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown() || dragStarted) return;
    if (e.getDistanceFromDragStart() > 4) {
        dragStarted = true;
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this)) {
            const auto src = static_cast<ModSource>(static_cast<int>(ModSource::Macro1) + index);
            juce::Image badgeImg(juce::Image::ARGB, 24, 24, true);
            {
                juce::Graphics ig(badgeImg);
                ig.setColour(Colors::cyan);
                ig.fillEllipse(4, 4, 16, 16);
                ig.setColour(Colors::bgOuter);
                ig.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
                ig.drawText("M" + juce::String(index + 1), 0, 0, 24, 24, juce::Justification::centred);
            }
            container->startDragging(makeModDragDesc(src), this, juce::ScaledImage(badgeImg), true);
        }
    }
}

void MacroSlotComponent::mouseUp(const juce::MouseEvent&) {
    dragStarted = false;
}

// ==================== HeaderPanel ====================

HeaderPanel::HeaderPanel(UltraCombAudioProcessor& proc) : processor(proc) {
    outMeter = std::make_unique<StereoMeterSlider>(
        proc.getAPVTS(), proc.getModMatrix(), ParamID::outputGain, ModDest::OutputGain,
        [&proc]() { return std::pair<float, float>{ proc.getOutputPeakL(), proc.getOutputPeakR() }; });
    addAndMakeVisible(*outMeter);

    for (int i = 0; i < 4; ++i) {
        macros[static_cast<size_t>(i)] = std::make_unique<MacroSlotComponent>(proc, i);
        addAndMakeVisible(*macros[static_cast<size_t>(i)]);
    }
}

void HeaderPanel::setActiveView(ActiveView view) {
    currentView = view;
    repaint();
}

void HeaderPanel::refreshFromState() {
    const uint32_t ver = processor.getModMatrix().getVersion();
    if (ver != lastModVer) {
        lastModVer = ver;
        for (auto& m : macros) m->refreshModBadges();
    }
    outMeter->repaint();
    repaint();
}

void HeaderPanel::resized() {
    const float w = static_cast<float>(getWidth());
    powerRect    = { 14.0f, 12.0f, 24.0f, 24.0f };
    settingsRect = { 46.0f, 12.0f, 24.0f, 24.0f };
    emblemRect   = { w - 74.0f, 11.0f, 60.0f, 26.0f };

    // Row 2: MAIN/FX tabs (or BACK), Preset bar, Output Meter
    const float r2y = 48.0f;
    tabMainRect = { 14.0f, r2y, 56.0f, 24.0f };
    tabFxRect   = { 70.0f, r2y, 56.0f, 24.0f };
    backBtnRect = { 14.0f, r2y, 112.0f, 24.0f };

    const float cx = w * 0.5f;
    diceRect       = { cx - 108.0f, r2y + 2.0f, 20.0f, 20.0f };
    prevRect       = { cx - 84.0f,  r2y,        18.0f, 24.0f };
    presetNameRect = { cx - 64.0f,  r2y,       128.0f, 24.0f };
    nextRect       = { cx + 66.0f,  r2y,        18.0f, 24.0f };
    dotsRect       = { cx + 88.0f,  r2y,        18.0f, 24.0f };

    outMeter->setBounds(static_cast<int>(w - 134.0f), static_cast<int>(r2y + 2.0f), 120, 22);

    // Row 3: 4 Macros
    const int macroY = 92;
    const int macroH = getHeight() - macroY - 6;
    const int slotW = (getWidth() - 24) / 4;
    for (int i = 0; i < 4; ++i) {
        macros[static_cast<size_t>(i)]->setBounds(12 + i * slotW, macroY, slotW, macroH);
    }
}

void HeaderPanel::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(b, 10.0f);
    g.setColour(Colors::border);
    g.drawRoundedRectangle(b.reduced(0.5f), 10.0f, 1.0f);

    // Subtle divider between top bar and macro strip
    g.setColour(Colors::border.withAlpha(0.8f));
    g.drawHorizontalLine(85, 1.0f, b.getWidth() - 1.0f);

    // 1. Power / Bypass button + status dot
    const bool bypassed = processor.getAPVTS().getRawParameterValue(ParamID::bypass)->load() > 0.5f;
    UltraLookAndFeel::drawPowerIcon(g, powerRect, bypassed ? Colors::textMuted : Colors::textSecondary);
    if (!bypassed) {
        g.setColour(Colors::cyan);
        g.fillEllipse(powerRect.getRight() - 4.0f, powerRect.getY() - 2.0f, 5.0f, 5.0f);
    }

    // 2. Settings gear + active dot
    UltraLookAndFeel::drawGearIcon(g, settingsRect, settingsOpen ? Colors::textPrimary : Colors::textSecondary);
    if (settingsOpen) {
        g.setColour(Colors::cyan);
        g.fillEllipse(settingsRect.getRight() - 3.0f, settingsRect.getY() - 2.0f, 5.0f, 5.0f);
    }

    // 3. Glowing ULTRACOMB Logo
    UltraLookAndFeel::drawUltraCombLogo(g, { b.getCentreX() - 120.0f, 8.0f, 240.0f, 34.0f });

    // 4. Right geometric emblem
    UltraLookAndFeel::drawEmblemIcons(g, emblemRect, Colors::textMuted.brighter(0.15f));

    // 5. MAIN | FX pill OR <- BACK button
    if (currentView == ActiveView::Presets) {
        g.setColour(Colors::cardBgLight);
        g.fillRoundedRectangle(backBtnRect, 5.0f);
        g.setColour(Colors::borderBright);
        g.drawRoundedRectangle(backBtnRect, 5.0f, 1.0f);
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.setColour(Colors::textPrimary);
        g.drawText(juce::CharPointer_UTF8("\xe2\x86\x90  BACK"), backBtnRect, juce::Justification::centred, false);
    } else {
        auto fullPill = tabMainRect.getUnion(tabFxRect);
        g.setColour(Colors::insetBg);
        g.fillRoundedRectangle(fullPill, 5.0f);
        g.setColour(Colors::cardBgLight);
        g.fillRoundedRectangle(currentView == ActiveView::Main ? tabMainRect : tabFxRect, 5.0f);
        g.setColour(Colors::borderBright);
        g.drawRoundedRectangle(fullPill, 5.0f, 1.0f);
        g.drawVerticalLine(static_cast<int>(tabMainRect.getRight()), fullPill.getY(), fullPill.getBottom());

        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.setColour(currentView == ActiveView::Main ? Colors::cyan : Colors::textSecondary);
        g.drawText("MAIN", tabMainRect, juce::Justification::centred, false);
        g.setColour(currentView == ActiveView::FX ? Colors::cyan : Colors::textSecondary);
        g.drawText("FX", tabFxRect, juce::Justification::centred, false);
    }

    // 6. Preset controls: Dice | < | Name | > | ⋮
    UltraLookAndFeel::drawDiceIcon(g, diceRect, Colors::textSecondary);
    g.setFont(juce::Font(juce::FontOptions(13.5f)));
    g.setColour(Colors::textSecondary);
    g.drawText("<", prevRect, juce::Justification::centred, false);
    g.drawText(">", nextRect, juce::Justification::centred, false);

    g.setFont(juce::Font(juce::FontOptions(13.5f)));
    g.setColour(currentView == ActiveView::Presets ? Colors::cyan : Colors::textPrimary);
    g.drawText(processor.getPresetManager().getCurrentInfo().name, presetNameRect, juce::Justification::centred, true);

    // 3 vertical dots
    g.setColour(Colors::textSecondary);
    const float dx = dotsRect.getCentreX();
    const float dy = dotsRect.getCentreY();
    g.fillEllipse(dx - 1.2f, dy - 6.0f, 2.4f, 2.4f);
    g.fillEllipse(dx - 1.2f, dy - 1.2f, 2.4f, 2.4f);
    g.fillEllipse(dx - 1.2f, dy + 3.6f, 2.4f, 2.4f);
}

void HeaderPanel::showPresetMenu() {
    auto& pm = processor.getPresetManager();
    juce::PopupMenu menu;
    menu.addItem(1, "Save Preset");
    menu.addItem(2, "Init Preset");
    menu.addItem(3, "Randomize Preset");
    menu.addItem(4, "Open Presets Folder");
    menu.addSeparator();
    menu.addItem(5, "Undo", pm.canUndo());
    menu.addItem(6, "Redo", pm.canRedo());

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
        auto& p = processor.getPresetManager();
        if (res == 1 && onRequestSavePreset) onRequestSavePreset();
        else if (res == 2) p.loadInitPreset();
        else if (res == 3) p.randomizePreset();
        else if (res == 4) p.getUserPresetsFolder().revealToUser();
        else if (res == 5) p.undo();
        else if (res == 6) p.redo();
        repaint();
    });
}

void HeaderPanel::mouseDown(const juce::MouseEvent& e) {
    const auto pt = e.position;
    if (powerRect.contains(pt)) {
        if (auto* p = processor.getAPVTS().getParameter(ParamID::bypass)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            p->endChangeGesture();
        }
        repaint();
        return;
    }
    if (settingsRect.contains(pt)) {
        if (onToggleSettings) onToggleSettings();
        return;
    }
    if (emblemRect.contains(pt)) {
        if (onOpenAbout) onOpenAbout();
        return;
    }
    if (currentView == ActiveView::Presets) {
        if (backBtnRect.contains(pt)) {
            if (onViewChanged) onViewChanged(ActiveView::Main);
            return;
        }
    } else {
        if (tabMainRect.contains(pt) && onViewChanged) { onViewChanged(ActiveView::Main); return; }
        if (tabFxRect.contains(pt) && onViewChanged)   { onViewChanged(ActiveView::FX);   return; }
    }

    if (diceRect.contains(pt)) {
        processor.getPresetManager().randomizePreset();
        repaint();
        return;
    }
    if (prevRect.contains(pt)) {
        processor.getPresetManager().loadPrevPreset();
        repaint();
        return;
    }
    if (nextRect.contains(pt)) {
        processor.getPresetManager().loadNextPreset();
        repaint();
        return;
    }
    if (presetNameRect.contains(pt)) {
        if (onViewChanged)
            onViewChanged(currentView == ActiveView::Presets ? ActiveView::Main : ActiveView::Presets);
        return;
    }
    if (dotsRect.contains(pt)) {
        showPresetMenu();
        return;
    }
}

} // namespace ultracomb
