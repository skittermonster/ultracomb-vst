#include "PresetsPanel.h"
#include <algorithm>

namespace ultracomb {

PresetsPanel::PresetsPanel(UltraCombAudioProcessor& proc) : processor(proc) {
    searchBox.setTextToShowWhenEmpty("Name", Colors::textMuted);
    searchBox.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    searchBox.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    searchBox.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    searchBox.setColour(juce::TextEditor::textColourId, Colors::textPrimary);
    searchBox.setFont(juce::Font(juce::FontOptions(12.5f)));
    searchBox.onTextChange = [this]() { rebuildFilter(); };
    addAndMakeVisible(searchBox);

    listBox.setModel(this);
    listBox.setRowHeight(28);
    listBox.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    listBox.setOutlineThickness(0);
    addAndMakeVisible(listBox);

    refreshList();
}

void PresetsPanel::refreshList() {
    processor.getPresetManager().scanUserPresets();
    rebuildFilter();
    repaint();
}

void PresetsPanel::rebuildFilter() {
    const auto& all = processor.getPresetManager().getPresets();
    const juce::String q = searchBox.getText().trim().toLowerCase();

    filteredIndices.clear();
    for (int i = 0; i < static_cast<int>(all.size()); ++i) {
        const auto& p = all[static_cast<size_t>(i)];
        if (q.isEmpty() || p.name.toLowerCase().contains(q)
                        || p.artist.toLowerCase().contains(q)
                        || p.location.toLowerCase().contains(q)) {
            filteredIndices.push_back(i);
        }
    }

    std::sort(filteredIndices.begin(), filteredIndices.end(), [&](int a, int b) {
        const auto& pa = all[static_cast<size_t>(a)];
        const auto& pb = all[static_cast<size_t>(b)];
        int cmp = 0;
        if (sortColumn == 0) cmp = pa.name.compareIgnoreCase(pb.name);
        else if (sortColumn == 1) cmp = pa.artist.compareIgnoreCase(pb.artist);
        else if (sortColumn == 2) cmp = pa.location.compareIgnoreCase(pb.location);
        else cmp = pa.date.compareIgnoreCase(pb.date);
        return sortAsc ? (cmp < 0) : (cmp > 0);
    });

    listBox.updateContent();
    const int curIdx = processor.getPresetManager().getCurrentIndex();
    for (int row = 0; row < static_cast<int>(filteredIndices.size()); ++row) {
        if (filteredIndices[static_cast<size_t>(row)] == curIdx) {
            listBox.selectRow(row, false, false);
            break;
        }
    }
    repaint();
}

void PresetsPanel::openSaveDialog() {
    auto& pm = processor.getPresetManager();
    const auto& cur = pm.getCurrentInfo();
    auto defaultFile = pm.getUserPresetsFolder().getChildFile(
        juce::File::createLegalFileName(cur.name.isEmpty() ? "My Preset" : cur.name) + ".ucomb");

    fileChooser = std::make_unique<juce::FileChooser>("Save UltraComb Preset", defaultFile, "*.ucomb");
    fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc) {
            auto f = fc.getResult();
            if (f != juce::File()) {
                if (!f.hasFileExtension(".ucomb"))
                    f = f.withFileExtension(".ucomb");
                auto& p = processor.getPresetManager();
                const auto& info = p.getCurrentInfo();
                p.saveUserPreset(f.getFileNameWithoutExtension(), info.artist, info.description, f);
                refreshList();
            }
        });
}

void PresetsPanel::resized() {
    auto b = getLocalBounds().toFloat();
    topCardRect   = b.removeFromTop(82.0f);
    b.removeFromTop(10.0f);
    tableCardRect = b;

    saveBtnRect = { topCardRect.getRight() - 36.0f, topCardRect.getY() + 8.0f, 26.0f, 26.0f };
    artistRect  = { topCardRect.getX() + 12.0f, topCardRect.getY() + 46.0f, topCardRect.getWidth() * 0.34f, 28.0f };
    descRect    = { artistRect.getRight() + 16.0f, topCardRect.getY() + 46.0f, topCardRect.getWidth() * 0.60f, 28.0f };

    const float hdrY = tableCardRect.getY() + 4.0f;
    const float w = tableCardRect.getWidth();
    colHeaderRects[0] = { tableCardRect.getX() + 28.0f, hdrY, w * 0.32f, 28.0f };
    colHeaderRects[1] = { tableCardRect.getX() + w * 0.35f, hdrY, w * 0.21f, 28.0f };
    colHeaderRects[2] = { tableCardRect.getX() + w * 0.56f, hdrY, w * 0.22f, 28.0f };
    colHeaderRects[3] = { tableCardRect.getX() + w * 0.78f, hdrY, w * 0.20f, 28.0f };

    searchBox.setBounds(static_cast<int>(colHeaderRects[0].getX()), static_cast<int>(hdrY + 2.0f),
                        static_cast<int>(colHeaderRects[0].getWidth()), 24);
    listBox.setBounds(static_cast<int>(tableCardRect.getX() + 1.0f),
                      static_cast<int>(tableCardRect.getY() + 36.0f),
                      static_cast<int>(tableCardRect.getWidth() - 2.0f),
                      static_cast<int>(tableCardRect.getHeight() - 38.0f));
}

void PresetsPanel::paint(juce::Graphics& g) {
    const auto& cur = processor.getPresetManager().getCurrentInfo();

    // 1. Top Preset Info Card (matching presets.png!)
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(topCardRect, 10.0f);
    g.setColour(Colors::border);
    g.drawRoundedRectangle(topCardRect.reduced(0.5f), 10.0f, 1.0f);
    g.drawHorizontalLine(static_cast<int>(topCardRect.getY() + 42.0f), topCardRect.getX() + 1.0f, topCardRect.getRight() - 1.0f);
    g.drawVerticalLine(static_cast<int>(artistRect.getRight() + 4.0f), topCardRect.getY() + 48.0f, topCardRect.getBottom() - 6.0f);

    g.setFont(juce::Font(juce::FontOptions(18.0f)));
    g.setColour(Colors::cyan);
    g.drawText(cur.name, topCardRect.getX() + 14.0f, topCardRect.getY() + 6.0f, 280.0f, 30.0f, juce::Justification::centredLeft, true);

    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(Colors::textSecondary);
    g.drawText("In: ", topCardRect.getRight() - 150.0f, topCardRect.getY() + 8.0f, 30.0f, 26.0f, juce::Justification::centredRight, false);
    g.setColour(Colors::textPrimary);
    g.drawText(cur.location, topCardRect.getRight() - 120.0f, topCardRect.getY() + 8.0f, 76.0f, 26.0f, juce::Justification::centredLeft, true);

    // Save floppy icon button
    g.setColour(Colors::insetBg);
    g.fillRoundedRectangle(saveBtnRect, 5.0f);
    g.setColour(Colors::borderBright);
    g.drawRoundedRectangle(saveBtnRect, 5.0f, 1.0f);
    auto fl = saveBtnRect.reduced(6.0f);
    g.setColour(Colors::textPrimary);
    g.drawRoundedRectangle(fl, 1.5f, 1.3f);
    g.drawRect(fl.getX() + 3.0f, fl.getY(), fl.getWidth() - 6.0f, 5.0f, 1.1f);
    g.drawRect(fl.getX() + 2.5f, fl.getBottom() - 6.0f, fl.getWidth() - 5.0f, 6.0f, 1.1f);

    // Artist & Desc fields
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(Colors::textSecondary);
    g.drawText("Artist: ", artistRect.withWidth(44.0f), juce::Justification::centredLeft, false);
    g.setColour(Colors::textPrimary);
    g.drawText(cur.artist, artistRect.withTrimmedLeft(44.0f), juce::Justification::centredLeft, true);

    g.setColour(Colors::textSecondary);
    g.drawText("Desc: ", descRect.withWidth(40.0f), juce::Justification::centredLeft, false);
    g.setColour(Colors::textPrimary);
    g.drawText(cur.description, descRect.withTrimmedLeft(40.0f), juce::Justification::centredLeft, true);

    // 2. Preset Table Card
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(tableCardRect, 10.0f);
    g.setColour(Colors::border);
    g.drawRoundedRectangle(tableCardRect.reduced(0.5f), 10.0f, 1.0f);
    g.drawHorizontalLine(static_cast<int>(tableCardRect.getY() + 34.0f), tableCardRect.getX() + 1.0f, tableCardRect.getRight() - 1.0f);

    // Magnifying glass search icon
    const float sx = tableCardRect.getX() + 13.0f;
    const float sy = tableCardRect.getY() + 12.0f;
    g.setColour(Colors::textSecondary);
    g.drawEllipse(sx, sy, 8.5f, 8.5f, 1.3f);
    g.drawLine(sx + 7.2f, sy + 7.2f, sx + 11.0f, sy + 11.0f, 1.4f);

    // Column headers
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(Colors::textSecondary);
    g.drawText("Author",   colHeaderRects[1], juce::Justification::centredLeft, false);
    g.drawText("Location", colHeaderRects[2], juce::Justification::centredLeft, false);
    g.drawText("Date",     colHeaderRects[3], juce::Justification::centredRight, false);
}

void PresetsPanel::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    if (row < 0 || row >= static_cast<int>(filteredIndices.size())) return;
    const int idx = filteredIndices[static_cast<size_t>(row)];
    const auto& p = processor.getPresetManager().getPresets()[static_cast<size_t>(idx)];
    const bool isCurrent = (idx == processor.getPresetManager().getCurrentIndex());

    if (selected || isCurrent) {
        g.setColour(juce::Colour(0xFF42444B));
        g.fillRect(0, 0, width, height);
    } else if (row % 2 == 1) {
        g.setColour(juce::Colour(0xFF191A1E));
        g.fillRect(0, 0, width, height);
    }

    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    g.setFont(juce::Font(juce::FontOptions(12.5f)));
    g.setColour(Colors::textPrimary);
    g.drawText(p.name, 14.0f, 0.0f, w * 0.32f, h, juce::Justification::centredLeft, true);

    g.setColour(Colors::textPrimary.withAlpha(0.85f));
    g.drawText(p.artist, w * 0.35f, 0.0f, w * 0.21f, h, juce::Justification::centredLeft, true);
    g.drawText(p.location, w * 0.56f, 0.0f, w * 0.22f, h, juce::Justification::centredLeft, true);

    g.setColour(Colors::textSecondary);
    g.drawText(p.date, w * 0.78f, 0.0f, w * 0.20f - 10.0f, h, juce::Justification::centredRight, true);
}

void PresetsPanel::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= static_cast<int>(filteredIndices.size())) return;
    const int idx = filteredIndices[static_cast<size_t>(row)];
    if (e.mods.isRightButtonDown()) {
        const auto& info = processor.getPresetManager().getPresets()[static_cast<size_t>(idx)];
        juce::PopupMenu menu;
        menu.addItem(1, "Load Preset");
        menu.addItem(2, "Open Presets Folder");
        if (!info.isFactory)
            menu.addItem(3, "Delete User Preset");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&listBox), [this, idx](int res) {
            if (res == 1) processor.getPresetManager().loadPresetByIndex(idx);
            else if (res == 2) processor.getPresetManager().getUserPresetsFolder().revealToUser();
            else if (res == 3) { processor.getPresetManager().deleteUserPreset(idx); refreshList(); }
            repaint();
        });
        return;
    }

    processor.getPresetManager().loadPresetByIndex(idx);
    listBox.repaint();
    repaint();
}

void PresetsPanel::startInlineEdit(bool isArtist) {
    const auto& cur = processor.getPresetManager().getCurrentInfo();
    inlineEditor = std::make_unique<juce::TextEditor>();
    inlineEditor->setText(isArtist ? cur.artist : cur.description, false);
    inlineEditor->selectAll();
    auto commit = [this, isArtist]() {
        if (!inlineEditor) return;
        const auto& c = processor.getPresetManager().getCurrentInfo();
        const juce::String txt = inlineEditor->getText();
        processor.getPresetManager().setCurrentMeta(c.name, isArtist ? txt : c.artist, isArtist ? c.description : txt);
        inlineEditor.reset();
        repaint();
    };
    inlineEditor->onReturnKey = commit;
    inlineEditor->onFocusLost = commit;
    inlineEditor->onEscapeKey = [this]() { inlineEditor.reset(); };
    addAndMakeVisible(*inlineEditor);
    auto r = (isArtist ? artistRect.withTrimmedLeft(44.0f) : descRect.withTrimmedLeft(40.0f)).toNearestInt();
    inlineEditor->setBounds(r.reduced(0, 3));
    inlineEditor->grabKeyboardFocus();
}

void PresetsPanel::mouseDoubleClick(const juce::MouseEvent& e) {
    if (artistRect.contains(e.position)) startInlineEdit(true);
    else if (descRect.contains(e.position)) startInlineEdit(false);
}

void PresetsPanel::mouseDown(const juce::MouseEvent& e) {
    if (saveBtnRect.contains(e.position)) {
        openSaveDialog();
        return;
    }
    for (int col = 1; col < 4; ++col) {
        if (colHeaderRects[static_cast<size_t>(col)].contains(e.position)) {
            if (sortColumn == col) sortAsc = !sortAsc;
            else { sortColumn = col; sortAsc = true; }
            rebuildFilter();
            return;
        }
    }
}

} // namespace ultracomb
