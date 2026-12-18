#pragma once
#include "ParamIDs.h"
#include <atomic>
#include <array>
#include <vector>

namespace ultracomb {

struct ModRoute {
    ModSource source = ModSource::LFO1;
    ModDest   dest   = ModDest::PhaserDelay;
    float     amount = 0.0f; // bipolar -1.0 .. +1.0 in normalized parameter space
};

// Lock-free modulation matrix:
// Audio thread reads a dense flat array of atomic floats [source][dest] (8 * 41 = 328 floats -> fits in 2 L1 cache lines!).
// Zero locks, zero allocations on audio thread!
class ModulationMatrix {
public:
    ModulationMatrix();

    void clearAll();
    void clearForSource(ModSource src);
    void clearForDest(ModDest dst);

    // Returns current depth (0 if inactive)
    float getAmount(ModSource src, ModDest dst) const noexcept;
    bool  isActive(ModSource src, ModDest dst) const noexcept;
    void  setAmount(ModSource src, ModDest dst, float amount) noexcept;
    void  removeRoute(ModSource src, ModDest dst) noexcept;

    // UI helpers
    std::vector<ModRoute> getRoutesForSource(ModSource src) const;
    std::vector<ModRoute> getRoutesForDest(ModDest dst) const;
    std::vector<ModRoute> getAllActiveRoutes() const;

    // Audio-thread fast evaluation:
    // sourceValues[0..3] = Macros (0..1), sourceValues[4..7] = LFOs (0..1)
    // Computes total normalized offset for destination `dst`.
    inline float computeModOffset(ModDest dst, const std::array<float, kNumModSources>& srcVals) const noexcept {
        const int d = static_cast<int>(dst);
        float sum = 0.0f;
        for (int s = 0; s < kNumModSources; ++s) {
            if (activeMask[s][d].load(std::memory_order_relaxed)) {
                const float amt = amounts[s][d].load(std::memory_order_relaxed);
                sum += srcVals[static_cast<size_t>(s)] * amt;
            }
        }
        return sum;
    }

    // Store & retrieve latest live modulated normalized values for UI feedback rings/dots
    inline void setLiveModValue(ModDest dst, float normVal) noexcept {
        liveValues[static_cast<int>(dst)].store(normVal, std::memory_order_relaxed);
    }
    inline float getLiveModValue(ModDest dst) const noexcept {
        return liveValues[static_cast<int>(dst)].load(std::memory_order_relaxed);
    }

    // Monotonic version counter so UI refreshes mod-badges automatically on preset load / drag-drop
    uint32_t getVersion() const noexcept { return version.load(std::memory_order_acquire); }

    // Macro custom names (UI + preset serialization)
    juce::String getMacroName(int idx) const;
    void setMacroName(int idx, const juce::String& name);
    void resetMacroNames();

    // Serialization
    juce::var toVar() const;
    void fromVar(const juce::var& v);

private:
    std::array<std::array<std::atomic<float>, kNumModDests>, kNumModSources> amounts;
    std::array<std::array<std::atomic<uint8_t>, kNumModDests>, kNumModSources> activeMask;
    std::array<std::atomic<float>, kNumModDests> liveValues;
    std::atomic<uint32_t> version { 1 };

    mutable juce::CriticalSection nameLock;
    std::array<juce::String, 4> macroNames { "Macro 1", "Macro 2", "Macro 3", "Macro 4" };
};

} // namespace ultracomb
