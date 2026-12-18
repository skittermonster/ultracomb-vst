#include "VisualizerPanel.h"
#include "../DSP/FastSVF.h"
#include <cmath>
#include <algorithm>

namespace ultracomb {

VisualizerPanel::VisualizerPanel(UltraCombAudioProcessor& proc)
    : processor(proc),
      waterfallImg(juce::Image::ARGB, kSpecW, kSpecH, true) {
    auto& apvts = proc.getAPVTS();
    auto& mod   = proc.getModMatrix();

    stretchReadout = std::make_unique<UltraReadout>(
        apvts, mod, ParamID::stretch, ModDest::Stretch, "STRETCH",
        [](float v) {
            if (v >= 999.5f) return juce::String(v / 1000.0f, 2) + " kHz";
            return juce::String(v, 1) + " Hz";
        });

    stackReadout = std::make_unique<UltraReadout>(
        apvts, mod, ParamID::stack, ModDest::Count, "STACK",
        [](float v) { return "x" + juce::String(static_cast<int>(std::lround(v))); }, true);

    wetGainReadout = std::make_unique<UltraReadout>(
        apvts, mod, ParamID::wetGain, ModDest::WetGain, "WET GAIN",
        [](float v) { return juce::String(v, 1) + " dB"; });

    mixReadout = std::make_unique<UltraReadout>(
        apvts, mod, ParamID::mix, ModDest::Mix, "MIX",
        [](float v) { return juce::String(v * 100.0f, 1) + "%"; });

    addAndMakeVisible(*stretchReadout);
    addAndMakeVisible(*stackReadout);
    addAndMakeVisible(*wetGainReadout);
    addAndMakeVisible(*mixReadout);

    seedDemoPattern();
}

float VisualizerPanel::freqToX(float hz) const noexcept {
    const float clamped = std::clamp(hz, 20.0f, 20000.0f);
    const float norm = std::log10(clamped / 20.0f) / 3.0f; // log10(20000/20) = 3.0
    return specBounds.getX() + norm * specBounds.getWidth();
}

float VisualizerPanel::xToFreq(float x) const noexcept {
    const float norm = std::clamp((x - specBounds.getX()) / std::max(1.0f, specBounds.getWidth()), 0.0f, 1.0f);
    return 20.0f * std::pow(1000.0f, norm);
}

juce::Colour VisualizerPanel::mapEnergyToColor(float e, bool bypassed) const noexcept {
    e = std::clamp(e, 0.0f, 1.0f);
    if (bypassed) {
        // Desaturated slate-steel glow for bypassed side-bands (matching visualizer.png left side!)
        const uint8_t r = static_cast<uint8_t>(std::clamp(12.0f + e * 95.0f, 0.0f, 255.0f));
        const uint8_t g = static_cast<uint8_t>(std::clamp(16.0f + e * 115.0f, 0.0f, 255.0f));
        const uint8_t b = static_cast<uint8_t>(std::clamp(28.0f + e * 145.0f, 0.0f, 255.0f));
        return juce::Colour::fromRGB(r, g, b);
    }

    // Electric deep-navy -> cobalt -> vibrant sky-blue -> glowing cyan -> ice-white (matching visualizer.png!)
    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (e < 0.25f) {
        const float t = e / 0.25f;
        r = 5.0f  + t * 14.0f;
        g = 8.0f  + t * 32.0f;
        b = 18.0f + t * 95.0f;
    } else if (e < 0.58f) {
        const float t = (e - 0.25f) / 0.33f;
        r = 19.0f  + t * 38.0f;
        g = 40.0f  + t * 105.0f;
        b = 113.0f + t * 125.0f;
    } else if (e < 0.85f) {
        const float t = (e - 0.58f) / 0.27f;
        r = 57.0f  + t * 85.0f;
        g = 145.0f + t * 88.0f;
        b = 238.0f + t * 17.0f;
    } else {
        const float t = (e - 0.85f) / 0.15f;
        r = 142.0f + t * 105.0f;
        g = 233.0f + t * 22.0f;
        b = 255.0f;
    }
    return juce::Colour::fromRGB(
        static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f)));
}

void VisualizerPanel::pushSpectrogramRow(const std::array<float, SpectrogramAnalyzer::kFFTSize / 2>* fftDb, float rms) {
    // Scroll waterfall image UP by 1 pixel row (newest crisp rows at bottom/top -> scrolling upward looks super fluid!)
    waterfallImg.moveImageSection(0, 0, 0, 1, kSpecW, kSpecH - 1);

    auto& apvts = processor.getAPVTS();
    const double sr = processor.getCurrentSampleRate();

    const bool  lowOn   = apvts.getRawParameterValue(ParamID::lowBypassOn)->load() > 0.5f;
    const float lowCut  = apvts.getRawParameterValue(ParamID::lowBypassFreq)->load();
    const bool  highOn  = apvts.getRawParameterValue(ParamID::highBypassOn)->load() > 0.5f;
    const float highCut = apvts.getRawParameterValue(ParamID::highBypassFreq)->load();

    // Analytical filter parameters (used during silence or blended softly so the comb ridges are always legible!)
    auto& mod = processor.getModMatrix();
    auto getModVal = [&](ModDest d, const char* id) {
        auto* p = apvts.getParameter(id);
        if (!p) return 0.0f;
        const bool hm = !mod.getRoutesForDest(d).empty();
        return p->convertFrom0to1(hm ? mod.getLiveModValue(d) : p->getValue());
    };

    const int   stack      = static_cast<int>(std::lround(apvts.getRawParameterValue(ParamID::stack)->load()));
    const float delayMs    = getModVal(ModDest::PhaserDelay, ParamID::phaserDelay);
    const float widthFreq  = getModVal(ModDest::WidthFreq, ParamID::widthFreq);
    const float widthPinch = getModVal(ModDest::WidthPinch, ParamID::widthPinch);
    const float widthAmt   = getModVal(ModDest::WidthAmount, ParamID::widthAmount);
    const float stretchHz  = getModVal(ModDest::Stretch, ParamID::stretch);
    const float mix        = getModVal(ModDest::Mix, ParamID::mix);
    const float Q          = 0.25f * std::pow(40.0f, std::clamp(widthPinch, 0.0f, 1.0f));
    const double totalPhase = (rms > 1e-4f) ? processor.getCombEngine().getCurrentPhaserPhaseRad() : previewPhaseRad;

    const bool hasLiveAudio = (fftDb != nullptr && rms > 0.0008f);

    juce::Image::BitmapData bmp(waterfallImg, juce::Image::BitmapData::writeOnly);
    const int y = kSpecH - 1;

    for (int x = 0; x < kSpecW; ++x) {
        const float normX = static_cast<float>(x) / static_cast<float>(kSpecW - 1);
        const float freq  = 20.0f * std::pow(1000.0f, normX);
        const bool isBypassed = (lowOn && freq < lowCut) || (highOn && freq > highCut);

        float energy = 0.0f;
        if (hasLiveAudio) {
            const float binF = freq * static_cast<float>(SpectrogramAnalyzer::kFFTSize) / static_cast<float>(sr);
            const int b0 = std::clamp(static_cast<int>(binF), 1, SpectrogramAnalyzer::kFFTSize / 2 - 2);
            const float frac = binF - static_cast<float>(b0);
            const float db = (*fftDb)[static_cast<size_t>(b0)] * (1.0f - frac)
                           + (*fftDb)[static_cast<size_t>(b0 + 1)] * frac;
            energy = std::clamp((db + 64.0f) / 56.0f, 0.0f, 1.0f);
            // Boost contrast cleanly so comb ridges pop like visualizer.png
            energy = std::pow(energy, 0.85f);
        } else {
            // Subtle analytical transfer-function shimmer preview when silent!
            if (isBypassed || stack <= 0) {
                // Faint steady harmonic texture in bypassed region
                const float harm = 0.28f + 0.22f * std::pow(std::abs(std::sin(freq * 0.045f)), 4.0f);
                energy = harm * 0.65f;
            } else {
                const double fShifted = std::min(sr * 0.48, static_cast<double>(freq) + static_cast<double>(stretchHz));
                const double apPh = FastSVF::allpassPhaseRad(fShifted, widthFreq, Q, sr);
                const double dPh = static_cast<double>(widthAmt) * apPh
                                 - 6.283185307179586 * fShifted * (static_cast<double>(delayMs) * 0.001)
                                 + totalPhase;
                const double stageMag = std::abs(std::cos(0.5 * dPh));
                double totalMag = std::pow(stageMag, static_cast<double>(stack));
                totalMag = (1.0 - mix) + mix * totalMag;
                // Add subtle synthetic saw-harmonic grain for iconic Ultracomb spectrogram richness
                const float grain = 0.72f + 0.28f * std::pow(std::abs(std::sin(freq * 0.038f)), 2.0f);
                energy = static_cast<float>(totalMag) * grain * 0.92f;
            }
        }

        const auto col = mapEnergyToColor(energy, isBypassed);
        bmp.setPixelColour(x, y, col);
    }
}

void VisualizerPanel::seedDemoPattern() {
    auto& apvts = processor.getAPVTS();
    const float rateHz = apvts.getRawParameterValue(ParamID::phaserRateHz)->load();
    const double dt = 1.0 / 60.0;
    previewPhaseRad = 0.0;
    for (int row = 0; row < kSpecH; ++row) {
        previewPhaseRad += 6.283185307179586 * static_cast<double>(rateHz) * dt;
        pushSpectrogramRow(nullptr, 0.0f);
    }
}

void VisualizerPanel::tickVisualizer() {
    float rms = 0.0f;
    bool gotRow = false;
    int maxSteps = 3;
    while (maxSteps-- > 0 && processor.getSpectrogram().computeNextRow(fftMags, rms)) {
        pushSpectrogramRow(&fftMags, rms);
        gotRow = true;
    }

    if (!gotRow) {
        // Advance analytical preview smoothly at 60 Hz when idle
        auto& apvts = processor.getAPVTS();
        const auto mode = static_cast<RateMode>(static_cast<int>(apvts.getRawParameterValue(ParamID::phaserRateMode)->load()));
        double rate = 0.0;
        if (mode == RateMode::Hertz) {
            rate = apvts.getRawParameterValue(ParamID::phaserRateHz)->load();
        } else if (mode != RateMode::Freeze) {
            const int idx = static_cast<int>(std::lround(apvts.getRawParameterValue(ParamID::phaserRateSync)->load()));
            rate = 2.0 * phaserSyncIndexToCyclesPerBeat(idx, mode);
        }
        previewPhaseRad += 6.283185307179586 * rate * (1.0 / 60.0);
        pushSpectrogramRow(nullptr, 0.0f);
    }

    repaint();
}

void VisualizerPanel::resized() {
    auto b = getLocalBounds();
    auto bottomBar = b.removeFromBottom(44);
    specBounds = b.toFloat().reduced(1.0f, 1.0f);

    const int colW = bottomBar.getWidth() / 4;
    stretchReadout->setBounds(bottomBar.removeFromLeft(colW));
    stackReadout->setBounds(bottomBar.removeFromLeft(colW));
    wetGainReadout->setBounds(bottomBar.removeFromLeft(colW));
    mixReadout->setBounds(bottomBar);
}

void VisualizerPanel::paint(juce::Graphics& g) {
    auto full = getLocalBounds().toFloat();

    // Card background
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(full, 10.0f);

    // Clip spectrogram to rounded card
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clipPath;
        clipPath.addRoundedRectangle(full.reduced(1.0f), 9.5f);
        g.reduceClipRegion(clipPath);

        g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
        g.drawImage(waterfallImg, specBounds, juce::RectanglePlacement::stretchToFit);

        // Smooth bottom fade vignette blending spectrogram into the dark readout strip (matching visualizer.png!)
        juce::ColourGradient fade(juce::Colours::transparentBlack, 0.0f, specBounds.getBottom() - 28.0f,
                                  Colors::cardBg, 0.0f, specBounds.getBottom() + 2.0f, false);
        g.setGradientFill(fade);
        g.fillRect(specBounds.withTop(specBounds.getBottom() - 28.0f));

        auto& apvts = processor.getAPVTS();
        const bool  lowOn    = apvts.getRawParameterValue(ParamID::lowBypassOn)->load() > 0.5f;
        const bool  lowFx    = apvts.getRawParameterValue(ParamID::lowBypassFx)->load() > 0.5f;
        const float lowFreq  = apvts.getRawParameterValue(ParamID::lowBypassFreq)->load();
        const bool  highOn   = apvts.getRawParameterValue(ParamID::highBypassOn)->load() > 0.5f;
        const bool  highFx   = apvts.getRawParameterValue(ParamID::highBypassFx)->load() > 0.5f;
        const float highFreq = apvts.getRawParameterValue(ParamID::highBypassFreq)->load();

        const float xLow  = freqToX(lowFreq);
        const float xHigh = freqToX(highFreq);

        // Low bypass region dim veil + crisp vertical divider line
        if (lowOn) {
            g.setColour(juce::Colour(0x4506080E));
            g.fillRect(specBounds.getX(), specBounds.getY(), xLow - specBounds.getX(), specBounds.getHeight());
            g.setColour(juce::Colour(0xCC000000));
            g.fillRect(xLow - 2.0f, specBounds.getY(), 4.0f, specBounds.getHeight());
            g.setColour(Colors::textPrimary.withAlpha(0.92f));
            g.fillRect(xLow - 0.7f, specBounds.getY(), 1.4f, specBounds.getHeight());
        }

        // High bypass region dim veil + vertical divider line
        if (highOn) {
            g.setColour(juce::Colour(0x4506080E));
            g.fillRect(xHigh, specBounds.getY(), specBounds.getRight() - xHigh, specBounds.getHeight());
            g.setColour(juce::Colour(0xCC000000));
            g.fillRect(xHigh - 2.0f, specBounds.getY(), 4.0f, specBounds.getHeight());
            g.setColour(Colors::textPrimary.withAlpha(0.92f));
            g.fillRect(xHigh - 0.7f, specBounds.getY(), 1.4f, specBounds.getHeight());
        }

        // Side-band bypass toggle buttons ("->]" on left, "[<-" on right)
        lowToggleBtn  = { specBounds.getX() + 7.0f,  specBounds.getCentreY() - 10.0f, 22.0f, 20.0f };
        highToggleBtn = { specBounds.getRight() - 29.0f, specBounds.getCentreY() - 10.0f, 22.0f, 20.0f };

        auto drawBypassBtn = [&](juce::Rectangle<float> r, bool on, bool bypassFx, bool isLeft) {
            g.setColour(juce::Colour(on ? 0xCC1B1E26 : 0x88121318));
            g.fillRoundedRectangle(r, 4.0f);
            if (bypassFx && on) {
                g.setColour(Colors::cyan.withAlpha(0.6f));
                g.drawRoundedRectangle(r, 4.0f, 1.0f);
            }
            const auto col = on ? Colors::cyan : Colors::textMuted;
            g.setColour(col);
            const float cy = r.getCentreY();
            if (isLeft) {
                // ->] icon matching visualizer.png item 1
                g.drawLine(r.getX() + 4.5f, cy, r.getX() + 12.0f, cy, 1.5f);
                g.drawLine(r.getX() + 9.0f, cy - 3.0f, r.getX() + 12.0f, cy, 1.5f);
                g.drawLine(r.getX() + 9.0f, cy + 3.0f, r.getX() + 12.0f, cy, 1.5f);
                g.drawLine(r.getRight() - 5.5f, r.getY() + 4.0f, r.getRight() - 5.5f, r.getBottom() - 4.0f, 1.5f);
                g.drawLine(r.getRight() - 8.0f, r.getY() + 4.0f, r.getRight() - 5.5f, r.getY() + 4.0f, 1.5f);
                g.drawLine(r.getRight() - 8.0f, r.getBottom() - 4.0f, r.getRight() - 5.5f, r.getBottom() - 4.0f, 1.5f);
            } else {
                // [<- icon
                g.drawLine(r.getRight() - 4.5f, cy, r.getRight() - 12.0f, cy, 1.5f);
                g.drawLine(r.getRight() - 9.0f, cy - 3.0f, r.getRight() - 12.0f, cy, 1.5f);
                g.drawLine(r.getRight() - 9.0f, cy + 3.0f, r.getRight() - 12.0f, cy, 1.5f);
                g.drawLine(r.getX() + 5.5f, r.getY() + 4.0f, r.getX() + 5.5f, r.getBottom() - 4.0f, 1.5f);
                g.drawLine(r.getX() + 5.5f, r.getY() + 4.0f, r.getX() + 8.0f, r.getY() + 4.0f, 1.5f);
                g.drawLine(r.getX() + 5.5f, r.getBottom() - 4.0f, r.getX() + 8.0f, r.getBottom() - 4.0f, 1.5f);
            }
        };

        drawBypassBtn(lowToggleBtn,  lowOn,  lowFx,  true);
        drawBypassBtn(highToggleBtn, highOn, highFx, false);
    }

    // Crisp outer card border
    g.setColour(Colors::border);
    g.drawRoundedRectangle(full.reduced(0.5f), 10.0f, 1.0f);
}

void VisualizerPanel::mouseMove(const juce::MouseEvent& e) {
    auto& apvts = processor.getAPVTS();
    const bool  lowOn    = apvts.getRawParameterValue(ParamID::lowBypassOn)->load() > 0.5f;
    const float lowFreq  = apvts.getRawParameterValue(ParamID::lowBypassFreq)->load();
    const bool  highOn   = apvts.getRawParameterValue(ParamID::highBypassOn)->load() > 0.5f;
    const float highFreq = apvts.getRawParameterValue(ParamID::highBypassFreq)->load();

    if (specBounds.contains(e.position)) {
        if ((lowOn && std::abs(e.position.x - freqToX(lowFreq)) < 8.0f)
         || (highOn && std::abs(e.position.x - freqToX(highFreq)) < 8.0f)) {
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
            return;
        }
    }
    setMouseCursor(juce::MouseCursor::NormalCursor);
}

void VisualizerPanel::mouseDown(const juce::MouseEvent& e) {
    auto& apvts = processor.getAPVTS();
    if (lowToggleBtn.contains(e.position)) {
        if (e.mods.isRightButtonDown()) {
            const bool cur = apvts.getRawParameterValue(ParamID::lowBypassFx)->load() > 0.5f;
            juce::PopupMenu menu;
            menu.addItem(1, "Bypass Effects on Low Band", true, cur);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [&apvts, cur](int res) {
                if (res == 1) {
                    if (auto* p = apvts.getParameter(ParamID::lowBypassFx))
                        p->setValueNotifyingHost(cur ? 0.0f : 1.0f);
                }
            });
        } else if (auto* p = apvts.getParameter(ParamID::lowBypassOn)) {
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        }
        return;
    }

    if (highToggleBtn.contains(e.position)) {
        if (e.mods.isRightButtonDown()) {
            const bool cur = apvts.getRawParameterValue(ParamID::highBypassFx)->load() > 0.5f;
            juce::PopupMenu menu;
            menu.addItem(1, "Bypass Effects on High Band", true, cur);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [&apvts, cur](int res) {
                if (res == 1) {
                    if (auto* p = apvts.getParameter(ParamID::highBypassFx))
                        p->setValueNotifyingHost(cur ? 0.0f : 1.0f);
                }
            });
        } else if (auto* p = apvts.getParameter(ParamID::highBypassOn)) {
            const bool turningOn = p->getValue() <= 0.5f;
            p->setValueNotifyingHost(turningOn ? 1.0f : 0.0f);
            // If user turns on High Bypass while at 20 kHz, nudge it to 8 kHz so they immediately see the handle!
            if (turningOn) {
                if (auto* hf = apvts.getParameter(ParamID::highBypassFreq)) {
                    if (hf->convertFrom0to1(hf->getValue()) > 18500.0f)
                        hf->setValueNotifyingHost(hf->convertTo0to1(8000.0f));
                }
            }
        }
        return;
    }

    if (specBounds.contains(e.position)) {
        const bool  lowOn    = apvts.getRawParameterValue(ParamID::lowBypassOn)->load() > 0.5f;
        const float lowFreq  = apvts.getRawParameterValue(ParamID::lowBypassFreq)->load();
        const bool  highOn   = apvts.getRawParameterValue(ParamID::highBypassOn)->load() > 0.5f;
        const float highFreq = apvts.getRawParameterValue(ParamID::highBypassFreq)->load();

        const float dLow  = lowOn  ? std::abs(e.position.x - freqToX(lowFreq))  : 1e9f;
        const float dHigh = highOn ? std::abs(e.position.x - freqToX(highFreq)) : 1e9f;

        if (dLow < 16.0f && dLow <= dHigh) {
            activeDrag = DragHandle::LowCut;
            if (auto* p = apvts.getParameter(ParamID::lowBypassFreq)) p->beginChangeGesture();
        } else if (dHigh < 16.0f) {
            activeDrag = DragHandle::HighCut;
            if (auto* p = apvts.getParameter(ParamID::highBypassFreq)) p->beginChangeGesture();
        }
    }
}

void VisualizerPanel::mouseDrag(const juce::MouseEvent& e) {
    if (activeDrag == DragHandle::None) return;
    auto& apvts = processor.getAPVTS();
    const float f = xToFreq(e.position.x);

    if (activeDrag == DragHandle::LowCut) {
        const float hiF = apvts.getRawParameterValue(ParamID::highBypassOn)->load() > 0.5f
                        ? apvts.getRawParameterValue(ParamID::highBypassFreq)->load() * 0.92f : 19500.0f;
        if (auto* p = apvts.getParameter(ParamID::lowBypassFreq))
            p->setValueNotifyingHost(p->convertTo0to1(std::clamp(f, 20.0f, std::max(25.0f, hiF))));
    } else if (activeDrag == DragHandle::HighCut) {
        const float loF = apvts.getRawParameterValue(ParamID::lowBypassOn)->load() > 0.5f
                        ? apvts.getRawParameterValue(ParamID::lowBypassFreq)->load() * 1.08f : 25.0f;
        if (auto* p = apvts.getParameter(ParamID::highBypassFreq))
            p->setValueNotifyingHost(p->convertTo0to1(std::clamp(f, std::min(19000.0f, loF), 20000.0f)));
    }
}

void VisualizerPanel::mouseUp(const juce::MouseEvent&) {
    auto& apvts = processor.getAPVTS();
    if (activeDrag == DragHandle::LowCut) {
        if (auto* p = apvts.getParameter(ParamID::lowBypassFreq)) p->endChangeGesture();
    } else if (activeDrag == DragHandle::HighCut) {
        if (auto* p = apvts.getParameter(ParamID::highBypassFreq)) p->endChangeGesture();
    }
    activeDrag = DragHandle::None;
}

} // namespace ultracomb
