#include "PluginEditor.h"

namespace ultracomb {

UltraCombAudioProcessorEditor::UltraCombAudioProcessorEditor(UltraCombAudioProcessor& proc)
    : AudioProcessorEditor(&proc),
      processor(proc),
      headerPanel(proc),
      visualizerPanel(proc),
      mainControlsPanel(proc),
      lfoPanel(proc),
      fxRackPanel(proc),
      presetsPanel(proc),
      settingsOverlay(proc) {
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(rootCanvas);

    rootCanvas.addAndMakeVisible(headerPanel);
    rootCanvas.addAndMakeVisible(visualizerPanel);
    rootCanvas.addAndMakeVisible(mainControlsPanel);
    rootCanvas.addAndMakeVisible(lfoPanel);
    rootCanvas.addChildComponent(fxRackPanel);
    rootCanvas.addChildComponent(presetsPanel);
    rootCanvas.addChildComponent(settingsOverlay);
    rootCanvas.addChildComponent(aboutOverlay);

    headerPanel.onViewChanged = [this](ActiveView v) { setActiveView(v); };
    headerPanel.onToggleSettings = [this]() { setSettingsOpen(!settingsOverlay.isVisible()); };
    headerPanel.onOpenAbout = [this]() { setAboutOpen(true); };
    headerPanel.onRequestSavePreset = [this]() { presetsPanel.openSaveDialog(); };
    aboutOverlay.onClose = [this]() { setAboutOpen(false); };

    processor.getPresetManager().onPresetChanged = [this]() {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<UltraCombAudioProcessorEditor>(this)]() {
            if (!safe) return;
            safe->headerPanel.refreshFromState();
            safe->mainControlsPanel.refreshVisuals();
            safe->lfoPanel.refreshVisuals();
            safe->fxRackPanel.layoutSlots();
            safe->fxRackPanel.refreshVisuals();
            safe->presetsPanel.repaint();
        });
    };

    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(kBaseW) / static_cast<double>(kBaseH));
    setResizeLimits(480, 542, 1280, 1444);
    setSize(kBaseW, kBaseH);

    setActiveView(ActiveView::Main);
    startTimerHz(60);
}

UltraCombAudioProcessorEditor::~UltraCombAudioProcessorEditor() {
    stopTimer();
    processor.getPresetManager().onPresetChanged = nullptr;
    setLookAndFeel(nullptr);
}

void UltraCombAudioProcessorEditor::setActiveView(ActiveView view) {
    currentView = view;
    headerPanel.setActiveView(view);

    const bool isMain    = (view == ActiveView::Main);
    const bool isFX      = (view == ActiveView::FX);
    const bool isPresets = (view == ActiveView::Presets);

    visualizerPanel.setVisible(isMain);
    mainControlsPanel.setVisible(isMain);
    fxRackPanel.setVisible(isFX);
    lfoPanel.setVisible(isMain || isFX);
    presetsPanel.setVisible(isPresets);

    if (isFX) {
        fxRackPanel.layoutSlots();
        fxRackPanel.refreshVisuals();
    }
    if (isPresets) {
        presetsPanel.refreshList();
    }
    repaint();
}

void UltraCombAudioProcessorEditor::setMainSubTab(MainControlsPanel::SubTab tab) {
    mainControlsPanel.setSubTab(tab);
}

void UltraCombAudioProcessorEditor::setSettingsOpen(bool open) {
    settingsOverlay.setVisible(open);
    headerPanel.setSettingsOpen(open);
    if (open) {
        settingsOverlay.refreshVisuals();
        settingsOverlay.toFront(false);
    }
    repaint();
}

void UltraCombAudioProcessorEditor::setAboutOpen(bool open) {
    aboutOverlay.setVisible(open);
    if (open) aboutOverlay.toFront(false);
    repaint();
}

void UltraCombAudioProcessorEditor::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    // Deep obsidian background with ultra-subtle diagonal slate-indigo glow (matching main.png!)
    juce::ColourGradient bg(Colors::bgVignette, b.getWidth() * 0.28f, b.getHeight() * 0.12f,
                            Colors::bgOuter, b.getWidth() * 0.85f, b.getHeight() * 0.92f, true);
    g.setGradientFill(bg);
    g.fillRect(b);
}

void UltraCombAudioProcessorEditor::resized() {
    const float scale = static_cast<float>(getWidth()) / static_cast<float>(kBaseW);
    rootCanvas.setBounds(0, 0, kBaseW, kBaseH);
    rootCanvas.setTransform(juce::AffineTransform::scale(scale));

    const int padX = 16;
    const int contentW = kBaseW - padX * 2; // 608

    // Exact proportions matching main.png (1280 x 1444 -> 640 x 722):
    headerPanel.setBounds      (padX, 14,  contentW, 148);
    visualizerPanel.setBounds  (padX, 174, contentW, 152);
    mainControlsPanel.setBounds(padX, 334, contentW, 158);
    fxRackPanel.setBounds      (padX, 174, contentW, 318);
    lfoPanel.setBounds         (padX, 504, contentW, 204);
    presetsPanel.setBounds     (padX, 174, contentW, 534);

    // Floating Settings popover top-left under Gear button (matching settings.png!)
    settingsOverlay.setBounds  (padX, 56, 224, 290);
    aboutOverlay.setBounds     (0, 0, kBaseW, kBaseH);
}

bool UltraCombAudioProcessorEditor::keyPressed(const juce::KeyPress& key) {
    if (key.getModifiers().isCommandDown() && key.getKeyCode() == 'Z') {
        if (key.getModifiers().isShiftDown())
            processor.getPresetManager().redo();
        else
            processor.getPresetManager().undo();
        return true;
    }
    if (key == juce::KeyPress::escapeKey) {
        if (aboutOverlay.isVisible()) { setAboutOpen(false); return true; }
        if (settingsOverlay.isVisible()) { setSettingsOpen(false); return true; }
        if (currentView == ActiveView::Presets) { setActiveView(ActiveView::Main); return true; }
    }
    return false;
}

void UltraCombAudioProcessorEditor::timerCallback() {
    headerPanel.refreshFromState();
    if (currentView == ActiveView::Main) {
        visualizerPanel.tickVisualizer();
        mainControlsPanel.refreshVisuals();
        lfoPanel.refreshVisuals();
    } else if (currentView == ActiveView::FX) {
        fxRackPanel.refreshVisuals();
        lfoPanel.refreshVisuals();
    }
    if (settingsOverlay.isVisible()) {
        settingsOverlay.refreshVisuals();
    }
}

} // namespace ultracomb
