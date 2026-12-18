#pragma once
#include "UltraLookAndFeel.h"
#include "../PluginProcessor.h"
#include <vector>

namespace ultracomb {

class PresetsPanel : public juce::Component, public juce::ListBoxModel {
public:
    explicit PresetsPanel(UltraCombAudioProcessor& proc);

    void refreshList();
    void openSaveDialog();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;

    // ListBoxModel
    int getNumRows() override { return static_cast<int>(filteredIndices.size()); }
    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent& e) override;

private:
    void rebuildFilter();
    void startInlineEdit(bool isArtist);

    UltraCombAudioProcessor& processor;
    juce::TextEditor searchBox;
    juce::ListBox    listBox;
    std::unique_ptr<juce::TextEditor> inlineEditor;
    std::unique_ptr<juce::FileChooser> fileChooser;

    std::vector<int> filteredIndices;
    int sortColumn = 0; // 0=Name, 1=Author, 2=Location, 3=Date
    bool sortAsc = true;

    juce::Rectangle<float> topCardRect, tableCardRect;
    juce::Rectangle<float> saveBtnRect, artistRect, descRect;
    std::array<juce::Rectangle<float>, 4> colHeaderRects;
};

} // namespace ultracomb
