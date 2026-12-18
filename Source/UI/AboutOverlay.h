#pragma once
#include "UltraLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ultracomb {

class AboutOverlay : public juce::Component {
public:
    std::function<void()> onClose;

    void paint(juce::Graphics& g) override {
        auto full = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xBB090A0D));
        g.fillRect(full);

        auto card = juce::Rectangle<float>(340.0f, 210.0f).withCentre(full.getCentre());
        g.setColour(Colors::cardBg);
        g.fillRoundedRectangle(card, 12.0f);
        g.setColour(Colors::cyan.withAlpha(0.55f));
        g.drawRoundedRectangle(card, 12.0f, 1.2f);

        UltraLookAndFeel::drawUltraCombLogo(g, card.withHeight(46.0f).translated(0.0f, 14.0f));

        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.setColour(Colors::cyan);
        g.drawText("v1.0.0  •  Zero-Latency Spectral Comb & Barberpole Phaser",
                   card.withTrimmedTop(66.0f).withHeight(20.0f), juce::Justification::centred, false);

        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.setColour(Colors::textSecondary);
        g.drawFittedText("8+8 Elliptic IIR Hilbert (81.7 dB SSB rejection)\n"
                         "32-Stage Cytomic TPT SVF Disperser • 4x Stack • Feedback\n"
                         "Reorderable FX Rack (Filter / Distort / 3x OTT / 2-Band EQ)\n"
                         "4 Sample-Accurate Breakpoint LFOs • Audio & MIDI Trigger\n\n"
                         "Clean-room Open-Source C++/JUCE Implementation (MIT)",
                         card.withTrimmedTop(92.0f).reduced(18.0f, 0.0f).toNearestInt(),
                         juce::Justification::centredTop, 6);

        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.setColour(Colors::textMuted);
        g.drawText("Click anywhere to close", card.removeFromBottom(24.0f), juce::Justification::centred, false);
    }

    void mouseDown(const juce::MouseEvent&) override {
        if (onClose) onClose();
    }
};

} // namespace ultracomb
