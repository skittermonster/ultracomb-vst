#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <string_view>

namespace ultracomb {

// All continuous & discrete parameter IDs
namespace ParamID {
    // Global / Header
    inline constexpr const char* bypass            = "bypass";
    inline constexpr const char* outputGain        = "output_gain";
    inline constexpr const char* macro1            = "macro_1";
    inline constexpr const char* macro2            = "macro_2";
    inline constexpr const char* macro3            = "macro_3";
    inline constexpr const char* macro4            = "macro_4";

    // Visualizer / Band-split & General Ultracomb
    inline constexpr const char* lowBypassOn       = "low_bypass_on";
    inline constexpr const char* lowBypassFreq     = "low_bypass_freq";
    inline constexpr const char* lowBypassFx       = "low_bypass_fx";
    inline constexpr const char* highBypassOn      = "high_bypass_on";
    inline constexpr const char* highBypassFreq    = "high_bypass_freq";
    inline constexpr const char* highBypassFx      = "high_bypass_fx";
    inline constexpr const char* stretch           = "stretch";
    inline constexpr const char* stack             = "stack";
    inline constexpr const char* wetGain           = "wet_gain";
    inline constexpr const char* mix               = "mix";

    // Main Phaser Controls
    inline constexpr const char* phaserRateMode    = "phaser_rate_mode";     // 0=Hz, 1=Tempo, 2=Dotted, 3=Triplet, 4=Freeze
    inline constexpr const char* phaserTrigMode    = "phaser_trig_mode";     // 0=Sync, 1=Retrigger, 2=Envelope
    inline constexpr const char* phaserRateHz      = "phaser_rate_hz";       // -50..+50 Hz
    inline constexpr const char* phaserRateSync    = "phaser_rate_sync";     // index into bipolar tempo divisions
    inline constexpr const char* phaserPhase       = "phaser_phase";         // 0..1 (0..360 deg)
    inline constexpr const char* phaserDelay       = "phaser_delay";         // -20..+20 ms
    inline constexpr const char* widthFreq         = "width_freq";           // 20..20000 Hz
    inline constexpr const char* widthPinch        = "width_pinch";          // 0..1
    inline constexpr const char* widthAmount       = "width_amount";         // 0..32 (continuous for fractional shift-drag!)

    // Main Feedback & Utility Controls
    inline constexpr const char* fbEnabled         = "fb_enabled";
    inline constexpr const char* fbAmount          = "fb_amount";            // 0..1
    inline constexpr const char* fbDelay           = "fb_delay";             // 0.1..50 ms
    inline constexpr const char* fbPolarity        = "fb_polarity";          // 0=+, 1=-
    inline constexpr const char* clipperEnabled    = "clipper_enabled";
    inline constexpr const char* clipperThresh     = "clipper_thresh";       // -24..+6 dB
    inline constexpr const char* dcFilterEnabled   = "dc_filter_enabled";

    // LFO 1..4 parameters (helpers below)
    inline constexpr const char* lfoRateMode[4]    = { "lfo1_rate_mode", "lfo2_rate_mode", "lfo3_rate_mode", "lfo4_rate_mode" };
    inline constexpr const char* lfoTrigMode[4]    = { "lfo1_trig_mode", "lfo2_trig_mode", "lfo3_trig_mode", "lfo4_trig_mode" };
    inline constexpr const char* lfoRateHz[4]      = { "lfo1_rate_hz",   "lfo2_rate_hz",   "lfo3_rate_hz",   "lfo4_rate_hz"   };
    inline constexpr const char* lfoRateSync[4]    = { "lfo1_rate_sync", "lfo2_rate_sync", "lfo3_rate_sync", "lfo4_rate_sync" };
    inline constexpr const char* lfoOffset[4]      = { "lfo1_offset",    "lfo2_offset",    "lfo3_offset",    "lfo4_offset"    };
    inline constexpr const char* lfoSmooth[4]      = { "lfo1_smooth",    "lfo2_smooth",    "lfo3_smooth",    "lfo4_smooth"    };

    // FX: Filter
    inline constexpr const char* fxFilterOn        = "fx_filter_on";
    inline constexpr const char* fxFilterType      = "fx_filter_type";
    inline constexpr const char* fxFilterCutoff    = "fx_filter_cutoff";
    inline constexpr const char* fxFilterRes       = "fx_filter_res";
    inline constexpr const char* fxFilterVar       = "fx_filter_var";
    inline constexpr const char* fxFilterMix       = "fx_filter_mix";

    // FX: Distort
    inline constexpr const char* fxDistortOn       = "fx_distort_on";
    inline constexpr const char* fxDistortType     = "fx_distort_type";
    inline constexpr const char* fxDistortDrive    = "fx_distort_drive";
    inline constexpr const char* fxDistortOut      = "fx_distort_out";
    inline constexpr const char* fxDistortMix      = "fx_distort_mix";

    // FX: OTT
    inline constexpr const char* fxOttOn           = "fx_ott_on";
    inline constexpr const char* fxOttLowGain      = "fx_ott_low_gain";
    inline constexpr const char* fxOttMidGain      = "fx_ott_mid_gain";
    inline constexpr const char* fxOttHighGain     = "fx_ott_high_gain";
    inline constexpr const char* fxOttDrive        = "fx_ott_drive";
    inline constexpr const char* fxOttUp           = "fx_ott_up";
    inline constexpr const char* fxOttDown         = "fx_ott_down";
    inline constexpr const char* fxOttTime         = "fx_ott_time";
    inline constexpr const char* fxOttStack        = "fx_ott_stack";
    inline constexpr const char* fxOttMix          = "fx_ott_mix";

    // FX: EQ (2 bands: Lo & Hi)
    inline constexpr const char* fxEqOn            = "fx_eq_on";
    inline constexpr const char* fxEqLoType        = "fx_eq_lo_type";
    inline constexpr const char* fxEqLoCutoff      = "fx_eq_lo_cutoff";
    inline constexpr const char* fxEqLoQ           = "fx_eq_lo_q";
    inline constexpr const char* fxEqLoGain        = "fx_eq_lo_gain";
    inline constexpr const char* fxEqHiType        = "fx_eq_hi_type";
    inline constexpr const char* fxEqHiCutoff      = "fx_eq_hi_cutoff";
    inline constexpr const char* fxEqHiQ           = "fx_eq_hi_q";
    inline constexpr const char* fxEqHiGain        = "fx_eq_hi_gain";

    // Settings / Trigger
    inline constexpr const char* trigLock          = "trig_lock";
    inline constexpr const char* trigSource        = "trig_source";       // 0=Audio, 1=MIDI
    inline constexpr const char* trigAudioGain     = "trig_audio_gain";   // -24..+36 dB
    inline constexpr const char* trigAudioAttack   = "trig_audio_attack"; // 0.5..100 ms
    inline constexpr const char* trigAudioRelease  = "trig_audio_release";// 10..1000 ms
    inline constexpr const char* trigAudioThresh   = "trig_audio_thresh"; // 0.01..1.0
}

// Modulatable destination indices (fast integer-indexed modulation lookup in audio thread!)
enum class ModDest : int {
    OutputGain = 0,
    Macro1, Macro2, Macro3, Macro4,
    LowBypassFreq, HighBypassFreq,
    Stretch, WetGain, Mix,
    PhaserRate, PhaserPhase, PhaserDelay,
    WidthFreq, WidthPinch, WidthAmount,
    FbAmount, FbDelay, ClipperThresh,
    Lfo1Rate, Lfo2Rate, Lfo3Rate, Lfo4Rate,
    FxFilterCutoff, FxFilterRes, FxFilterVar, FxFilterMix,
    FxDistortDrive, FxDistortOut, FxDistortMix,
    FxOttDrive, FxOttUp, FxOttDown, FxOttTime, FxOttMix,
    FxEqLoCutoff, FxEqLoQ, FxEqLoGain,
    FxEqHiCutoff, FxEqHiQ, FxEqHiGain,
    Count
};

inline constexpr int kNumModDests = static_cast<int>(ModDest::Count);

// Modulation source indices: 0..3 = Macro 1..4, 4..7 = LFO 1..4
enum class ModSource : int {
    Macro1 = 0, Macro2 = 1, Macro3 = 2, Macro4 = 3,
    LFO1 = 4, LFO2 = 5, LFO3 = 6, LFO4 = 7,
    Count = 8
};

inline constexpr int kNumModSources = 8;

enum class RateMode : int {
    Hertz = 0,
    Tempo = 1,
    TempoDotted = 2,
    TempoTriplet = 3,
    Freeze = 4
};

enum class TriggerMode : int {
    Sync = 0,
    Retrigger = 1,
    Envelope = 2
};

enum class FilterFxType : int {
    LBH12 = 0,
    LBH24,
    LBH48,
    Scream,
    Bandreject,
    CombPlus,
    CombMinus,
    PhaserPlus,
    PhaserMinus,
    Count
};

enum class DistortFxType : int {
    SoftClip = 0,
    Tube,
    HardClip,
    Diode,
    WaveFolder,
    Beef,
    Scrimbly,
    Count
};

enum class EqBandType : int {
    Cut12 = 0,
    Cut24,
    Shelf,
    Bell,
    Count
};

enum class FxModuleId : int {
    Filter = 0,
    Distort = 1,
    OTT = 2,
    EQ = 3,
    Count = 4
};

// Tempo sync divisions (in cycles per beat, where 1/4 note = 1 beat -> 1/1 bar = 4 beats -> 0.25 cycles/beat)
// Positive divisions for LFOs: index 0..14 -> 8/1 .. 1/64
struct TempoDiv {
    const char* label;
    double beatsPerCycle; // how many quarter-note beats per 1 full cycle
};

inline constexpr TempoDiv kLfoTempoDivs[15] = {
    { "8/1",  32.0 },
    { "4/1",  16.0 },
    { "2/1",  8.0  },
    { "1/1",  4.0  },
    { "1/2",  2.0  },
    { "1/4",  1.0  },
    { "1/8",  0.5  },
    { "1/16", 0.25 },
    { "1/32", 0.125 },
    { "1/64", 0.0625 },
    { "3/1",  12.0 },
    { "3/2",  6.0  },
    { "3/4",  3.0  },
    { "3/8",  1.5  },
    { "3/16", 0.75 }
};

// Standard ordered divisions for clean scrubbing (slowest to fastest)
inline constexpr TempoDiv kOrderedTempoDivs[10] = {
    { "8/1",  32.0   },
    { "4/1",  16.0   },
    { "2/1",  8.0    },
    { "1/1",  4.0    },
    { "1/2",  2.0    },
    { "1/4",  1.0    },
    { "1/8",  0.5    },
    { "1/16", 0.25   },
    { "1/32", 0.125  },
    { "1/64", 0.0625 }
};

// Bipolar tempo divisions for Phaser Rate:
// index 0..9 = negative (-1/64 .. -8/1), index 10 = Freeze (0), index 11..20 = positive (+8/1 .. +1/64)
// Wait: let's order smoothly monotonically in frequency from -1/64 (fastest negative) through -8/1, Freeze (0), +8/1 up to +1/64 (fastest positive)!
inline constexpr int kPhaserSyncCount = 21;
inline constexpr int kPhaserSyncFreezeIdx = 10;

inline double phaserSyncIndexToCyclesPerBeat(int idx, RateMode mode) {
    if (idx == kPhaserSyncFreezeIdx || mode == RateMode::Freeze)
        return 0.0;
    double mult = 1.0;
    if (mode == RateMode::TempoDotted)  mult = 1.5;          // dotted = 1.5x longer cycle
    if (mode == RateMode::TempoTriplet) mult = 2.0 / 3.0;    // triplet = 2/3x cycle
    if (idx < kPhaserSyncFreezeIdx) {
        // 0 -> -1/64 (div index 9), 9 -> -8/1 (div index 0)
        int divIdx = 9 - idx;
        return -1.0 / (kOrderedTempoDivs[divIdx].beatsPerCycle * mult);
    } else {
        // 11 -> +8/1 (div index 0), 20 -> +1/64 (div index 9)
        int divIdx = idx - 11;
        return 1.0 / (kOrderedTempoDivs[divIdx].beatsPerCycle * mult);
    }
}

inline juce::String phaserSyncIndexToString(int idx) {
    if (idx == kPhaserSyncFreezeIdx) return "Freeze";
    if (idx < kPhaserSyncFreezeIdx) {
        int divIdx = 9 - idx;
        return juce::String("-") + kOrderedTempoDivs[divIdx].label;
    } else {
        int divIdx = idx - 11;
        return juce::String(kOrderedTempoDivs[divIdx].label);
    }
}

inline double lfoSyncIndexToCyclesPerBeat(int idx, RateMode mode) {
    idx = juce::jlimit(0, 9, idx);
    double mult = 1.0;
    if (mode == RateMode::TempoDotted)  mult = 1.5;
    if (mode == RateMode::TempoTriplet) mult = 2.0 / 3.0;
    return 1.0 / (kOrderedTempoDivs[idx].beatsPerCycle * mult);
}

inline const char* modDestToParamID(ModDest d) {
    switch (d) {
        case ModDest::OutputGain:      return ParamID::outputGain;
        case ModDest::Macro1:          return ParamID::macro1;
        case ModDest::Macro2:          return ParamID::macro2;
        case ModDest::Macro3:          return ParamID::macro3;
        case ModDest::Macro4:          return ParamID::macro4;
        case ModDest::LowBypassFreq:   return ParamID::lowBypassFreq;
        case ModDest::HighBypassFreq:  return ParamID::highBypassFreq;
        case ModDest::Stretch:         return ParamID::stretch;
        case ModDest::WetGain:         return ParamID::wetGain;
        case ModDest::Mix:             return ParamID::mix;
        case ModDest::PhaserRate:      return ParamID::phaserRateHz;
        case ModDest::PhaserPhase:     return ParamID::phaserPhase;
        case ModDest::PhaserDelay:     return ParamID::phaserDelay;
        case ModDest::WidthFreq:       return ParamID::widthFreq;
        case ModDest::WidthPinch:      return ParamID::widthPinch;
        case ModDest::WidthAmount:     return ParamID::widthAmount;
        case ModDest::FbAmount:        return ParamID::fbAmount;
        case ModDest::FbDelay:         return ParamID::fbDelay;
        case ModDest::ClipperThresh:   return ParamID::clipperThresh;
        case ModDest::Lfo1Rate:        return ParamID::lfoRateHz[0];
        case ModDest::Lfo2Rate:        return ParamID::lfoRateHz[1];
        case ModDest::Lfo3Rate:        return ParamID::lfoRateHz[2];
        case ModDest::Lfo4Rate:        return ParamID::lfoRateHz[3];
        case ModDest::FxFilterCutoff:  return ParamID::fxFilterCutoff;
        case ModDest::FxFilterRes:     return ParamID::fxFilterRes;
        case ModDest::FxFilterVar:     return ParamID::fxFilterVar;
        case ModDest::FxFilterMix:     return ParamID::fxFilterMix;
        case ModDest::FxDistortDrive:  return ParamID::fxDistortDrive;
        case ModDest::FxDistortOut:    return ParamID::fxDistortOut;
        case ModDest::FxDistortMix:    return ParamID::fxDistortMix;
        case ModDest::FxOttDrive:      return ParamID::fxOttDrive;
        case ModDest::FxOttUp:         return ParamID::fxOttUp;
        case ModDest::FxOttDown:       return ParamID::fxOttDown;
        case ModDest::FxOttTime:       return ParamID::fxOttTime;
        case ModDest::FxOttMix:        return ParamID::fxOttMix;
        case ModDest::FxEqLoCutoff:    return ParamID::fxEqLoCutoff;
        case ModDest::FxEqLoQ:         return ParamID::fxEqLoQ;
        case ModDest::FxEqLoGain:      return ParamID::fxEqLoGain;
        case ModDest::FxEqHiCutoff:    return ParamID::fxEqHiCutoff;
        case ModDest::FxEqHiQ:         return ParamID::fxEqHiQ;
        case ModDest::FxEqHiGain:      return ParamID::fxEqHiGain;
        default:                       return "";
    }
}

inline const char* modDestDisplayName(ModDest d) {
    switch (d) {
        case ModDest::OutputGain:      return "Output Gain";
        case ModDest::Macro1:          return "Macro 1";
        case ModDest::Macro2:          return "Macro 2";
        case ModDest::Macro3:          return "Macro 3";
        case ModDest::Macro4:          return "Macro 4";
        case ModDest::LowBypassFreq:   return "Low Cut";
        case ModDest::HighBypassFreq:  return "High Cut";
        case ModDest::Stretch:         return "Stretch";
        case ModDest::WetGain:         return "Wet Gain";
        case ModDest::Mix:             return "Mix";
        case ModDest::PhaserRate:      return "Rate";
        case ModDest::PhaserPhase:     return "Phase";
        case ModDest::PhaserDelay:     return "Delay";
        case ModDest::WidthFreq:       return "Width Freq";
        case ModDest::WidthPinch:      return "Width Pinch";
        case ModDest::WidthAmount:     return "Width Amount";
        case ModDest::FbAmount:        return "Feedback";
        case ModDest::FbDelay:         return "FB Delay";
        case ModDest::ClipperThresh:   return "Clipper";
        case ModDest::Lfo1Rate:        return "LFO 1 Rate";
        case ModDest::Lfo2Rate:        return "LFO 2 Rate";
        case ModDest::Lfo3Rate:        return "LFO 3 Rate";
        case ModDest::Lfo4Rate:        return "LFO 4 Rate";
        case ModDest::FxFilterCutoff:  return "Filter Cutoff";
        case ModDest::FxFilterRes:     return "Filter Res";
        case ModDest::FxFilterVar:     return "Filter Var";
        case ModDest::FxFilterMix:     return "Filter Mix";
        case ModDest::FxDistortDrive:  return "Distort Drive";
        case ModDest::FxDistortOut:    return "Distort Out";
        case ModDest::FxDistortMix:    return "Distort Mix";
        case ModDest::FxOttDrive:      return "OTT Drive";
        case ModDest::FxOttUp:         return "OTT Up";
        case ModDest::FxOttDown:       return "OTT Down";
        case ModDest::FxOttTime:       return "OTT Time";
        case ModDest::FxOttMix:        return "OTT Mix";
        case ModDest::FxEqLoCutoff:    return "EQ Lo Cutoff";
        case ModDest::FxEqLoQ:         return "EQ Lo Q";
        case ModDest::FxEqLoGain:      return "EQ Lo Gain";
        case ModDest::FxEqHiCutoff:    return "EQ Hi Cutoff";
        case ModDest::FxEqHiQ:         return "EQ Hi Q";
        case ModDest::FxEqHiGain:      return "EQ Hi Gain";
        default:                       return "Param";
    }
}

inline const char* filterFxTypeName(FilterFxType t) {
    switch (t) {
        case FilterFxType::LBH12:       return "L/B/H 12";
        case FilterFxType::LBH24:       return "L/B/H 24";
        case FilterFxType::LBH48:       return "L/B/H 48";
        case FilterFxType::Scream:      return "Scream";
        case FilterFxType::Bandreject:  return "Bandreject";
        case FilterFxType::CombPlus:    return "Comb+";
        case FilterFxType::CombMinus:   return "Comb-";
        case FilterFxType::PhaserPlus:  return "Phaser+";
        case FilterFxType::PhaserMinus: return "Phaser-";
        default:                        return "L/B/H 12";
    }
}

inline const char* filterFxVarLabel(FilterFxType t) {
    switch (t) {
        case FilterFxType::LBH12:
        case FilterFxType::LBH24:
        case FilterFxType::LBH48:       return "Morph";
        case FilterFxType::Scream:      return "Scream";
        case FilterFxType::Bandreject:  return "Width";
        case FilterFxType::CombPlus:
        case FilterFxType::CombMinus:   return "Damp";
        case FilterFxType::PhaserPlus:
        case FilterFxType::PhaserMinus: return "Spread";
        default:                        return "Var";
    }
}

inline const char* distortFxTypeName(DistortFxType t) {
    switch (t) {
        case DistortFxType::SoftClip:   return "Soft Clip";
        case DistortFxType::Tube:       return "Tube";
        case DistortFxType::HardClip:   return "Hard Clip";
        case DistortFxType::Diode:      return "Diode";
        case DistortFxType::WaveFolder: return "Wave Folder";
        case DistortFxType::Beef:       return "Beef";
        case DistortFxType::Scrimbly:   return "Scrimbly";
        default:                        return "Soft Clip";
    }
}

inline const char* fxModuleName(FxModuleId id) {
    switch (id) {
        case FxModuleId::Filter:  return "FILTER";
        case FxModuleId::Distort: return "DISTORT";
        case FxModuleId::OTT:     return "OTT";
        case FxModuleId::EQ:      return "EQ";
        default:                  return "FX";
    }
}

// Create the complete APVTS parameter layout
inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using API = juce::AudioParameterInt;
    using NR  = juce::NormalisableRange<float>;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    auto makeFreqRange = [](float lo = 20.0f, float hi = 20000.0f) {
        NR r(lo, hi,
             [lo, hi](float s, float e, float n) {
                 return lo * std::pow(hi / lo, n);
             },
             [lo, hi](float s, float e, float v) {
                 return std::log(juce::jlimit(lo, hi, v) / lo) / std::log(hi / lo);
             });
        return r;
    };

    // Global
    p.push_back(std::make_unique<APB>(ParamID::bypass, "Bypass", false));
    p.push_back(std::make_unique<APF>(ParamID::outputGain, "Output Gain", NR(-24.0f, 12.0f, 0.01f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::macro1, "Macro 1", NR(0.0f, 1.0f, 0.0001f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::macro2, "Macro 2", NR(0.0f, 1.0f, 0.0001f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::macro3, "Macro 3", NR(0.0f, 1.0f, 0.0001f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::macro4, "Macro 4", NR(0.0f, 1.0f, 0.0001f), 0.0f));

    // Side-band bypass & general
    p.push_back(std::make_unique<APB>(ParamID::lowBypassOn, "Low Bypass", true));
    p.push_back(std::make_unique<APF>(ParamID::lowBypassFreq, "Low Bypass Freq", makeFreqRange(20.0f, 20000.0f), 180.0f));
    p.push_back(std::make_unique<APB>(ParamID::lowBypassFx, "Low Bypass FX", false));
    p.push_back(std::make_unique<APB>(ParamID::highBypassOn, "High Bypass", false));
    p.push_back(std::make_unique<APF>(ParamID::highBypassFreq, "High Bypass Freq", makeFreqRange(20.0f, 20000.0f), 20000.0f));
    p.push_back(std::make_unique<APB>(ParamID::highBypassFx, "High Bypass FX", false));

    NR stretchRange(0.0f, 1000.0f, 0.1f, 0.5f);
    p.push_back(std::make_unique<APF>(ParamID::stretch, "Stretch", stretchRange, 0.0f));
    p.push_back(std::make_unique<API>(ParamID::stack, "Stack", 0, 4, 1));
    p.push_back(std::make_unique<APF>(ParamID::wetGain, "Wet Gain", NR(-24.0f, 24.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::mix, "Mix", NR(0.0f, 1.0f, 0.0001f), 1.0f));

    // Phaser
    p.push_back(std::make_unique<APC>(ParamID::phaserRateMode, "Phaser Rate Mode",
        juce::StringArray{ "Hertz", "Tempo", "Tempo Dotted", "Tempo Triplet", "Freeze" }, 0));
    p.push_back(std::make_unique<APC>(ParamID::phaserTrigMode, "Phaser Trigger Mode",
        juce::StringArray{ "Sync", "Retrigger", "Envelope" }, 0));

    // Symmetric cubic range for Phaser Rate Hz (-50..+50 Hz, fine precision around 0 Hz!)
    NR phaserHzRange(-50.0f, 50.0f,
        [](float, float, float n) {
            float s = n * 2.0f - 1.0f;
            return 50.0f * s * s * s;
        },
        [](float, float, float v) {
            float c = juce::jlimit(-50.0f, 50.0f, v) / 50.0f;
            float s = std::cbrt(c);
            return juce::jlimit(0.0f, 1.0f, (s + 1.0f) * 0.5f);
        });
    p.push_back(std::make_unique<APF>(ParamID::phaserRateHz, "Phaser Rate", phaserHzRange, 0.5f));
    p.push_back(std::make_unique<API>(ParamID::phaserRateSync, "Phaser Rate Sync", 0, kPhaserSyncCount - 1, 14)); // +1/2 default
    p.push_back(std::make_unique<APF>(ParamID::phaserPhase, "Phase", NR(0.0f, 1.0f, 0.0001f), 0.0f));

    // Symmetric cubic range for Phaser Delay (-20..+20 ms, surgical around 0..3ms!)
    NR phaserDelayRange(-20.0f, 20.0f,
        [](float, float, float n) {
            float s = n * 2.0f - 1.0f;
            return 20.0f * s * s * s;
        },
        [](float, float, float v) {
            float c = juce::jlimit(-20.0f, 20.0f, v) / 20.0f;
            float s = std::cbrt(c);
            return juce::jlimit(0.0f, 1.0f, (s + 1.0f) * 0.5f);
        });
    p.push_back(std::make_unique<APF>(ParamID::phaserDelay, "Delay", phaserDelayRange, 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::widthFreq, "Width Freq", makeFreqRange(20.0f, 20000.0f), 800.0f));
    p.push_back(std::make_unique<APF>(ParamID::widthPinch, "Width Pinch", NR(0.0f, 1.0f, 0.0001f), 0.45f));
    p.push_back(std::make_unique<APF>(ParamID::widthAmount, "Width Amount", NR(0.0f, 32.0f, 0.01f), 8.0f));

    // Feedback & Utility
    p.push_back(std::make_unique<APB>(ParamID::fbEnabled, "Feedback On", false));
    p.push_back(std::make_unique<APF>(ParamID::fbAmount, "Feedback Amount", NR(0.0f, 1.0f, 0.0001f), 0.35f));
    p.push_back(std::make_unique<APF>(ParamID::fbDelay, "Feedback Delay", makeFreqRange(0.1f, 50.0f), 2.5f));
    p.push_back(std::make_unique<API>(ParamID::fbPolarity, "Feedback Polarity", 0, 1, 0));
    p.push_back(std::make_unique<APB>(ParamID::clipperEnabled, "Clipper On", true));
    p.push_back(std::make_unique<APF>(ParamID::clipperThresh, "Clipper Threshold", NR(-24.0f, 6.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APB>(ParamID::dcFilterEnabled, "DC Filter", true));

    // 4 LFOs
    NR lfoHzRange(0.01f, 50.0f,
        [](float, float, float n) { return 0.01f * std::pow(5000.0f, n); },
        [](float, float, float v) { return std::log(juce::jlimit(0.01f, 50.0f, v) / 0.01f) / std::log(5000.0f); });

    for (int i = 0; i < 4; ++i) {
        juce::String pfx = "LFO " + juce::String(i + 1) + " ";
        p.push_back(std::make_unique<APC>(ParamID::lfoRateMode[i], pfx + "Rate Mode",
            juce::StringArray{ "Hertz", "Tempo", "Tempo Dotted", "Tempo Triplet" }, 0));
        p.push_back(std::make_unique<APC>(ParamID::lfoTrigMode[i], pfx + "Trigger Mode",
            juce::StringArray{ "Sync", "Retrigger", "Envelope" }, 0));
        p.push_back(std::make_unique<APF>(ParamID::lfoRateHz[i], pfx + "Rate", lfoHzRange, 0.25f));
        p.push_back(std::make_unique<API>(ParamID::lfoRateSync[i], pfx + "Rate Sync", 0, 9, 4)); // 1/2
        p.push_back(std::make_unique<APF>(ParamID::lfoOffset[i], pfx + "Offset", NR(0.0f, 1.0f, 0.0001f), 0.0f));
        p.push_back(std::make_unique<APF>(ParamID::lfoSmooth[i], pfx + "Smooth", NR(0.0f, 1.0f, 0.0001f), 0.05f));
    }

    // FX: Filter
    p.push_back(std::make_unique<APB>(ParamID::fxFilterOn, "Filter On", false));
    p.push_back(std::make_unique<APC>(ParamID::fxFilterType, "Filter Type",
        juce::StringArray{ "L/B/H 12", "L/B/H 24", "L/B/H 48", "Scream", "Bandreject", "Comb+", "Comb-", "Phaser+", "Phaser-" }, 0));
    p.push_back(std::make_unique<APF>(ParamID::fxFilterCutoff, "Filter Cutoff", makeFreqRange(20.0f, 20000.0f), 1200.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxFilterRes, "Filter Res", NR(0.0f, 1.0f, 0.0001f), 0.25f));
    p.push_back(std::make_unique<APF>(ParamID::fxFilterVar, "Filter Var", NR(0.0f, 1.0f, 0.0001f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxFilterMix, "Filter Mix", NR(0.0f, 1.0f, 0.0001f), 1.0f));

    // FX: Distort
    p.push_back(std::make_unique<APB>(ParamID::fxDistortOn, "Distort On", false));
    p.push_back(std::make_unique<APC>(ParamID::fxDistortType, "Distort Type",
        juce::StringArray{ "Soft Clip", "Tube", "Hard Clip", "Diode", "Wave Folder", "Beef", "Scrimbly" }, 0));
    p.push_back(std::make_unique<APF>(ParamID::fxDistortDrive, "Distort Drive", NR(0.0f, 1.0f, 0.0001f), 0.35f));
    p.push_back(std::make_unique<APF>(ParamID::fxDistortOut, "Distort Out", NR(-24.0f, 12.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxDistortMix, "Distort Mix", NR(0.0f, 1.0f, 0.0001f), 1.0f));

    // FX: OTT
    p.push_back(std::make_unique<APB>(ParamID::fxOttOn, "OTT On", false));
    p.push_back(std::make_unique<APF>(ParamID::fxOttLowGain, "OTT Low Thresh", NR(-18.0f, 18.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxOttMidGain, "OTT Mid Thresh", NR(-18.0f, 18.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxOttHighGain, "OTT High Thresh", NR(-18.0f, 18.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxOttDrive, "OTT Drive", NR(-12.0f, 24.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxOttUp, "OTT Up", NR(0.0f, 2.0f, 0.001f), 1.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxOttDown, "OTT Down", NR(0.0f, 2.0f, 0.001f), 1.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxOttTime, "OTT Time", NR(0.1f, 4.0f, 0.001f), 1.0f));
    p.push_back(std::make_unique<API>(ParamID::fxOttStack, "OTT Stack", 1, 3, 1));
    p.push_back(std::make_unique<APF>(ParamID::fxOttMix, "OTT Mix", NR(0.0f, 1.0f, 0.0001f), 0.65f));

    // FX: EQ
    p.push_back(std::make_unique<APB>(ParamID::fxEqOn, "EQ On", false));
    p.push_back(std::make_unique<APC>(ParamID::fxEqLoType, "EQ Lo Type",
        juce::StringArray{ "Cut 12", "Cut 24", "Shelf", "Bell" }, 3)); // Bell
    p.push_back(std::make_unique<APF>(ParamID::fxEqLoCutoff, "EQ Lo Cutoff", makeFreqRange(20.0f, 20000.0f), 220.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxEqLoQ, "EQ Lo Q", NR(0.1f, 16.0f, 0.01f, 0.35f), 0.8f));
    p.push_back(std::make_unique<APF>(ParamID::fxEqLoGain, "EQ Lo Gain", NR(-18.0f, 18.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<APC>(ParamID::fxEqHiType, "EQ Hi Type",
        juce::StringArray{ "Cut 12", "Cut 24", "Shelf", "Bell" }, 2)); // Shelf
    p.push_back(std::make_unique<APF>(ParamID::fxEqHiCutoff, "EQ Hi Cutoff", makeFreqRange(20.0f, 20000.0f), 3500.0f));
    p.push_back(std::make_unique<APF>(ParamID::fxEqHiQ, "EQ Hi Q", NR(0.1f, 16.0f, 0.01f, 0.35f), 0.8f));
    p.push_back(std::make_unique<APF>(ParamID::fxEqHiGain, "EQ Hi Gain", NR(-18.0f, 18.0f, 0.1f), 0.0f));

    // Settings / Trigger
    p.push_back(std::make_unique<APB>(ParamID::trigLock, "Trigger Lock", false));
    p.push_back(std::make_unique<APC>(ParamID::trigSource, "Trigger Source", juce::StringArray{ "Audio", "MIDI" }, 0));
    p.push_back(std::make_unique<APF>(ParamID::trigAudioGain, "Trigger Gain", NR(-24.0f, 36.0f, 0.1f), 6.0f));
    p.push_back(std::make_unique<APF>(ParamID::trigAudioAttack, "Trigger Attack", makeFreqRange(0.5f, 100.0f), 10.0f));
    p.push_back(std::make_unique<APF>(ParamID::trigAudioRelease, "Trigger Release", makeFreqRange(10.0f, 1000.0f), 100.0f));
    p.push_back(std::make_unique<APF>(ParamID::trigAudioThresh, "Trigger Threshold", NR(0.02f, 0.98f, 0.001f), 0.25f));

    return { p.begin(), p.end() };
}

} // namespace ultracomb
