#include "LFOPanel.h"
#include <cmath>

namespace ultracomb {

// ==================== LFOCurveEditor ====================

LFOCurveEditor::LFOCurveEditor(UltraCombAudioProcessor& proc, int lfoIdx)
    : processor(proc), lfoIndex(lfoIdx) {}

void LFOCurveEditor::setLfoIndex(int idx) {
    lfoIndex = std::clamp(idx, 0, 3);
    repaint();
}

juce::Point<float> LFOCurveEditor::ptToScreen(float x, float y) const noexcept {
    auto r = getLocalBounds().toFloat().reduced(5.0f);
    return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() };
}

juce::Point<float> LFOCurveEditor::screenToPt(juce::Point<float> s) const noexcept {
    auto r = getLocalBounds().toFloat().reduced(5.0f);
    return {
        std::clamp((s.x - r.getX()) / std::max(1.0f, r.getWidth()), 0.0f, 1.0f),
        std::clamp(1.0f - (s.y - r.getY()) / std::max(1.0f, r.getHeight()), 0.0f, 1.0f)
    };
}

void LFOCurveEditor::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Colors::graphBg);
    g.fillRoundedRectangle(b, 7.0f);

    auto& lfo = processor.getLFOs()[static_cast<size_t>(lfoIndex)];
    const int gridX = lfo.getGridDivisions();
    auto r = b.reduced(5.0f);

    // Subtle grid lines (horizontal 4 divisions, vertical gridX divisions)
    if (gridX > 0) {
        g.setColour(Colors::border.withAlpha(0.42f));
        for (int i = 1; i < gridX; ++i) {
            const float gx = r.getX() + r.getWidth() * (static_cast<float>(i) / static_cast<float>(gridX));
            g.drawVerticalLine(static_cast<int>(gx), b.getY() + 1.0f, b.getBottom() - 1.0f);
        }
        for (int i = 1; i < 4; ++i) {
            const float gy = r.getY() + r.getHeight() * (static_cast<float>(i) / 4.0f);
            g.drawHorizontalLine(static_cast<int>(gy), b.getX() + 1.0f, b.getRight() - 1.0f);
        }
    }

    const auto pts = lfo.getPoints();

    // Draw curve & translucent cyan-teal under-fill
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(b.reduced(1.0f), 6.5f);
        g.reduceClipRegion(clip);

        juce::Path strokePath;
        juce::Path fillPath;
        const int steps = std::max(64, static_cast<int>(r.getWidth()));
        fillPath.startNewSubPath(r.getX(), b.getBottom());

        for (int i = 0; i <= steps; ++i) {
            const float ph = static_cast<float>(i) / static_cast<float>(steps);
            const float val = evaluateLFOCurve(pts, ph);
            const auto sp = ptToScreen(ph, val);
            if (i == 0) strokePath.startNewSubPath(sp);
            else strokePath.lineTo(sp);
            fillPath.lineTo(sp);
        }
        fillPath.lineTo(r.getRight(), b.getBottom());
        fillPath.closeSubPath();

        g.setColour(Colors::cyanFill);
        g.fillPath(fillPath);
        g.setColour(Colors::cyan);
        g.strokePath(strokePath, juce::PathStrokeType(1.6f));

        // Live vertical white playhead cursor!
        const float playPh = lfo.getCurrentPhase();
        const float px = r.getX() + playPh * r.getWidth();
        g.setColour(Colors::textPrimary.withAlpha(0.88f));
        g.drawLine(px, b.getY() + 1.0f, px, b.getBottom() - 1.0f, 1.4f);

        // Tension mid-segment handles (small solid cyan dots)
        g.setColour(Colors::cyan);
        for (size_t i = 0; i + 1 < pts.size(); ++i) {
            const float mx = 0.5f * (pts[i].x + pts[i + 1].x);
            const float my = evaluateLFOCurve(pts, mx);
            const auto sp = ptToScreen(mx, my);
            g.fillEllipse(sp.x - 2.6f, sp.y - 2.6f, 5.2f, 5.2f);
        }

        // Anchor points (hollow cyan rings with dark centers, matching lfo-controls.png!)
        for (const auto& pt : pts) {
            const auto sp = ptToScreen(pt.x, pt.y);
            g.setColour(Colors::graphBg);
            g.fillEllipse(sp.x - 4.0f, sp.y - 4.0f, 8.0f, 8.0f);
            g.setColour(Colors::cyan);
            g.drawEllipse(sp.x - 4.0f, sp.y - 4.0f, 8.0f, 8.0f, 1.6f);
        }
    }

    g.setColour(Colors::border);
    g.drawRoundedRectangle(b.reduced(0.5f), 7.0f, 1.0f);
}

void LFOCurveEditor::showContextMenu() {
    auto& lfo = processor.getLFOs()[static_cast<size_t>(lfoIndex)];
    juce::PopupMenu menu;

    juce::PopupMenu shapes;
    shapes.addItem(10, "Sine");
    shapes.addItem(11, "Ramp Down");
    shapes.addItem(12, "Ramp Up");
    shapes.addItem(13, "Triangle");
    shapes.addItem(14, "Square");
    shapes.addItem(15, "Pluck");
    shapes.addItem(16, "Half Sine");
    shapes.addItem(17, "Bump");
    shapes.addItem(18, "Double Peak");
    shapes.addItem(19, "Random Steps");
    menu.addSubMenu("Curve Presets", shapes);

    juce::PopupMenu grid;
    const int curG = lfo.getGridDivisions();
    grid.addItem(30, "Off", true, curG == 0);
    grid.addItem(31, "4",   true, curG == 4);
    grid.addItem(32, "6",   true, curG == 6);
    grid.addItem(33, "8",   true, curG == 8);
    grid.addItem(34, "12",  true, curG == 12);
    grid.addItem(35, "16",  true, curG == 16);
    menu.addSubMenu("Grid Size", grid);

    menu.addSeparator();
    menu.addItem(40, "Flip Vertical");
    menu.addItem(41, "Flip Horizontal");
    menu.addItem(42, "Copy Curve");
    menu.addItem(43, "Paste Curve", !clipboardCurve.empty());

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int res) {
        auto& l = processor.getLFOs()[static_cast<size_t>(lfoIndex)];
        if (res >= 10 && res <= 19) {
            l.setPoints(makeLFOCurvePreset(static_cast<LFOCurvePreset>(res - 10)));
        } else if (res == 30) l.setGridDivisions(0);
        else if (res == 31) l.setGridDivisions(4);
        else if (res == 32) l.setGridDivisions(6);
        else if (res == 33) l.setGridDivisions(8);
        else if (res == 34) l.setGridDivisions(12);
        else if (res == 35) l.setGridDivisions(16);
        else if (res == 40) {
            auto pts = l.getPoints();
            for (auto& pt : pts) { pt.y = 1.0f - pt.y; pt.tension = -pt.tension; }
            l.setPoints(pts);
        } else if (res == 41) {
            auto pts = l.getPoints();
            std::vector<LFOPoint> flipped;
            for (int i = static_cast<int>(pts.size()) - 1; i >= 0; --i) {
                LFOPoint p = pts[static_cast<size_t>(i)];
                p.x = 1.0f - p.x;
                p.tension = (i > 0) ? -pts[static_cast<size_t>(i - 1)].tension : 0.0f;
                flipped.push_back(p);
            }
            l.setPoints(flipped);
        } else if (res == 42) {
            clipboardCurve = l.getPoints();
        } else if (res == 43 && !clipboardCurve.empty()) {
            l.setPoints(clipboardCurve);
        }
        repaint();
    });
}

void LFOCurveEditor::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown()) {
        showContextMenu();
        return;
    }

    auto& lfo = processor.getLFOs()[static_cast<size_t>(lfoIndex)];
    const auto pts = lfo.getPoints();

    // 1. Check anchor points first
    for (size_t i = 0; i < pts.size(); ++i) {
        if (e.position.getDistanceFrom(ptToScreen(pts[i].x, pts[i].y)) < 9.0f) {
            dragKind = DragKind::Anchor;
            dragIdx  = static_cast<int>(i);
            return;
        }
    }

    // 2. Check mid-segment tension dots
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const float mx = 0.5f * (pts[i].x + pts[i + 1].x);
        const float my = evaluateLFOCurve(pts, mx);
        if (e.position.getDistanceFrom(ptToScreen(mx, my)) < 9.0f) {
            dragKind = DragKind::Tension;
            dragIdx  = static_cast<int>(i);
            dragStartTension = pts[i].tension;
            return;
        }
    }

    dragKind = DragKind::None;
    dragIdx = -1;
}

void LFOCurveEditor::mouseDrag(const juce::MouseEvent& e) {
    if (dragKind == DragKind::None || dragIdx < 0) return;

    auto& lfo = processor.getLFOs()[static_cast<size_t>(lfoIndex)];
    auto pts = lfo.getPoints();
    if (dragIdx >= static_cast<int>(pts.size())) return;

    if (dragKind == DragKind::Anchor) {
        auto p = screenToPt(e.position);
        const int gridX = lfo.getGridDivisions();
        const bool snap = (gridX > 0) && !e.mods.isShiftDown() && !e.mods.isAltDown();
        if (snap) {
            p.x = std::round(p.x * static_cast<float>(gridX)) / static_cast<float>(gridX);
            p.y = std::round(p.y * 4.0f) / 4.0f;
        }

        if (dragIdx == 0) {
            pts[0].x = 0.0f;
            pts[0].y = p.y;
        } else if (dragIdx == static_cast<int>(pts.size()) - 1) {
            pts.back().x = 1.0f;
            pts.back().y = p.y;
        } else {
            const float minX = pts[static_cast<size_t>(dragIdx - 1)].x + 0.005f;
            const float maxX = pts[static_cast<size_t>(dragIdx + 1)].x - 0.005f;
            pts[static_cast<size_t>(dragIdx)].x = std::clamp(p.x, minX, maxX);
            pts[static_cast<size_t>(dragIdx)].y = p.y;
        }
        lfo.setPoints(pts);
        repaint();
    } else if (dragKind == DragKind::Tension && dragIdx + 1 < static_cast<int>(pts.size())) {
        const float dy = -static_cast<float>(e.getDistanceFromDragStartY()) * 0.012f;
        // Adjust sign so dragging UP always lifts the curve upward!
        const float dir = (pts[static_cast<size_t>(dragIdx + 1)].y >= pts[static_cast<size_t>(dragIdx)].y) ? 1.0f : -1.0f;
        pts[static_cast<size_t>(dragIdx)].tension = std::clamp(dragStartTension + dy * dir, -0.95f, 0.95f);
        lfo.setPoints(pts);
        repaint();
    }
}

void LFOCurveEditor::mouseUp(const juce::MouseEvent&) {
    dragKind = DragKind::None;
    dragIdx = -1;
}

void LFOCurveEditor::mouseDoubleClick(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown()) return;
    auto& lfo = processor.getLFOs()[static_cast<size_t>(lfoIndex)];
    auto pts = lfo.getPoints();

    // Double-click existing interior anchor -> remove it!
    for (size_t i = 1; i + 1 < pts.size(); ++i) {
        if (e.position.getDistanceFrom(ptToScreen(pts[i].x, pts[i].y)) < 10.0f) {
            pts.erase(pts.begin() + static_cast<ptrdiff_t>(i));
            lfo.setPoints(pts);
            repaint();
            return;
        }
    }

    // Double-click tension dot -> reset tension to 0!
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const float mx = 0.5f * (pts[i].x + pts[i + 1].x);
        const float my = evaluateLFOCurve(pts, mx);
        if (e.position.getDistanceFrom(ptToScreen(mx, my)) < 10.0f) {
            pts[i].tension = 0.0f;
            lfo.setPoints(pts);
            repaint();
            return;
        }
    }

    // Double-click empty space -> add new anchor point!
    auto np = screenToPt(e.position);
    const int gridX = lfo.getGridDivisions();
    if (gridX > 0 && !e.mods.isShiftDown() && !e.mods.isAltDown()) {
        np.x = std::round(np.x * static_cast<float>(gridX)) / static_cast<float>(gridX);
        np.y = std::round(np.y * 4.0f) / 4.0f;
    }
    np.x = std::clamp(np.x, 0.01f, 0.99f);
    pts.push_back({ np.x, np.y, 0.0f });
    lfo.setPoints(pts);
    repaint();
}

// ==================== LFOTabHeader ====================

LFOTabHeader::LFOTabHeader(UltraCombAudioProcessor& proc, int lfoIdx)
    : processor(proc), index(lfoIdx) {
    refreshModBadges();
}

void LFOTabHeader::refreshModBadges() {
    for (auto& b : badges) removeChildComponent(b.get());
    badges.clear();

    const auto src = static_cast<ModSource>(static_cast<int>(ModSource::LFO1) + index);
    for (const auto& r : processor.getModMatrix().getRoutesForSource(src)) {
        auto badge = std::make_unique<ModBadgeMiniKnob>(processor.getModMatrix(), src, r.dest);
        addAndMakeVisible(*badge);
        badges.push_back(std::move(badge));
    }
    resized();
    repaint();
}

void LFOTabHeader::resized() {
    int bx = 8;
    const int by = 24;
    for (auto& b : badges) {
        b->setBounds(bx, by, 16, 16);
        bx += 18;
    }
}

void LFOTabHeader::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(selected ? Colors::cardBgLight : Colors::cardBg);
    g.fillRect(b);

    // Subtle right divider between tabs
    if (index < 3) {
        g.setColour(Colors::border);
        g.drawVerticalLine(getWidth() - 1, 0.0f, b.getHeight());
    }
    if (!selected) {
        g.setColour(Colors::border);
        g.drawHorizontalLine(getHeight() - 1, 0.0f, b.getWidth());
    }

    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(selected ? Colors::textPrimary : Colors::textSecondary);
    g.drawText("LFO " + juce::String(index + 1), b.withHeight(22.0f), juce::Justification::centred, false);
}

void LFOTabHeader::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown()) {
        const auto src = static_cast<ModSource>(static_cast<int>(ModSource::LFO1) + index);
        if (!processor.getModMatrix().getRoutesForSource(src).empty()) {
            juce::PopupMenu menu;
            menu.addItem(1, "Clear LFO " + juce::String(index + 1) + " Modulations");
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this, src](int res) {
                if (res == 1) processor.getModMatrix().clearForSource(src);
            });
        }
        return;
    }
    dragStarted = false;
    if (onSelect) onSelect(index);
}

void LFOTabHeader::mouseDrag(const juce::MouseEvent& e) {
    if (e.mods.isRightButtonDown() || dragStarted) return;
    if (e.getDistanceFromDragStart() > 4) {
        dragStarted = true;
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this)) {
            const auto src = static_cast<ModSource>(static_cast<int>(ModSource::LFO1) + index);
            juce::Image badgeImg(juce::Image::ARGB, 28, 22, true);
            {
                juce::Graphics ig(badgeImg);
                ig.setColour(Colors::cyan);
                ig.fillRoundedRectangle(2.0f, 2.0f, 24.0f, 18.0f, 5.0f);
                ig.setColour(Colors::bgOuter);
                ig.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
                ig.drawText("L" + juce::String(index + 1), 0, 0, 28, 22, juce::Justification::centred);
            }
            container->startDragging(makeModDragDesc(src), this, juce::ScaledImage(badgeImg), true);
        }
    }
}

void LFOTabHeader::mouseUp(const juce::MouseEvent&) { dragStarted = false; }

// ==================== LFOPanel ====================

LFOPanel::LFOPanel(UltraCombAudioProcessor& proc) : processor(proc) {
    auto& apvts = proc.getAPVTS();
    auto& mod   = proc.getModMatrix();

    for (int i = 0; i < 4; ++i) {
        auto tab = std::make_unique<LFOTabHeader>(proc, i);
        tab->onSelect = [this](int idx) { selectLFO(idx); };
        addAndMakeVisible(*tab);
        tabs[static_cast<size_t>(i)] = std::move(tab);

        const auto rateDest = static_cast<ModDest>(static_cast<int>(ModDest::Lfo1Rate) + i);
        rateBoxes[static_cast<size_t>(i)] = std::make_unique<RateControlBox>(
            apvts, mod, ParamID::lfoRateMode[i], ParamID::lfoTrigMode[i],
            ParamID::lfoRateHz[i], ParamID::lfoRateSync[i], rateDest, false);
        addChildComponent(*rateBoxes[static_cast<size_t>(i)]);

        offsetSliders[static_cast<size_t>(i)] = std::make_unique<UltraSlider>(
            apvts, mod, ParamID::lfoOffset[i], ModDest::Count, "OFFSET");
        addChildComponent(*offsetSliders[static_cast<size_t>(i)]);

        smoothSliders[static_cast<size_t>(i)] = std::make_unique<UltraSlider>(
            apvts, mod, ParamID::lfoSmooth[i], ModDest::Count, "SMOOTH");
        addChildComponent(*smoothSliders[static_cast<size_t>(i)]);
    }

    curveEditor = std::make_unique<LFOCurveEditor>(proc, 0);
    addAndMakeVisible(*curveEditor);
    selectLFO(0);
}

void LFOPanel::selectLFO(int idx) {
    selectedIdx = std::clamp(idx, 0, 3);
    for (int i = 0; i < 4; ++i) {
        const bool sel = (i == selectedIdx);
        tabs[static_cast<size_t>(i)]->setSelected(sel);
        rateBoxes[static_cast<size_t>(i)]->setVisible(sel);
        offsetSliders[static_cast<size_t>(i)]->setVisible(sel);
        smoothSliders[static_cast<size_t>(i)]->setVisible(sel);
    }
    curveEditor->setLfoIndex(selectedIdx);
    repaint();
}

void LFOPanel::refreshVisuals() {
    const uint32_t ver = processor.getModMatrix().getVersion();
    if (ver != lastModVer) {
        lastModVer = ver;
        for (auto& t : tabs) t->refreshModBadges();
    }
    rateBoxes[static_cast<size_t>(selectedIdx)]->repaint();
    offsetSliders[static_cast<size_t>(selectedIdx)]->repaint();
    smoothSliders[static_cast<size_t>(selectedIdx)]->repaint();
    curveEditor->repaint();
}

void LFOPanel::resized() {
    const int tabH = 44;
    const int tabW = (getWidth() - 2) / 4;
    for (int i = 0; i < 4; ++i) {
        const int x = 1 + i * tabW;
        const int w = (i == 3) ? (getWidth() - 1 - x) : tabW;
        tabs[static_cast<size_t>(i)]->setBounds(x, 1, w, tabH);
    }

    const int bodyY = tabH + 22;
    const int bodyH = getHeight() - bodyY - 12;

    for (int i = 0; i < 4; ++i) {
        rateBoxes[static_cast<size_t>(i)]->setBounds(14, bodyY + 18, 108, bodyH - 22);
        offsetSliders[static_cast<size_t>(i)]->setBounds(136, bodyY + 20, 74, 28);
        smoothSliders[static_cast<size_t>(i)]->setBounds(136, bodyY + 58, 74, 28);
    }

    curveEditor->setBounds(226, tabH + 14, getWidth() - 240, getHeight() - tabH - 26);
}

void LFOPanel::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Colors::cardBgLight);
    g.fillRoundedRectangle(b, 10.0f);

    // Subtle 2-row dot-matrix accent strip above the left LFO rate/sliders (matching lfo-controls.png!)
    UltraLookAndFeel::drawDotGrip(g, { 16.0f, 56.0f, 192.0f, 8.0f }, 22, 2, Colors::insetBg.brighter(0.08f));

    g.setColour(Colors::border);
    g.drawRoundedRectangle(b.reduced(0.5f), 10.0f, 1.0f);
}

} // namespace ultracomb
