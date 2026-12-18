#include "PresetManager.h"
#include <random>

namespace ultracomb {

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& a,
                             ModulationMatrix& m,
                             std::array<CustomLFO, 4>& l,
                             FxRack& f)
    : apvts(a), modMatrix(m), lfos(l), fxRack(f) {
    buildFactoryPresets();
    scanUserPresets();
    // Start on "The comb" (iconic default demo patch matching main.png!) or INIT
    if (!loadPresetByName("The comb"))
        loadInitPreset();
    pushUndoSnapshot();
}

void PresetManager::setParamRaw(const char* id, float value) {
    if (auto* p = apvts.getParameter(id)) {
        p->setValueNotifyingHost(p->convertTo0to1(value));
    }
}

juce::File PresetManager::getUserPresetsFolder() const {
#if JUCE_MAC
    auto dir = juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                   .getChildFile("Library/Audio/Presets/UltraComb");
#else
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("UltraComb/Presets");
#endif
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

void PresetManager::setCurrentMeta(const juce::String& name, const juce::String& artist, const juce::String& desc) {
    currentInfo.name = name;
    currentInfo.artist = artist;
    currentInfo.description = desc;
    if (onPresetChanged) onPresetChanged();
}

juce::String PresetManager::serializeCurrentStateToJson() const {
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "UltraCombPreset");
    root->setProperty("version", 1);
    root->setProperty("name", currentInfo.name);
    root->setProperty("artist", currentInfo.artist);
    root->setProperty("description", currentInfo.description);
    root->setProperty("date", currentInfo.date.isNotEmpty()
        ? currentInfo.date : juce::Time::getCurrentTime().formatted("%Y-%m-%d"));

    // All APVTS parameters (raw unnormalized values)
    auto* paramsObj = new juce::DynamicObject();
    for (auto* param : apvts.processor.getParameters()) {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param)) {
            paramsObj->setProperty(ranged->getParameterID(),
                                   static_cast<double>(ranged->convertFrom0to1(ranged->getValue())));
        }
    }
    root->setProperty("params", juce::var(paramsObj));

    // Modulation matrix & macro names
    root->setProperty("modulation", modMatrix.toVar());

    // 4 LFO shapes
    juce::Array<juce::var> lfoArr;
    for (int i = 0; i < 4; ++i)
        lfoArr.add(lfos[static_cast<size_t>(i)].toVar());
    root->setProperty("lfos", lfoArr);

    // FX rack order
    juce::Array<juce::var> ordArr;
    auto ord = fxRack.getOrder();
    for (int i = 0; i < 4; ++i)
        ordArr.add(static_cast<int>(ord[static_cast<size_t>(i)]));
    root->setProperty("fxOrder", ordArr);

    return juce::JSON::toString(juce::var(root), true);
}

bool PresetManager::restoreStateFromJson(const juce::String& jsonText, bool respectTriggerLock) {
    auto parsed = juce::JSON::parse(jsonText);
    auto* root = parsed.getDynamicObject();
    if (!root) return false;

    const bool lockTrigger = respectTriggerLock
        && (apvts.getRawParameterValue(ParamID::trigLock)->load() > 0.5f);

    if (auto* paramsObj = root->getProperty("params").getDynamicObject()) {
        for (const auto& kv : paramsObj->getProperties()) {
            const juce::String id = kv.name.toString();
            if (lockTrigger && (id == ParamID::trigSource || id == ParamID::trigAudioGain
                             || id == ParamID::trigAudioAttack || id == ParamID::trigAudioRelease
                             || id == ParamID::trigAudioThresh || id == ParamID::trigLock)) {
                continue;
            }
            if (auto* p = apvts.getParameter(id)) {
                const float val = static_cast<float>(static_cast<double>(kv.value));
                p->setValueNotifyingHost(p->convertTo0to1(val));
            }
        }
    }

    if (root->hasProperty("modulation"))
        modMatrix.fromVar(root->getProperty("modulation"));

    if (auto* lfoArr = root->getProperty("lfos").getArray()) {
        for (int i = 0; i < juce::jmin(4, lfoArr->size()); ++i)
            lfos[static_cast<size_t>(i)].fromVar((*lfoArr)[i]);
    }

    if (auto* ordArr = root->getProperty("fxOrder").getArray(); ordArr && ordArr->size() == 4) {
        std::array<FxModuleId, 4> ord {};
        bool valid = true;
        std::array<bool, 4> seen { false, false, false, false };
        for (int i = 0; i < 4; ++i) {
            int idx = static_cast<int>((*ordArr)[i]);
            if (idx < 0 || idx >= 4 || seen[static_cast<size_t>(idx)]) { valid = false; break; }
            seen[static_cast<size_t>(idx)] = true;
            ord[static_cast<size_t>(i)] = static_cast<FxModuleId>(idx);
        }
        if (valid) fxRack.setOrder(ord);
    }

    if (root->hasProperty("name"))        currentInfo.name        = root->getProperty("name").toString();
    if (root->hasProperty("artist"))      currentInfo.artist      = root->getProperty("artist").toString();
    if (root->hasProperty("description")) currentInfo.description = root->getProperty("description").toString();
    if (root->hasProperty("date"))        currentInfo.date        = root->getProperty("date").toString();

    if (onPresetChanged) onPresetChanged();
    return true;
}

void PresetManager::loadInitPreset() {
    for (auto* param : apvts.processor.getParameters()) {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param)) {
            const juce::String id = ranged->getParameterID();
            if (id == ParamID::trigLock) continue;
            ranged->setValueNotifyingHost(ranged->getDefaultValue());
        }
    }
    modMatrix.clearAll();
    modMatrix.resetMacroNames();
    for (int i = 0; i < 4; ++i) {
        lfos[static_cast<size_t>(i)].setPoints(makeLFOCurvePreset(LFOCurvePreset::Sine));
        lfos[static_cast<size_t>(i)].setGridDivisions(8);
    }
    fxRack.setOrder({ FxModuleId::Filter, FxModuleId::Distort, FxModuleId::OTT, FxModuleId::EQ });

    currentInfo.name = "INIT";
    currentInfo.artist = "Factory";
    currentInfo.description = "Clean rolling phaser starting point";
    currentInfo.location = "Factory";
    currentInfo.date = "2026-12-17";
    currentInfo.isFactory = true;
    currentIndex = 0;

    pushUndoSnapshot();
    if (onPresetChanged) onPresetChanged();
}

void PresetManager::addFactoryPreset(const juce::String& name, const juce::String& artist,
                                     const juce::String& desc, const std::function<void()>& configureFn) {
    // Reset clean
    for (auto* param : apvts.processor.getParameters()) {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
            ranged->setValueNotifyingHost(ranged->getDefaultValue());
    }
    modMatrix.clearAll();
    modMatrix.resetMacroNames();
    for (int i = 0; i < 4; ++i) {
        lfos[static_cast<size_t>(i)].setPoints(makeLFOCurvePreset(LFOCurvePreset::Sine));
        lfos[static_cast<size_t>(i)].setGridDivisions(8);
    }
    fxRack.setOrder({ FxModuleId::Filter, FxModuleId::Distort, FxModuleId::OTT, FxModuleId::EQ });

    currentInfo.name = name;
    currentInfo.artist = artist;
    currentInfo.description = desc;
    currentInfo.location = "Factory";
    currentInfo.date = "2026-12-17";
    currentInfo.isFactory = true;

    configureFn();

    PresetInfo info = currentInfo;
    info.jsonData = serializeCurrentStateToJson();
    factoryPresets.push_back(std::move(info));
}

void PresetManager::buildFactoryPresets() {
    factoryPresets.clear();

    // 1. INIT
    addFactoryPreset("INIT", "UltraComb", "Clean rolling phaser init patch", [&]() {
        setParamRaw(ParamID::phaserRateHz, 0.5f);
        setParamRaw(ParamID::widthFreq, 800.0f);
        setParamRaw(ParamID::widthPinch, 0.45f);
        setParamRaw(ParamID::widthAmount, 8.0f);
        setParamRaw(ParamID::stack, 1);
    });

    // 2. The comb (matches main.png hero patch!)
    addFactoryPreset("The comb", "UltraComb", "Classic UltraComb barberpole swarm", [&]() {
        setParamRaw(ParamID::lowBypassOn, 1.0f);
        setParamRaw(ParamID::lowBypassFreq, 120.0f);
        setParamRaw(ParamID::stretch, 0.0f);
        setParamRaw(ParamID::stack, 4);
        setParamRaw(ParamID::wetGain, 1.7f);
        setParamRaw(ParamID::mix, 1.0f);
        setParamRaw(ParamID::phaserRateHz, -1.64f);
        setParamRaw(ParamID::phaserDelay, -1.35f);
        setParamRaw(ParamID::widthFreq, 1350.0f);
        setParamRaw(ParamID::widthPinch, 0.28f);
        setParamRaw(ParamID::widthAmount, 8.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.30f);
        setParamRaw(ParamID::fbDelay, 1.8f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttMix, 0.45f);
        setParamRaw(ParamID::fxEqOn, 1.0f);
        setParamRaw(ParamID::fxEqLoCutoff, 160.0f);
        setParamRaw(ParamID::fxEqLoGain, -4.5f);
        setParamRaw(ParamID::fxEqHiCutoff, 4200.0f);
        setParamRaw(ParamID::fxEqHiGain, 3.0f);
        setParamRaw(ParamID::macro1, 0.15f);
        setParamRaw(ParamID::macro2, 0.45f);
        modMatrix.setMacroName(0, "Stretch");
        modMatrix.setMacroName(1, "Feedback");
        modMatrix.setAmount(ModSource::Macro1, ModDest::Stretch, 0.65f);
        modMatrix.setAmount(ModSource::Macro2, ModDest::FbAmount, 0.55f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::WidthFreq, 0.16f);
        modMatrix.setAmount(ModSource::LFO2, ModDest::PhaserDelay, -0.14f);
        modMatrix.setAmount(ModSource::LFO2, ModDest::WidthPinch, 0.22f);
        modMatrix.setAmount(ModSource::LFO3, ModDest::PhaserRate, 0.08f);
        modMatrix.setAmount(ModSource::LFO4, ModDest::FbDelay, 0.18f);
    });

    // 3. Hypergrowl
    addFactoryPreset("Hypergrowl", "UltraComb", "Aggressive liquid vowel bass shaper", [&]() {
        setParamRaw(ParamID::lowBypassFreq, 160.0f);
        setParamRaw(ParamID::stack, 4);
        setParamRaw(ParamID::stretch, 140.0f);
        setParamRaw(ParamID::wetGain, 2.5f);
        setParamRaw(ParamID::phaserRateHz, -2.4f);
        setParamRaw(ParamID::phaserDelay, -2.1f);
        setParamRaw(ParamID::widthFreq, 680.0f);
        setParamRaw(ParamID::widthPinch, 0.62f);
        setParamRaw(ParamID::widthAmount, 14.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.55f);
        setParamRaw(ParamID::fbDelay, 3.2f);
        setParamRaw(ParamID::fxFilterOn, 1.0f);
        setParamRaw(ParamID::fxFilterType, static_cast<float>(FilterFxType::Bandreject));
        setParamRaw(ParamID::fxFilterCutoff, 950.0f);
        setParamRaw(ParamID::fxFilterRes, 0.58f);
        setParamRaw(ParamID::fxFilterVar, 0.35f);
        setParamRaw(ParamID::fxDistortOn, 1.0f);
        setParamRaw(ParamID::fxDistortType, static_cast<float>(DistortFxType::Beef));
        setParamRaw(ParamID::fxDistortDrive, 0.45f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttStack, 2);
        setParamRaw(ParamID::fxOttMix, 0.72f);
        lfos[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::HalfSine));
        setParamRaw(ParamID::lfoRateMode[0], 1); // Tempo
        setParamRaw(ParamID::lfoRateSync[0], 4); // 1/2
        modMatrix.setMacroName(0, "Growl");
        modMatrix.setMacroName(1, "Grit");
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxFilterVar, 0.48f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::WidthFreq, 0.25f);
        modMatrix.setAmount(ModSource::Macro1, ModDest::PhaserDelay, -0.25f);
        modMatrix.setAmount(ModSource::Macro2, ModDest::FxDistortDrive, 0.5f);
    });

    // 4. Converging Vortex
    addFactoryPreset("Converging Vortex", "UltraComb", "Hyperbolic converging/diverging notches", [&]() {
        setParamRaw(ParamID::stack, 3);
        setParamRaw(ParamID::phaserRateHz, -0.95f);
        setParamRaw(ParamID::phaserDelay, -3.5f);
        setParamRaw(ParamID::widthFreq, 1800.0f);
        setParamRaw(ParamID::widthPinch, 0.50f);
        setParamRaw(ParamID::widthAmount, 19.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.42f);
        setParamRaw(ParamID::fbDelay, 4.5f);
        setParamRaw(ParamID::fbPolarity, 1);
        modMatrix.setAmount(ModSource::LFO1, ModDest::WidthFreq, 0.30f);
    });

    // 5. Alien Ocean
    addFactoryPreset("Alien Ocean", "UltraComb", "Watery dispersed sci-fi phase wash", [&]() {
        setParamRaw(ParamID::stack, 3);
        setParamRaw(ParamID::stretch, 65.0f);
        setParamRaw(ParamID::phaserRateHz, 0.42f);
        setParamRaw(ParamID::phaserDelay, 1.2f);
        setParamRaw(ParamID::widthFreq, 2400.0f);
        setParamRaw(ParamID::widthPinch, 0.30f);
        setParamRaw(ParamID::widthAmount, 28.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.48f);
        setParamRaw(ParamID::fbDelay, 12.0f);
        setParamRaw(ParamID::fxFilterOn, 1.0f);
        setParamRaw(ParamID::fxFilterType, static_cast<float>(FilterFxType::PhaserPlus));
        setParamRaw(ParamID::fxFilterCutoff, 1100.0f);
        setParamRaw(ParamID::fxFilterRes, 0.55f);
        setParamRaw(ParamID::fxFilterMix, 0.6f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxFilterCutoff, 0.28f);
        modMatrix.setAmount(ModSource::LFO2, ModDest::WidthFreq, -0.22f);
    });

    // 6. Classic Screamer
    addFactoryPreset("Classic Screamer", "UltraComb", "Massive-style Scream + metallic feedback", [&]() {
        setParamRaw(ParamID::stack, 2);
        setParamRaw(ParamID::phaserRateHz, 1.25f);
        setParamRaw(ParamID::phaserDelay, 0.85f);
        setParamRaw(ParamID::widthFreq, 900.0f);
        setParamRaw(ParamID::widthAmount, 6.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.62f);
        setParamRaw(ParamID::fbDelay, 2.2f);
        setParamRaw(ParamID::fxFilterOn, 1.0f);
        setParamRaw(ParamID::fxFilterType, static_cast<float>(FilterFxType::Scream));
        setParamRaw(ParamID::fxFilterCutoff, 1400.0f);
        setParamRaw(ParamID::fxFilterRes, 0.68f);
        setParamRaw(ParamID::fxFilterVar, 0.72f);
        setParamRaw(ParamID::fxDistortOn, 1.0f);
        setParamRaw(ParamID::fxDistortType, static_cast<float>(DistortFxType::Diode));
        setParamRaw(ParamID::fxDistortDrive, 0.52f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttMix, 0.6f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxFilterCutoff, 0.25f);
    });

    // 7. Tubulus
    addFactoryPreset("Tubulus", "UltraComb", "Funky dotted 8th tubular comb groove", [&]() {
        setParamRaw(ParamID::stack, 3);
        setParamRaw(ParamID::phaserRateMode, static_cast<float>(RateMode::TempoDotted));
        setParamRaw(ParamID::phaserRateSync, 17); // +1/8 dotted
        setParamRaw(ParamID::phaserDelay, 2.4f);
        setParamRaw(ParamID::widthFreq, 600.0f);
        setParamRaw(ParamID::widthPinch, 0.55f);
        setParamRaw(ParamID::widthAmount, 5.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.65f);
        setParamRaw(ParamID::fbDelay, 4.1f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttMix, 0.7f);
        modMatrix.setMacroName(0, "Tweak");
        modMatrix.setMacroName(1, "Tubular");
        modMatrix.setAmount(ModSource::Macro1, ModDest::PhaserDelay, 0.20f);
        modMatrix.setAmount(ModSource::Macro2, ModDest::FbAmount, 0.45f);
    });

    // 8. Bloom
    addFactoryPreset("Bloom", "UltraComb", "Audio-triggered blooming yoy riser", [&]() {
        setParamRaw(ParamID::stack, 3);
        setParamRaw(ParamID::phaserRateHz, 1.8f);
        setParamRaw(ParamID::phaserDelay, -1.6f);
        setParamRaw(ParamID::widthFreq, 1200.0f);
        setParamRaw(ParamID::widthAmount, 12.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.48f);
        setParamRaw(ParamID::fbDelay, 3.0f);
        setParamRaw(ParamID::fxFilterOn, 1.0f);
        setParamRaw(ParamID::fxFilterType, static_cast<float>(FilterFxType::Bandreject));
        setParamRaw(ParamID::fxFilterCutoff, 1100.0f);
        setParamRaw(ParamID::fxFilterRes, 0.55f);
        setParamRaw(ParamID::fxFilterVar, 0.12f);
        setParamRaw(ParamID::lfoTrigMode[0], static_cast<float>(TriggerMode::Envelope));
        setParamRaw(ParamID::lfoRateHz[0], 1.4f);
        lfos[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::RampUp));
        modMatrix.setMacroName(0, "Attack");
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxFilterVar, 0.62f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::PhaserDelay, -0.18f);
        modMatrix.setAmount(ModSource::Macro1, ModDest::Lfo1Rate, -0.45f);
    });

    // 9. Laser Groove
    addFactoryPreset("Laser Groove", "UltraComb", "Cascaded LFO laser zapper & comb", [&]() {
        setParamRaw(ParamID::stack, 4);
        setParamRaw(ParamID::phaserRateMode, static_cast<float>(RateMode::Freeze));
        setParamRaw(ParamID::phaserDelay, 4.5f);
        setParamRaw(ParamID::widthFreq, 1500.0f);
        setParamRaw(ParamID::widthAmount, 16.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.72f);
        setParamRaw(ParamID::fbDelay, 1.2f);
        setParamRaw(ParamID::lfoRateMode[0], 1);
        setParamRaw(ParamID::lfoRateSync[0], 6); // 1/8
        lfos[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::Pluck));
        setParamRaw(ParamID::lfoRateMode[1], 1);
        setParamRaw(ParamID::lfoRateSync[1], 3); // 1/1
        lfos[1].setPoints(makeLFOCurvePreset(LFOCurvePreset::RampDown));
        modMatrix.setAmount(ModSource::LFO1, ModDest::PhaserDelay, -0.35f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FbDelay, 0.55f);
        modMatrix.setAmount(ModSource::LFO2, ModDest::Lfo1Rate, 0.35f);
    });

    // 10. Spectral Riser
    addFactoryPreset("Spectral Riser", "UltraComb", "Turn white noise into a sci-fi riser via Macro 1", [&]() {
        setParamRaw(ParamID::lowBypassOn, 0.0f);
        setParamRaw(ParamID::stack, 4);
        setParamRaw(ParamID::phaserRateHz, 0.35f);
        setParamRaw(ParamID::phaserDelay, -8.0f);
        setParamRaw(ParamID::widthFreq, 300.0f);
        setParamRaw(ParamID::widthPinch, 0.25f);
        setParamRaw(ParamID::widthAmount, 22.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.58f);
        setParamRaw(ParamID::fbDelay, 6.0f);
        setParamRaw(ParamID::fxFilterOn, 1.0f);
        setParamRaw(ParamID::fxFilterType, static_cast<float>(FilterFxType::PhaserPlus));
        setParamRaw(ParamID::fxFilterCutoff, 450.0f);
        setParamRaw(ParamID::fxFilterRes, 0.6f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttMix, 0.65f);
        modMatrix.setMacroName(0, "Rise");
        modMatrix.setAmount(ModSource::Macro1, ModDest::PhaserDelay, 0.42f);
        modMatrix.setAmount(ModSource::Macro1, ModDest::WidthFreq, 0.62f);
        modMatrix.setAmount(ModSource::Macro1, ModDest::WidthPinch, 0.45f);
        modMatrix.setAmount(ModSource::Macro1, ModDest::PhaserRate, 0.28f);
        modMatrix.setAmount(ModSource::Macro1, ModDest::FxFilterCutoff, 0.55f);
    });

    // 11. Yoy Growl (FX Only)
    addFactoryPreset("Yoy Growl", "UltraComb", "Stack x0 pure L/B/H 48 + OTT growl chain", [&]() {
        setParamRaw(ParamID::stack, 0);
        setParamRaw(ParamID::fxFilterOn, 1.0f);
        setParamRaw(ParamID::fxFilterType, static_cast<float>(FilterFxType::LBH48));
        setParamRaw(ParamID::fxFilterCutoff, 520.0f);
        setParamRaw(ParamID::fxFilterRes, 0.65f);
        setParamRaw(ParamID::fxFilterVar, 0.25f);
        setParamRaw(ParamID::fxDistortOn, 1.0f);
        setParamRaw(ParamID::fxDistortType, static_cast<float>(DistortFxType::WaveFolder));
        setParamRaw(ParamID::fxDistortDrive, 0.35f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttStack, 2);
        setParamRaw(ParamID::fxOttMix, 0.85f);
        lfos[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::DoublePeak));
        setParamRaw(ParamID::lfoRateMode[0], 1);
        setParamRaw(ParamID::lfoRateSync[0], 4);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxFilterCutoff, 0.38f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxFilterVar, 0.42f);
    });

    // 12. Sub-Safe Shimmer
    addFactoryPreset("Sub-Safe Shimmer", "UltraComb", "High-band sparkling comb above 2.5 kHz", [&]() {
        setParamRaw(ParamID::lowBypassOn, 1.0f);
        setParamRaw(ParamID::lowBypassFreq, 2400.0f);
        setParamRaw(ParamID::lowBypassFx, 1.0f);
        setParamRaw(ParamID::stack, 3);
        setParamRaw(ParamID::stretch, 220.0f);
        setParamRaw(ParamID::wetGain, 3.5f);
        setParamRaw(ParamID::phaserRateHz, 2.2f);
        setParamRaw(ParamID::phaserDelay, 0.45f);
        setParamRaw(ParamID::widthFreq, 6500.0f);
        setParamRaw(ParamID::widthPinch, 0.4f);
        setParamRaw(ParamID::widthAmount, 12.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.38f);
        setParamRaw(ParamID::fbDelay, 1.4f);
    });

    // 13. Stretched Inharmonic
    addFactoryPreset("Stretched Inharmonic", "UltraComb", "Frequency reshifted alien metallic bell comb", [&]() {
        setParamRaw(ParamID::stack, 4);
        setParamRaw(ParamID::stretch, 580.0f);
        setParamRaw(ParamID::phaserRateHz, -0.35f);
        setParamRaw(ParamID::phaserDelay, 3.1f);
        setParamRaw(ParamID::widthFreq, 1100.0f);
        setParamRaw(ParamID::widthPinch, 0.7f);
        setParamRaw(ParamID::widthAmount, 6.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.58f);
        setParamRaw(ParamID::fbDelay, 5.5f);
        modMatrix.setMacroName(0, "Stretch");
        modMatrix.setAmount(ModSource::Macro1, ModDest::Stretch, 0.8f);
    });

    // 14. Glassy Feedback
    addFactoryPreset("Glassy Feedback", "UltraComb", "Crystalline negative-polarity feedback shimmer", [&]() {
        setParamRaw(ParamID::stack, 2);
        setParamRaw(ParamID::phaserRateHz, 0.18f);
        setParamRaw(ParamID::phaserDelay, 0.6f);
        setParamRaw(ParamID::widthFreq, 3200.0f);
        setParamRaw(ParamID::widthPinch, 0.75f);
        setParamRaw(ParamID::widthAmount, 18.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.78f);
        setParamRaw(ParamID::fbDelay, 8.5f);
        setParamRaw(ParamID::fbPolarity, 1);
        setParamRaw(ParamID::mix, 0.72f);
    });

    // 15. Snare Tightener
    addFactoryPreset("Snare Tightener", "UltraComb", "Transient-triggered drum EQ & punch", [&]() {
        setParamRaw(ParamID::stack, 0);
        setParamRaw(ParamID::fxEqOn, 1.0f);
        setParamRaw(ParamID::fxEqLoType, static_cast<float>(EqBandType::Cut12));
        setParamRaw(ParamID::fxEqLoCutoff, 110.0f);
        setParamRaw(ParamID::fxEqHiType, static_cast<float>(EqBandType::Shelf));
        setParamRaw(ParamID::fxEqHiCutoff, 2800.0f);
        setParamRaw(ParamID::fxEqHiGain, -6.0f);
        setParamRaw(ParamID::fxDistortOn, 1.0f);
        setParamRaw(ParamID::fxDistortType, static_cast<float>(DistortFxType::SoftClip));
        setParamRaw(ParamID::fxDistortDrive, 0.30f);
        setParamRaw(ParamID::fxDistortMix, 0.55f);
        setParamRaw(ParamID::lfoTrigMode[0], static_cast<float>(TriggerMode::Envelope));
        setParamRaw(ParamID::lfoRateHz[0], 5.5f);
        lfos[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::Pluck));
        setParamRaw(ParamID::trigAudioAttack, 2.0f);
        setParamRaw(ParamID::trigAudioRelease, 220.0f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxEqHiGain, 0.55f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FxEqLoCutoff, -0.25f);
    });

    // 16. Ringy Drum
    addFactoryPreset("Ringy Drum", "UltraComb", "Preserves dry attack, adds metallic comb tail", [&]() {
        setParamRaw(ParamID::stack, 2);
        setParamRaw(ParamID::mix, 0.85f);
        setParamRaw(ParamID::phaserRateHz, -0.8f);
        setParamRaw(ParamID::phaserDelay, 2.2f);
        setParamRaw(ParamID::widthAmount, 4.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.72f);
        setParamRaw(ParamID::fbDelay, 4.8f);
        setParamRaw(ParamID::lfoTrigMode[0], static_cast<float>(TriggerMode::Envelope));
        setParamRaw(ParamID::lfoRateHz[0], 7.0f);
        lfos[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::Pluck));
        modMatrix.setAmount(ModSource::LFO1, ModDest::Mix, -0.85f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::FbDelay, 0.15f);
    });

    // 17. OTT Crunch Comb
    addFactoryPreset("OTT Crunch Comb", "UltraComb", "Triple-stacked OTT + Scrimbly chaos", [&]() {
        setParamRaw(ParamID::stack, 3);
        setParamRaw(ParamID::phaserRateHz, -3.2f);
        setParamRaw(ParamID::phaserDelay, -0.9f);
        setParamRaw(ParamID::widthFreq, 1100.0f);
        setParamRaw(ParamID::widthAmount, 10.0f);
        setParamRaw(ParamID::fxDistortOn, 1.0f);
        setParamRaw(ParamID::fxDistortType, static_cast<float>(DistortFxType::Scrimbly));
        setParamRaw(ParamID::fxDistortDrive, 0.32f);
        setParamRaw(ParamID::fxDistortMix, 0.45f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttStack, 3);
        setParamRaw(ParamID::fxOttMix, 0.75f);
        fxRack.setOrder({ FxModuleId::Distort, FxModuleId::OTT, FxModuleId::Filter, FxModuleId::EQ });
    });

    // 18. Frozen Formant
    addFactoryPreset("Frozen Formant", "UltraComb", "Frozen precision phase & manual vowel sweep", [&]() {
        setParamRaw(ParamID::stack, 4);
        setParamRaw(ParamID::phaserRateMode, static_cast<float>(RateMode::Freeze));
        setParamRaw(ParamID::phaserPhase, 0.35f);
        setParamRaw(ParamID::phaserDelay, 1.4f);
        setParamRaw(ParamID::widthFreq, 750.0f);
        setParamRaw(ParamID::widthPinch, 0.68f);
        setParamRaw(ParamID::widthAmount, 12.0f);
        modMatrix.setMacroName(0, "Phase");
        modMatrix.setMacroName(1, "Vowel");
        modMatrix.setAmount(ModSource::Macro1, ModDest::PhaserPhase, 1.0f);
        modMatrix.setAmount(ModSource::Macro2, ModDest::WidthFreq, 0.65f);
    });

    // 19. Zig Zag
    addFactoryPreset("Zig Zag", "UltraComb", "Stepped rhythmic barberpole reversal", [&]() {
        setParamRaw(ParamID::stack, 3);
        setParamRaw(ParamID::phaserRateHz, 0.0f);
        setParamRaw(ParamID::phaserDelay, -1.8f);
        setParamRaw(ParamID::widthFreq, 1600.0f);
        setParamRaw(ParamID::widthAmount, 11.0f);
        lfos[0].setPoints(makeLFOCurvePreset(LFOCurvePreset::Square));
        setParamRaw(ParamID::lfoRateMode[0], 1);
        setParamRaw(ParamID::lfoRateSync[0], 5); // 1/4
        setParamRaw(ParamID::lfoSmooth[0], 0.08f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::PhaserRate, 0.26f);
        modMatrix.setAmount(ModSource::LFO1, ModDest::PhaserDelay, 0.25f);
    });

    // 20. Deep Double
    addFactoryPreset("Deep Double", "UltraComb", "Dual comb-on-comb bass resonance", [&]() {
        setParamRaw(ParamID::lowBypassFreq, 140.0f);
        setParamRaw(ParamID::stack, 2);
        setParamRaw(ParamID::phaserRateHz, -0.65f);
        setParamRaw(ParamID::phaserDelay, 3.8f);
        setParamRaw(ParamID::widthFreq, 420.0f);
        setParamRaw(ParamID::widthAmount, 6.0f);
        setParamRaw(ParamID::fbEnabled, 1.0f);
        setParamRaw(ParamID::fbAmount, 0.50f);
        setParamRaw(ParamID::fbDelay, 7.5f);
        setParamRaw(ParamID::fxFilterOn, 1.0f);
        setParamRaw(ParamID::fxFilterType, static_cast<float>(FilterFxType::CombPlus));
        setParamRaw(ParamID::fxFilterCutoff, 185.0f);
        setParamRaw(ParamID::fxFilterRes, 0.62f);
        setParamRaw(ParamID::fxFilterVar, 0.45f);
        setParamRaw(ParamID::fxFilterMix, 0.55f);
        setParamRaw(ParamID::fxOttOn, 1.0f);
        setParamRaw(ParamID::fxOttMix, 0.6f);
    });
}

void PresetManager::scanUserPresets() {
    presets = factoryPresets;
    auto folder = getUserPresetsFolder();
    juce::Array<juce::File> files;
    folder.findChildFiles(files, juce::File::findFiles, true, "*.ucomb;*.json");
    files.sort();

    for (const auto& f : files) {
        auto parsed = juce::JSON::parse(f);
        if (auto* root = parsed.getDynamicObject()) {
            PresetInfo info;
            info.name        = root->getProperty("name").toString();
            if (info.name.isEmpty()) info.name = f.getFileNameWithoutExtension();
            info.artist      = root->getProperty("artist").toString();
            if (info.artist.isEmpty()) info.artist = "User";
            info.description = root->getProperty("description").toString();
            auto rel = f.getParentDirectory().getRelativePathFrom(folder);
            info.location    = (rel == "." || rel.isEmpty()) ? "User" : ("User/" + rel);
            info.date        = root->getProperty("date").toString();
            if (info.date.isEmpty())
                info.date = f.getLastModificationTime().formatted("%Y-%m-%d");
            info.isFactory   = false;
            info.file        = f;
            presets.push_back(std::move(info));
        }
    }
}

bool PresetManager::loadPresetByIndex(int index) {
    if (index < 0 || index >= static_cast<int>(presets.size()))
        return false;
    const auto& info = presets[static_cast<size_t>(index)];
    juce::String json = info.isFactory ? info.jsonData : info.file.loadFileAsString();
    if (json.isEmpty()) return false;

    currentIndex = index;
    currentInfo  = info;
    if (restoreStateFromJson(json, true)) {
        currentInfo.location  = info.location;
        currentInfo.isFactory = info.isFactory;
        currentInfo.file      = info.file;
        pushUndoSnapshot();
        if (onPresetChanged) onPresetChanged();
        return true;
    }
    return false;
}

bool PresetManager::loadPresetByName(const juce::String& name) {
    for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
        if (presets[static_cast<size_t>(i)].name.equalsIgnoreCase(name))
            return loadPresetByIndex(i);
    }
    return false;
}

void PresetManager::loadNextPreset() {
    if (presets.empty()) return;
    loadPresetByIndex((currentIndex + 1) % static_cast<int>(presets.size()));
}

void PresetManager::loadPrevPreset() {
    if (presets.empty()) return;
    int next = currentIndex - 1;
    if (next < 0) next = static_cast<int>(presets.size()) - 1;
    loadPresetByIndex(next);
}

bool PresetManager::saveUserPreset(const juce::String& name, const juce::String& artist,
                                   const juce::String& desc, const juce::File& targetFile) {
    juce::String cleanName = name.trim();
    if (cleanName.isEmpty()) cleanName = "Untitled";

    currentInfo.name = cleanName;
    currentInfo.artist = artist.trim().isEmpty() ? "User" : artist.trim();
    currentInfo.description = desc.trim();
    currentInfo.date = juce::Time::getCurrentTime().formatted("%Y-%m-%d");
    currentInfo.isFactory = false;
    currentInfo.location = "User";

    juce::File file = targetFile;
    if (file == juce::File()) {
        juce::String safe = juce::File::createLegalFileName(cleanName);
        file = getUserPresetsFolder().getChildFile(safe + ".ucomb");
    }
    currentInfo.file = file;

    const juce::String json = serializeCurrentStateToJson();
    if (!file.replaceWithText(json))
        return false;

    scanUserPresets();
    for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
        if (presets[static_cast<size_t>(i)].file == file) {
            currentIndex = i;
            break;
        }
    }
    if (onPresetChanged) onPresetChanged();
    return true;
}

bool PresetManager::deleteUserPreset(int index) {
    if (index < 0 || index >= static_cast<int>(presets.size())) return false;
    if (presets[static_cast<size_t>(index)].isFactory) return false;
    presets[static_cast<size_t>(index)].file.deleteFile();
    scanUserPresets();
    currentIndex = juce::jlimit(0, std::max(0, static_cast<int>(presets.size()) - 1), currentIndex);
    if (onPresetChanged) onPresetChanged();
    return true;
}

void PresetManager::randomizePreset() {
    static std::mt19937 rng(std::random_device{}());
    auto randF = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto randI = [&](int lo, int hi)     { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    auto chance = [&](float p)           { return randF(0.0f, 1.0f) < p; };

    // Keep output gain safe and bypass off
    setParamRaw(ParamID::bypass, 0.0f);
    setParamRaw(ParamID::outputGain, 0.0f);

    // Side-band & general
    setParamRaw(ParamID::lowBypassOn, chance(0.75f) ? 1.0f : 0.0f);
    setParamRaw(ParamID::lowBypassFreq, randF(70.0f, 350.0f));
    setParamRaw(ParamID::highBypassOn, chance(0.20f) ? 1.0f : 0.0f);
    setParamRaw(ParamID::highBypassFreq, randF(5000.0f, 16000.0f));
    setParamRaw(ParamID::stretch, chance(0.45f) ? randF(10.0f, 480.0f) : 0.0f);
    setParamRaw(ParamID::stack, static_cast<float>(randI(1, 4)));
    setParamRaw(ParamID::wetGain, randF(-1.5f, 3.0f));
    setParamRaw(ParamID::mix, randF(0.65f, 1.0f));

    // Phaser core
    const bool useTempo = chance(0.4f);
    setParamRaw(ParamID::phaserRateMode, useTempo ? 1.0f : 0.0f);
    setParamRaw(ParamID::phaserRateHz, randF(-6.0f, 6.0f));
    setParamRaw(ParamID::phaserRateSync, static_cast<float>(randI(4, 17)));
    setParamRaw(ParamID::phaserPhase, randF(0.0f, 1.0f));
    setParamRaw(ParamID::phaserDelay, randF(-5.5f, 5.5f));
    setParamRaw(ParamID::widthFreq, 80.0f * std::pow(100.0f, randF(0.0f, 1.0f)));
    setParamRaw(ParamID::widthPinch, randF(0.15f, 0.85f));
    setParamRaw(ParamID::widthAmount, static_cast<float>(randI(2, 24)));

    // Feedback
    const bool fbOn = chance(0.65f);
    setParamRaw(ParamID::fbEnabled, fbOn ? 1.0f : 0.0f);
    setParamRaw(ParamID::fbAmount, randF(0.18f, 0.68f));
    setParamRaw(ParamID::fbDelay, 0.5f * std::pow(40.0f, randF(0.0f, 1.0f)));
    setParamRaw(ParamID::fbPolarity, static_cast<float>(randI(0, 1)));
    setParamRaw(ParamID::clipperEnabled, 1.0f);
    setParamRaw(ParamID::clipperThresh, 0.0f);
    setParamRaw(ParamID::dcFilterEnabled, 1.0f);

    // FX modules (enable 1..3 musically)
    setParamRaw(ParamID::fxFilterOn, chance(0.55f) ? 1.0f : 0.0f);
    setParamRaw(ParamID::fxFilterType, static_cast<float>(randI(0, static_cast<int>(FilterFxType::Count) - 1)));
    setParamRaw(ParamID::fxFilterCutoff, 150.0f * std::pow(40.0f, randF(0.0f, 1.0f)));
    setParamRaw(ParamID::fxFilterRes, randF(0.15f, 0.68f));
    setParamRaw(ParamID::fxFilterVar, randF(0.0f, 0.85f));
    setParamRaw(ParamID::fxFilterMix, randF(0.5f, 1.0f));

    setParamRaw(ParamID::fxDistortOn, chance(0.45f) ? 1.0f : 0.0f);
    setParamRaw(ParamID::fxDistortType, static_cast<float>(randI(0, static_cast<int>(DistortFxType::Count) - 1)));
    setParamRaw(ParamID::fxDistortDrive, randF(0.15f, 0.60f));
    setParamRaw(ParamID::fxDistortOut, 0.0f);
    setParamRaw(ParamID::fxDistortMix, randF(0.35f, 0.9f));

    setParamRaw(ParamID::fxOttOn, chance(0.60f) ? 1.0f : 0.0f);
    setParamRaw(ParamID::fxOttDrive, randF(-2.0f, 6.0f));
    setParamRaw(ParamID::fxOttUp, randF(0.6f, 1.3f));
    setParamRaw(ParamID::fxOttDown, randF(0.7f, 1.3f));
    setParamRaw(ParamID::fxOttTime, randF(0.4f, 1.8f));
    setParamRaw(ParamID::fxOttStack, static_cast<float>(randI(1, 2)));
    setParamRaw(ParamID::fxOttMix, randF(0.35f, 0.85f));

    setParamRaw(ParamID::fxEqOn, chance(0.35f) ? 1.0f : 0.0f);
    setParamRaw(ParamID::fxEqLoGain, randF(-6.0f, 6.0f));
    setParamRaw(ParamID::fxEqHiGain, randF(-4.0f, 6.0f));

    // Smart LFO assignment & curated shapes
    modMatrix.clearAll();
    modMatrix.resetMacroNames();
    const std::array<LFOCurvePreset, 7> shapes = {
        LFOCurvePreset::Sine, LFOCurvePreset::Triangle, LFOCurvePreset::HalfSine,
        LFOCurvePreset::Pluck, LFOCurvePreset::RampDown, LFOCurvePreset::DoublePeak, LFOCurvePreset::Bump
    };
    const std::array<ModDest, 9> musicalTargets = {
        ModDest::WidthFreq, ModDest::WidthPinch, ModDest::PhaserDelay,
        ModDest::PhaserRate, ModDest::Stretch, ModDest::FbDelay,
        ModDest::FxFilterCutoff, ModDest::FxFilterVar, ModDest::FbAmount
    };

    const int numRoutes = randI(2, 5);
    for (int i = 0; i < 4; ++i) {
        lfos[static_cast<size_t>(i)].setPoints(makeLFOCurvePreset(shapes[static_cast<size_t>(randI(0, 6))]));
        setParamRaw(ParamID::lfoRateMode[i], chance(0.5f) ? 1.0f : 0.0f);
        setParamRaw(ParamID::lfoRateHz[i], 0.15f * std::pow(25.0f, randF(0.0f, 1.0f)));
        setParamRaw(ParamID::lfoRateSync[i], static_cast<float>(randI(3, 7)));
        setParamRaw(ParamID::lfoSmooth[i], randF(0.02f, 0.25f));
    }
    for (int r = 0; r < numRoutes; ++r) {
        auto src = static_cast<ModSource>(static_cast<int>(ModSource::LFO1) + randI(0, 3));
        auto dst = musicalTargets[static_cast<size_t>(randI(0, static_cast<int>(musicalTargets.size()) - 1))];
        float amt = randF(0.12f, 0.45f) * (chance(0.5f) ? 1.0f : -1.0f);
        modMatrix.setAmount(src, dst, amt);
    }

    // Also wire Macro 1 & 2 to something expressive
    modMatrix.setMacroName(0, "Morph");
    modMatrix.setMacroName(1, "Chaos");
    modMatrix.setAmount(ModSource::Macro1, ModDest::WidthFreq, randF(0.25f, 0.55f));
    modMatrix.setAmount(ModSource::Macro2, ModDest::FbAmount, randF(0.25f, 0.50f));

    currentInfo.name = "Randomized";
    currentInfo.artist = "Smart Random";
    currentInfo.description = "Generated patch with smart LFO modulation";
    currentInfo.location = "Unsaved";
    currentInfo.date = juce::Time::getCurrentTime().formatted("%Y-%m-%d");
    currentInfo.isFactory = false;

    pushUndoSnapshot();
    if (onPresetChanged) onPresetChanged();
}

void PresetManager::pushUndoSnapshot() {
    if (restoringUndo) return;
    const juce::String snap = serializeCurrentStateToJson();
    if (undoPos >= 0 && undoPos < static_cast<int>(undoStack.size()) && undoStack[static_cast<size_t>(undoPos)] == snap)
        return;

    if (undoPos + 1 < static_cast<int>(undoStack.size()))
        undoStack.erase(undoStack.begin() + undoPos + 1, undoStack.end());

    undoStack.push_back(snap);
    if (undoStack.size() > 40)
        undoStack.erase(undoStack.begin());
    undoPos = static_cast<int>(undoStack.size()) - 1;
}

void PresetManager::undo() {
    if (!canUndo()) return;
    restoringUndo = true;
    --undoPos;
    restoreStateFromJson(undoStack[static_cast<size_t>(undoPos)], false);
    restoringUndo = false;
}

void PresetManager::redo() {
    if (!canRedo()) return;
    restoringUndo = true;
    ++undoPos;
    restoreStateFromJson(undoStack[static_cast<size_t>(undoPos)], false);
    restoringUndo = false;
}

} // namespace ultracomb
