#pragma once
#include "ParamIDs.h"
#include "ModulationMatrix.h"
#include "../DSP/LFOEngine.h"
#include "../DSP/FxRack.h"
#include <juce_core/juce_core.h>
#include <vector>
#include <functional>

namespace ultracomb {

struct PresetInfo {
    juce::String name;
    juce::String artist;
    juce::String description;
    juce::String location; // "Factory" or "User" (or subfolder)
    juce::String date;
    bool         isFactory = true;
    juce::File   file;
    juce::String jsonData; // cached JSON for factory presets
};

class PresetManager {
public:
    PresetManager(juce::AudioProcessorValueTreeState& apvts,
                  ModulationMatrix& modMatrix,
                  std::array<CustomLFO, 4>& lfos,
                  FxRack& fxRack);

    void scanUserPresets();
    const std::vector<PresetInfo>& getPresets() const noexcept { return presets; }

    int  getCurrentIndex() const noexcept { return currentIndex; }
    const PresetInfo& getCurrentInfo() const noexcept { return currentInfo; }
    void setCurrentMeta(const juce::String& name, const juce::String& artist, const juce::String& desc);

    // Preset loading & navigation
    bool loadPresetByIndex(int index);
    bool loadPresetByName(const juce::String& name);
    void loadNextPreset();
    void loadPrevPreset();
    void loadInitPreset();
    void randomizePreset();

    // User preset management
    juce::File getUserPresetsFolder() const;
    bool saveUserPreset(const juce::String& name, const juce::String& artist, const juce::String& desc,
                        const juce::File& targetFile = juce::File());
    bool deleteUserPreset(int index);

    // Serialization for DAW state & Undo/Redo
    juce::String serializeCurrentStateToJson() const;
    bool restoreStateFromJson(const juce::String& jsonText, bool respectTriggerLock = false);

    // Undo / Redo snapshots
    void pushUndoSnapshot();
    bool canUndo() const noexcept { return undoPos > 0; }
    bool canRedo() const noexcept { return undoPos + 1 < static_cast<int>(undoStack.size()); }
    void undo();
    void redo();

    std::function<void()> onPresetChanged;

private:
    void buildFactoryPresets();
    void addFactoryPreset(const juce::String& name, const juce::String& artist,
                          const juce::String& desc, const std::function<void()>& configureFn);
    void setParamRaw(const char* id, float value);

    juce::AudioProcessorValueTreeState& apvts;
    ModulationMatrix& modMatrix;
    std::array<CustomLFO, 4>& lfos;
    FxRack& fxRack;

    std::vector<PresetInfo> factoryPresets;
    std::vector<PresetInfo> presets; // factory + user combined
    int currentIndex = 0;
    PresetInfo currentInfo;

    std::vector<juce::String> undoStack;
    int undoPos = -1;
    bool restoringUndo = false;
};

} // namespace ultracomb
