#include "SettingsOverlay.h"

namespace ultracomb {

SettingsOverlay::SettingsOverlay(UltraCombAudioProcessor& proc) : processor(proc) {
    auto& a = proc.getAPVTS();
    auto& m = proc.getModMatrix();

    gainReadout = std::make_unique<UltraReadout>(
        a, m, ParamID::trigAudioGain, ModDest::Count, "GAIN",
        [](float v) { return juce::String(v, 1) + " dB"; }, false, true);
    attackReadout = std::make_unique<UltraReadout>(
        a, m, ParamID::trigAudioAttack, ModDest::Count, "ATTACK",
        [](float v) { return juce::String(v, 1) + " ms"; }, false, true);
    releaseReadout = std::make_unique<UltraReadout>(
        a, m, ParamID::trigAudioRelease, ModDest::Count, "RELEASE",
        [](float v) { return juce::String(v, 1) + " ms"; }, false, true);

    addAndMakeVisible(*gainReadout);
    addAndMakeVisible(*attackReadout);
    addAndMakeVisible(*releaseReadout);
}

void SettingsOverlay::refreshVisuals() {
    processor.getTriggerEngine().copyHistory(envHist);
    const bool isAudio = processor.getAPVTS().getRawParameterValue(ParamID::trigSource)->load() < 0.5f;
    gainReadout->setVisible(isAudio);
    attackReadout->setVisible(isAudio);
    releaseReadout->setVisible(isAudio);
    repaint();
}

void SettingsOverlay::resized() {
    const float w = static_cast<float>(getWidth());
    lockRect     = { 14.0f, 36.0f, 18.0f, 20.0f };
    audioTabRect = { 14.0f, 66.0f, (w - 28.0f) * 0.5f, 26.0f };
    midiTabRect  = { audioTabRect.getRight(), 66.0f, (w - 28.0f) * 0.5f, 26.0f };

    const int colW = (getWidth() - 28) / 3;
    gainReadout->setBounds(14, 108, colW, 34);
    attackReadout->setBounds(14 + colW, 108, colW, 34);
    releaseReadout->setBounds(14 + colW * 2, 108, colW, 34);

    envGraphRect = { 16.0f, 148.0f, w - 32.0f, static_cast<float>(getHeight()) - 164.0f };
}

void SettingsOverlay::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();

    // Crisp opaque obsidian floating popover card with subtle outer shadow
    g.setColour(juce::Colour(0xFF141519));
    g.fillRoundedRectangle(b, 12.0f);
    g.setColour(Colors::borderBright);
    g.drawRoundedRectangle(b.reduced(0.5f), 12.0f, 1.2f);

    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(Colors::textSecondary);
    g.drawText("SETTINGS", 0, 10, getWidth(), 18, juce::Justification::centred, false);

    // Parameter Lock icon + TRIGGER label
    auto& apvts = processor.getAPVTS();
    const bool locked  = apvts.getRawParameterValue(ParamID::trigLock)->load() > 0.5f;
    const bool isAudio = apvts.getRawParameterValue(ParamID::trigSource)->load() < 0.5f;

    UltraLookAndFeel::drawLockIcon(g, lockRect, locked, locked ? Colors::cyan : Colors::textMuted);
    g.setFont(juce::Font(juce::FontOptions(12.5f)));
    g.setColour(Colors::textPrimary);
    g.drawText("TRIGGER", 0, 36, getWidth(), 20, juce::Justification::centred, false);

    // AUDIO | MIDI pill tabs
    auto pill = audioTabRect.getUnion(midiTabRect);
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(pill, 6.0f);
    g.setColour(Colors::cardBgLight);
    g.fillRoundedRectangle(isAudio ? audioTabRect : midiTabRect, 6.0f);
    g.setColour(Colors::borderBright);
    g.drawRoundedRectangle(pill, 6.0f, 1.0f);
    g.drawVerticalLine(static_cast<int>(audioTabRect.getRight()), pill.getY(), pill.getBottom());

    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(isAudio ? Colors::cyan : Colors::textSecondary);
    g.drawText("AUDIO", audioTabRect, juce::Justification::centred, false);
    g.setColour(!isAudio ? Colors::cyan : Colors::textSecondary);
    g.drawText("MIDI", midiTabRect, juce::Justification::centred, false);

    // Inner body box
    auto innerBox = juce::Rectangle<float>(14.0f, 102.0f, b.getWidth() - 28.0f, b.getHeight() - 116.0f);
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(innerBox, 8.0f);
    g.setColour(Colors::border);
    g.drawRoundedRectangle(innerBox.reduced(0.5f), 8.0f, 1.0f);

    if (isAudio) {
        // Real-time scrolling transient envelope waveform + red trigger spikes + draggable white threshold bar!
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(envGraphRect.toNearestInt());

        const int N = TriggerEngine::kHistorySize;
        juce::Path envPath;
        for (int i = 0; i < N; ++i) {
            const float x = envGraphRect.getX() + (static_cast<float>(i) / static_cast<float>(N - 1)) * envGraphRect.getWidth();
            const float y = envGraphRect.getBottom() - std::clamp(envHist[static_cast<size_t>(i)].env, 0.0f, 1.0f) * (envGraphRect.getHeight() - 4.0f) - 2.0f;
            if (i == 0) envPath.startNewSubPath(x, y);
            else envPath.lineTo(x, y);

            // Red vertical transient detection marker (matching settings.png item 4!)
            if (envHist[static_cast<size_t>(i)].triggered) {
                g.setColour(Colors::dangerRed);
                g.drawLine(x, envGraphRect.getBottom(), x, y, 1.6f);
            }
        }
        g.setColour(Colors::cyan);
        g.strokePath(envPath, juce::PathStrokeType(1.3f));

        // Draggable horizontal white threshold bar
        const float thresh = apvts.getRawParameterValue(ParamID::trigAudioThresh)->load();
        const float ty = envGraphRect.getBottom() - thresh * (envGraphRect.getHeight() - 4.0f) - 2.0f;
        g.setColour(Colors::textPrimary);
        g.drawLine(envGraphRect.getX(), ty, envGraphRect.getRight(), ty, 1.8f);
    } else {
        // MIDI trigger info & live note-on indicator
        const bool active = processor.getTriggerEngine().isMidiActive();
        auto led = juce::Rectangle<float>(innerBox.getCentreX() - 10.0f, innerBox.getY() + 28.0f, 20.0f, 20.0f);
        g.setColour(active ? Colors::cyan : Colors::trackDark);
        g.fillEllipse(led);
        g.setColour(Colors::borderBright);
        g.drawEllipse(led, 1.2f);

        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.setColour(Colors::textPrimary);
        g.drawText(active ? "MIDI Note Triggered!" : "Listening for MIDI Note-On",
                   innerBox.withTrimmedTop(58.0f).withHeight(20.0f), juce::Justification::centred, false);
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.setColour(Colors::textSecondary);
        g.drawFittedText("Route MIDI to UltraComb to retrigger\nRetrigger / Envelope LFOs & Phaser.",
                         innerBox.withTrimmedTop(84.0f).reduced(12.0f, 4.0f).toNearestInt(),
                         juce::Justification::centredTop, 3);
    }
}

void SettingsOverlay::mouseDown(const juce::MouseEvent& e) {
    auto& apvts = processor.getAPVTS();
    if (lockRect.expanded(4.0f).contains(e.position)) {
        if (auto* p = apvts.getParameter(ParamID::trigLock))
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        repaint();
        return;
    }
    if (audioTabRect.contains(e.position)) {
        if (auto* p = apvts.getParameter(ParamID::trigSource)) p->setValueNotifyingHost(0.0f);
        refreshVisuals();
        return;
    }
    if (midiTabRect.contains(e.position)) {
        if (auto* p = apvts.getParameter(ParamID::trigSource)) p->setValueNotifyingHost(1.0f);
        refreshVisuals();
        return;
    }
    if (envGraphRect.contains(e.position) && apvts.getRawParameterValue(ParamID::trigSource)->load() < 0.5f) {
        draggingThresh = true;
        if (auto* p = apvts.getParameter(ParamID::trigAudioThresh)) p->beginChangeGesture();
        mouseDrag(e);
    }
}

void SettingsOverlay::mouseDrag(const juce::MouseEvent& e) {
    if (!draggingThresh) return;
    const float n = std::clamp(1.0f - (e.position.y - envGraphRect.getY()) / std::max(1.0f, envGraphRect.getHeight()), 0.02f, 0.98f);
    if (auto* p = processor.getAPVTS().getParameter(ParamID::trigAudioThresh))
        p->setValueNotifyingHost(p->convertTo0to1(n));
    repaint();
}

void SettingsOverlay::mouseUp(const juce::MouseEvent&) {
    if (draggingThresh) {
        if (auto* p = processor.getAPVTS().getParameter(ParamID::trigAudioThresh)) p->endChangeGesture();
        draggingThresh = false;
    }
}

} // namespace ultracomb
