#include "UltraLookAndFeel.h"
#include <cmath>

namespace ultracomb {

UltraLookAndFeel::UltraLookAndFeel() {
    setColour(juce::ResizableWindow::backgroundColourId, Colors::bgOuter);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF16181D));
    setColour(juce::PopupMenu::textColourId, Colors::textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xFF233236));
    setColour(juce::PopupMenu::highlightedTextColourId, Colors::cyan);
    setColour(juce::TextEditor::backgroundColourId, Colors::insetBg);
    setColour(juce::TextEditor::textColourId, Colors::textPrimary);
    setColour(juce::TextEditor::outlineColourId, Colors::border);
    setColour(juce::TextEditor::focusedOutlineColourId, Colors::cyan);
    setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xFF4F535C));
}

void UltraLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                     bool isVertical, int thumbStart, int thumbSize,
                                     bool isMouseOver, bool isMouseDown) {
    g.setColour((isMouseOver || isMouseDown) ? juce::Colour(0xFF6A707C) : juce::Colour(0xFF484C54));
    if (isVertical) {
        const float w = 5.0f;
        g.fillRoundedRectangle(static_cast<float>(x) + (static_cast<float>(width) - w) * 0.5f,
                               static_cast<float>(thumbStart) + 2.0f, w, std::max(14.0f, static_cast<float>(thumbSize) - 4.0f), w * 0.5f);
    } else {
        const float h = 5.0f;
        g.fillRoundedRectangle(static_cast<float>(thumbStart) + 2.0f,
                               static_cast<float>(y) + (static_cast<float>(height) - h) * 0.5f,
                               std::max(14.0f, static_cast<float>(thumbSize) - 4.0f), h, h * 0.5f);
    }
}

void UltraLookAndFeel::drawCornerResizer(juce::Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging) {
    g.setColour((isMouseOver || isMouseDragging) ? Colors::cyan.withAlpha(0.7f) : Colors::borderBright.withAlpha(0.55f));
    const float fw = static_cast<float>(w), fh = static_cast<float>(h);
    g.drawLine(fw - 9.0f, fh - 2.0f, fw - 2.0f, fh - 9.0f, 1.2f);
    g.drawLine(fw - 5.0f, fh - 2.0f, fw - 2.0f, fh - 5.0f, 1.2f);
}

void UltraLookAndFeel::drawChevronDown(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col) {
    const auto c = r.getCentre();
    juce::Path p;
    p.startNewSubPath(c.x - 3.6f, c.y - 1.8f);
    p.lineTo(c.x, c.y + 2.2f);
    p.lineTo(c.x + 3.6f, c.y - 1.8f);
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font UltraLookAndFeel::makeFont(float size, bool bold) const {
    auto opts = juce::FontOptions(size);
    if (bold) opts = opts.withStyle("Bold");
    return juce::Font(opts);
}

void UltraLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(juce::Colour(0xF515171C));
    g.fillRoundedRectangle(r, 7.0f);
    g.setColour(Colors::borderBright);
    g.drawRoundedRectangle(r.reduced(0.5f), 7.0f, 1.0f);
}

void UltraLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                                         bool isSeparator, bool isActive, bool isHighlighted,
                                         bool isTicked, bool /*hasSubMenu*/,
                                         const juce::String& text, const juce::String& /*shortcut*/,
                                         const juce::Drawable* /*icon*/, const juce::Colour* /*textCol*/) {
    if (isSeparator) {
        g.setColour(Colors::border);
        g.drawHorizontalLine(area.getCentreY(), static_cast<float>(area.getX() + 8), static_cast<float>(area.getRight() - 8));
        return;
    }

    auto r = area.toFloat().reduced(3.0f, 1.0f);
    if (isHighlighted && isActive) {
        g.setColour(juce::Colour(0x338BF5F5));
        g.fillRoundedRectangle(r, 4.0f);
    }

    g.setFont(makeFont(12.5f, isTicked));
    g.setColour(!isActive ? Colors::textMuted : (isHighlighted || isTicked ? Colors::cyan : Colors::textPrimary));
    g.drawText(text, area.reduced(12, 0), juce::Justification::centredLeft, true);

    if (isTicked) {
        g.setColour(Colors::cyan);
        g.fillEllipse(static_cast<float>(area.getRight() - 14), static_cast<float>(area.getCentreY() - 2.5f), 5.0f, 5.0f);
    }
}

void UltraLookAndFeel::drawUltraCombLogo(juce::Graphics& g, juce::Rectangle<float> bounds) {
    // Draw clean custom wide futuristic geometric vector strokes spelling "ULTRACOMB"
    // with layered cyan bloom + mint-to-sky horizontal gradient!
    const float h = bounds.getHeight() * 0.56f;
    const float y0 = bounds.getCentreY() - h * 0.5f;
    const float y1 = y0 + h;
    const float ym = bounds.getCentreY();
    const float sw = std::max(2.4f, h * 0.24f);
    const float cw = h * 1.24f;  // wide crisp sci-fi typography
    const float gap = h * 0.26f;
    const float totalW = 9.0f * cw + 8.0f * gap;
    const float xStart = bounds.getCentreX() - totalW * 0.5f;

    juce::Path logo;
    auto addLetter = [&](int idx, auto fn) {
        const float x = xStart + static_cast<float>(idx) * (cw + gap);
        fn(x, x + cw);
    };

    const float rad = h * 0.22f;

    // U
    addLetter(0, [&](float l, float r) {
        logo.startNewSubPath(l, y0);
        logo.lineTo(l, y1 - rad);
        logo.quadraticTo(l, y1, l + rad, y1);
        logo.lineTo(r - rad, y1);
        logo.quadraticTo(r, y1, r, y1 - rad);
        logo.lineTo(r, y0);
    });
    // L
    addLetter(1, [&](float l, float r) {
        logo.startNewSubPath(l, y0);
        logo.lineTo(l, y1 - rad * 0.5f);
        logo.quadraticTo(l, y1, l + rad * 0.5f, y1);
        logo.lineTo(r, y1);
    });
    // T
    addLetter(2, [&](float l, float r) {
        const float cx = 0.5f * (l + r);
        logo.startNewSubPath(l, y0);
        logo.lineTo(r, y0);
        logo.startNewSubPath(cx, y0);
        logo.lineTo(cx, y1);
    });
    // R
    addLetter(3, [&](float l, float r) {
        logo.startNewSubPath(l, y1);
        logo.lineTo(l, y0);
        logo.lineTo(r - rad, y0);
        logo.quadraticTo(r, y0, r, y0 + rad * 0.9f);
        logo.lineTo(r, ym - rad * 0.4f);
        logo.quadraticTo(r, ym + 1.0f, r - rad, ym + 1.0f);
        logo.lineTo(l, ym + 1.0f);
        logo.startNewSubPath(r - rad * 0.8f, ym + 1.0f);
        logo.lineTo(r, y1);
    });
    // A
    addLetter(4, [&](float l, float r) {
        const float cx = 0.5f * (l + r);
        logo.startNewSubPath(l, y1);
        logo.lineTo(cx - sw * 0.3f, y0);
        logo.lineTo(cx + sw * 0.3f, y0);
        logo.lineTo(r, y1);
        logo.startNewSubPath(l + cw * 0.18f, ym + h * 0.12f);
        logo.lineTo(r - cw * 0.18f, ym + h * 0.12f);
    });
    // C
    addLetter(5, [&](float l, float r) {
        logo.startNewSubPath(r, y0);
        logo.lineTo(l + rad, y0);
        logo.quadraticTo(l, y0, l, y0 + rad);
        logo.lineTo(l, y1 - rad);
        logo.quadraticTo(l, y1, l + rad, y1);
        logo.lineTo(r, y1);
    });
    // O
    addLetter(6, [&](float l, float r) {
        logo.addRoundedRectangle(l, y0, r - l, h, rad);
    });
    // M
    addLetter(7, [&](float l, float r) {
        const float cx = 0.5f * (l + r);
        logo.startNewSubPath(l, y1);
        logo.lineTo(l, y0);
        logo.lineTo(cx, ym + h * 0.16f);
        logo.lineTo(r, y0);
        logo.lineTo(r, y1);
    });
    // B
    addLetter(8, [&](float l, float r) {
        logo.startNewSubPath(l, y1);
        logo.lineTo(l, y0);
        logo.lineTo(r - rad, y0);
        logo.quadraticTo(r, y0, r, y0 + h * 0.25f);
        logo.quadraticTo(r, ym, r - rad, ym);
        logo.lineTo(l, ym);
        logo.startNewSubPath(r - rad, ym);
        logo.quadraticTo(r, ym, r, ym + h * 0.25f);
        logo.quadraticTo(r, y1, r - rad, y1);
        logo.lineTo(l, y1);
    });

    // Multi-pass neon cyan bloom glow
    const juce::ColourGradient grad(Colors::logoLeft, xStart, ym, Colors::logoRight, xStart + totalW, ym, false);
    for (int pass = 3; pass >= 1; --pass) {
        const float alpha = 0.08f * static_cast<float>(4 - pass);
        g.setColour(Colors::cyan.withAlpha(alpha));
        g.strokePath(logo, juce::PathStrokeType(sw + static_cast<float>(pass) * 3.8f,
                                                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setGradientFill(grad);
    g.strokePath(logo, juce::PathStrokeType(sw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void UltraLookAndFeel::drawPowerIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col) {
    const float rad = std::min(r.getWidth(), r.getHeight()) * 0.42f;
    const auto c = r.getCentre();
    juce::Path arc;
    arc.addCentredArc(c.x, c.y + 1.0f, rad, rad, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);
    g.setColour(col);
    g.strokePath(arc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine(c.x, c.y - rad * 1.05f, c.x, c.y + 0.5f, 2.2f);
}

void UltraLookAndFeel::drawGearIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col) {
    const auto c = r.getCentre();
    const float outerR = std::min(r.getWidth(), r.getHeight()) * 0.46f;
    const float innerR = outerR * 0.72f;
    const float holeR  = outerR * 0.34f;
    juce::Path p;
    constexpr int teeth = 8;
    for (int i = 0; i < teeth * 2; ++i) {
        const float ang = static_cast<float>(i) * juce::MathConstants<float>::pi / static_cast<float>(teeth);
        const float rad = (i % 2 == 0) ? outerR : innerR;
        const float px = c.x + std::cos(ang) * rad;
        const float py = c.y + std::sin(ang) * rad;
        if (i == 0) p.startNewSubPath(px, py);
        else p.lineTo(px, py);
    }
    p.closeSubPath();
    g.setColour(col);
    g.fillPath(p);
    g.setColour(Colors::cardBg);
    g.fillEllipse(c.x - holeR, c.y - holeR, holeR * 2.0f, holeR * 2.0f);
}

void UltraLookAndFeel::drawDiceIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col) {
    auto box = r.reduced(2.0f);
    g.setColour(col);
    g.drawRoundedRectangle(box, 3.0f, 1.3f);
    const float d = 2.0f;
    g.fillEllipse(box.getX() + 3.2f, box.getBottom() - 5.2f, d, d);
    g.fillEllipse(box.getCentreX() - d * 0.5f, box.getCentreY() - d * 0.5f, d, d);
    g.fillEllipse(box.getRight() - 5.2f, box.getY() + 3.2f, d, d);
}

void UltraLookAndFeel::drawLockIcon(juce::Graphics& g, juce::Rectangle<float> r, bool locked, juce::Colour col) {
    g.setColour(col);
    auto body = r.withTop(r.getCentreY() - 0.5f).reduced(2.0f, 1.0f);
    g.drawRoundedRectangle(body, 2.0f, 1.4f);
    juce::Path shackle;
    const float sw = body.getWidth() * 0.56f;
    const float cx = body.getCentreX();
    if (locked) {
        shackle.startNewSubPath(cx - sw * 0.5f, body.getY());
        shackle.lineTo(cx - sw * 0.5f, r.getY() + 3.5f);
        shackle.quadraticTo(cx - sw * 0.5f, r.getY() + 0.5f, cx, r.getY() + 0.5f);
        shackle.quadraticTo(cx + sw * 0.5f, r.getY() + 0.5f, cx + sw * 0.5f, r.getY() + 3.5f);
        shackle.lineTo(cx + sw * 0.5f, body.getY());
    } else {
        shackle.startNewSubPath(cx - sw * 0.5f, body.getY());
        shackle.lineTo(cx - sw * 0.5f, r.getY() + 3.0f);
        shackle.quadraticTo(cx - sw * 0.5f, r.getY(), cx, r.getY());
        shackle.quadraticTo(cx + sw * 0.5f, r.getY(), cx + sw * 0.5f, r.getY() + 3.0f);
    }
    g.strokePath(shackle, juce::PathStrokeType(1.4f));
}

void UltraLookAndFeel::drawEmblemIcons(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col) {
    // Clean geometric comb-wave + orbital node emblem (original minimalist vector)
    auto left = r.removeFromLeft(r.getWidth() * 0.48f).reduced(2.0f);
    auto right = r.reduced(2.0f);
    g.setColour(col);

    // Left: sharp geometric comb/waveform diamond
    juce::Path wave;
    const float lx = left.getX(), rx = left.getRight(), cy = left.getCentreY(), hh = left.getHeight() * 0.42f;
    wave.startNewSubPath(lx, cy);
    wave.lineTo(lx + left.getWidth() * 0.25f, cy - hh);
    wave.lineTo(lx + left.getWidth() * 0.50f, cy + hh);
    wave.lineTo(lx + left.getWidth() * 0.75f, cy - hh * 0.65f);
    wave.lineTo(rx, cy);
    g.strokePath(wave, juce::PathStrokeType(2.2f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));

    // Right: clean concentric spectral ring
    const auto rc = right.getCentre();
    const float rr = std::min(right.getWidth(), right.getHeight()) * 0.45f;
    g.drawEllipse(rc.x - rr, rc.y - rr, rr * 2.0f, rr * 2.0f, 1.8f);
    g.drawEllipse(rc.x - rr * 0.45f, rc.y - rr, rr * 0.9f, rr * 2.0f, 1.3f);
    g.drawHorizontalLine(static_cast<int>(rc.y), rc.x - rr, rc.x + rr);
}

void UltraLookAndFeel::drawRateModeIcon(juce::Graphics& g, juce::Rectangle<float> r, int modeIdx, juce::Colour col) {
    const auto c = r.getCentre();
    const float rad = std::min(r.getWidth(), r.getHeight()) * 0.34f;
    g.setColour(col);

    if (modeIdx == 0) {
        // Hertz: pie/clock disc (matches phaser-controls.png item 2!)
        juce::Path pie;
        pie.addPieSegment(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 0.0f, juce::MathConstants<float>::twoPi * 0.78f, 0.0f);
        g.fillPath(pie);
    } else if (modeIdx == 4) {
        // Freeze: crisp crystal/pause emblem
        g.drawLine(c.x - rad * 0.7f, c.y, c.x + rad * 0.7f, c.y, 1.6f);
        g.drawLine(c.x, c.y - rad * 0.7f, c.x, c.y + rad * 0.7f, 1.6f);
        g.drawLine(c.x - rad * 0.5f, c.y - rad * 0.5f, c.x + rad * 0.5f, c.y + rad * 0.5f, 1.3f);
        g.drawLine(c.x - rad * 0.5f, c.y + rad * 0.5f, c.x + rad * 0.5f, c.y - rad * 0.5f, 1.3f);
    } else {
        // Tempo / Dotted / Triplet: clean musical note (+ dot or '3')
        g.fillEllipse(c.x - rad * 0.65f, c.y + rad * 0.15f, rad * 0.9f, rad * 0.65f);
        g.drawLine(c.x + rad * 0.15f, c.y + rad * 0.45f, c.x + rad * 0.15f, c.y - rad * 0.85f, 1.7f);
        g.drawLine(c.x + rad * 0.15f, c.y - rad * 0.85f, c.x + rad * 0.75f, c.y - rad * 0.55f, 1.7f);
        if (modeIdx == 2) {
            g.fillEllipse(c.x + rad * 0.55f, c.y + rad * 0.30f, 3.0f, 3.0f);
        } else if (modeIdx == 3) {
            g.setFont(juce::Font(juce::FontOptions(8.5f).withStyle("Bold")));
            g.drawText("3", juce::Rectangle<float>(c.x + 1.0f, c.y - 1.0f, 10.0f, 10.0f), juce::Justification::centred);
        }
    }
}

void UltraLookAndFeel::drawTrigModeIcon(juce::Graphics& g, juce::Rectangle<float> r, int trigIdx, juce::Colour col) {
    const auto c = r.getCentre();
    const float w = std::min(14.0f, r.getWidth() * 0.58f);
    const float h = 7.2f;
    g.setColour(col);

    if (trigIdx == 0) {
        // Sync: sleek horizontal stadium loop capsule (matches phaser-controls.png & lfo-controls.png!)
        g.drawRoundedRectangle(c.x - w * 0.5f, c.y - h * 0.5f, w, h, h * 0.5f, 1.8f);
    } else if (trigIdx == 1) {
        // Retrigger: loop capsule with start bar
        g.drawRoundedRectangle(c.x - w * 0.35f, c.y - h * 0.5f, w * 0.82f, h, h * 0.5f, 1.6f);
        g.drawLine(c.x - w * 0.55f, c.y - h * 0.72f, c.x - w * 0.55f, c.y + h * 0.72f, 1.8f);
    } else {
        // Envelope: one-shot ramp icon
        juce::Path env;
        env.startNewSubPath(c.x - w * 0.55f, c.y + h * 0.55f);
        env.lineTo(c.x - w * 0.15f, c.y - h * 0.55f);
        env.lineTo(c.x + w * 0.55f, c.y + h * 0.55f);
        g.strokePath(env, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void UltraLookAndFeel::drawDotGrip(juce::Graphics& g, juce::Rectangle<float> r, int cols, int rows, juce::Colour col) {
    g.setColour(col);
    if (cols <= 1 || rows <= 1) return;
    const float dx = r.getWidth() / static_cast<float>(cols - 1);
    const float dy = r.getHeight() / static_cast<float>(rows - 1);
    for (int row = 0; row < rows; ++row) {
        for (int colIdx = 0; colIdx < cols; ++colIdx) {
            const float x = r.getX() + static_cast<float>(colIdx) * dx;
            const float y = r.getY() + static_cast<float>(row) * dy;
            g.fillEllipse(x - 1.0f, y - 1.0f, 2.0f, 2.0f);
        }
    }
}

void UltraLookAndFeel::drawEqShapeIcon(juce::Graphics& g, juce::Rectangle<float> r, int shapeType, bool isHighBand, juce::Colour col) {
    g.setColour(col);
    auto b = r.reduced(3.5f);
    juce::Path p;
    if (shapeType == 0 || shapeType == 1) {
        // Cut 12 or Cut 24 (High band = LP, Low band = HP)
        if (isHighBand) {
            p.startNewSubPath(b.getX(), b.getY() + 2.0f);
            p.lineTo(b.getCentreX(), b.getY() + 2.0f);
            p.quadraticTo(b.getRight() - 2.0f, b.getY() + 2.0f, b.getRight(), b.getBottom());
        } else {
            p.startNewSubPath(b.getX(), b.getBottom());
            p.quadraticTo(b.getX() + 2.0f, b.getY() + 2.0f, b.getCentreX(), b.getY() + 2.0f);
            p.lineTo(b.getRight(), b.getY() + 2.0f);
        }
        g.strokePath(p, juce::PathStrokeType(1.4f));
        if (shapeType == 1) {
            g.setFont(juce::Font(juce::FontOptions(8.0f).withStyle("Bold")));
            g.drawText("4", b.translated(isHighBand ? -2.0f : 2.0f, 3.0f), juce::Justification::centred);
        }
    } else if (shapeType == 2) {
        // Shelf
        if (isHighBand) {
            p.startNewSubPath(b.getX(), b.getBottom() - 2.0f);
            p.cubicTo(b.getCentreX(), b.getBottom() - 2.0f, b.getCentreX(), b.getY() + 2.0f, b.getRight(), b.getY() + 2.0f);
        } else {
            p.startNewSubPath(b.getX(), b.getY() + 2.0f);
            p.cubicTo(b.getCentreX(), b.getY() + 2.0f, b.getCentreX(), b.getBottom() - 2.0f, b.getRight(), b.getBottom() - 2.0f);
        }
        g.strokePath(p, juce::PathStrokeType(1.4f));
    } else {
        // Bell
        p.startNewSubPath(b.getX(), b.getBottom() - 2.0f);
        p.cubicTo(b.getCentreX() - 2.5f, b.getBottom() - 2.0f, b.getCentreX() - 2.0f, b.getY() + 1.0f, b.getCentreX(), b.getY() + 1.0f);
        p.cubicTo(b.getCentreX() + 2.0f, b.getY() + 1.0f, b.getCentreX() + 2.5f, b.getBottom() - 2.0f, b.getRight(), b.getBottom() - 2.0f);
        g.strokePath(p, juce::PathStrokeType(1.4f));
    }
}

} // namespace ultracomb
