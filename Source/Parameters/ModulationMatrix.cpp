#include "ModulationMatrix.h"

namespace ultracomb {

ModulationMatrix::ModulationMatrix() {
    for (int s = 0; s < kNumModSources; ++s) {
        for (int d = 0; d < kNumModDests; ++d) {
            amounts[s][d].store(0.0f, std::memory_order_relaxed);
            activeMask[s][d].store(0, std::memory_order_relaxed);
        }
    }
    for (int d = 0; d < kNumModDests; ++d)
        liveValues[d].store(0.0f, std::memory_order_relaxed);
}

void ModulationMatrix::clearAll() {
    for (int s = 0; s < kNumModSources; ++s) {
        for (int d = 0; d < kNumModDests; ++d) {
            amounts[s][d].store(0.0f, std::memory_order_relaxed);
            activeMask[s][d].store(0, std::memory_order_relaxed);
        }
    }
    version.fetch_add(1, std::memory_order_release);
}

void ModulationMatrix::clearForSource(ModSource src) {
    const int s = static_cast<int>(src);
    if (s < 0 || s >= kNumModSources) return;
    for (int d = 0; d < kNumModDests; ++d) {
        amounts[s][d].store(0.0f, std::memory_order_relaxed);
        activeMask[s][d].store(0, std::memory_order_relaxed);
    }
    version.fetch_add(1, std::memory_order_release);
}

void ModulationMatrix::clearForDest(ModDest dst) {
    const int d = static_cast<int>(dst);
    if (d < 0 || d >= kNumModDests) return;
    for (int s = 0; s < kNumModSources; ++s) {
        amounts[s][d].store(0.0f, std::memory_order_relaxed);
        activeMask[s][d].store(0, std::memory_order_relaxed);
    }
    version.fetch_add(1, std::memory_order_release);
}

float ModulationMatrix::getAmount(ModSource src, ModDest dst) const noexcept {
    const int s = static_cast<int>(src);
    const int d = static_cast<int>(dst);
    if (s < 0 || s >= kNumModSources || d < 0 || d >= kNumModDests) return 0.0f;
    return amounts[s][d].load(std::memory_order_relaxed);
}

bool ModulationMatrix::isActive(ModSource src, ModDest dst) const noexcept {
    const int s = static_cast<int>(src);
    const int d = static_cast<int>(dst);
    if (s < 0 || s >= kNumModSources || d < 0 || d >= kNumModDests) return false;
    return activeMask[s][d].load(std::memory_order_relaxed) != 0;
}

void ModulationMatrix::setAmount(ModSource src, ModDest dst, float amount) noexcept {
    const int s = static_cast<int>(src);
    const int d = static_cast<int>(dst);
    if (s < 0 || s >= kNumModSources || d < 0 || d >= kNumModDests) return;
    // Prevent self-modulation of a Macro onto itself
    if (s < 4 && d == static_cast<int>(ModDest::Macro1) + s) return;
    // Prevent LFO modulating its own rate directly (could be fun, actually allow it! Only block Macro self-loop)
    amounts[s][d].store(juce::jlimit(-1.0f, 1.0f, amount), std::memory_order_relaxed);
    activeMask[s][d].store(1, std::memory_order_relaxed);
    version.fetch_add(1, std::memory_order_release);
}

void ModulationMatrix::removeRoute(ModSource src, ModDest dst) noexcept {
    const int s = static_cast<int>(src);
    const int d = static_cast<int>(dst);
    if (s < 0 || s >= kNumModSources || d < 0 || d >= kNumModDests) return;
    amounts[s][d].store(0.0f, std::memory_order_relaxed);
    activeMask[s][d].store(0, std::memory_order_relaxed);
    version.fetch_add(1, std::memory_order_release);
}

std::vector<ModRoute> ModulationMatrix::getRoutesForSource(ModSource src) const {
    std::vector<ModRoute> res;
    const int s = static_cast<int>(src);
    if (s < 0 || s >= kNumModSources) return res;
    for (int d = 0; d < kNumModDests; ++d) {
        if (activeMask[s][d].load(std::memory_order_relaxed)) {
            res.push_back({ src, static_cast<ModDest>(d), amounts[s][d].load(std::memory_order_relaxed) });
        }
    }
    return res;
}

std::vector<ModRoute> ModulationMatrix::getRoutesForDest(ModDest dst) const {
    std::vector<ModRoute> res;
    const int d = static_cast<int>(dst);
    if (d < 0 || d >= kNumModDests) return res;
    for (int s = 0; s < kNumModSources; ++s) {
        if (activeMask[s][d].load(std::memory_order_relaxed)) {
            res.push_back({ static_cast<ModSource>(s), dst, amounts[s][d].load(std::memory_order_relaxed) });
        }
    }
    return res;
}

std::vector<ModRoute> ModulationMatrix::getAllActiveRoutes() const {
    std::vector<ModRoute> res;
    for (int s = 0; s < kNumModSources; ++s) {
        for (int d = 0; d < kNumModDests; ++d) {
            if (activeMask[s][d].load(std::memory_order_relaxed)) {
                res.push_back({ static_cast<ModSource>(s), static_cast<ModDest>(d),
                                amounts[s][d].load(std::memory_order_relaxed) });
            }
        }
    }
    return res;
}

juce::String ModulationMatrix::getMacroName(int idx) const {
    juce::ScopedLock sl(nameLock);
    if (idx < 0 || idx >= 4) return "Macro";
    return macroNames[static_cast<size_t>(idx)];
}

void ModulationMatrix::setMacroName(int idx, const juce::String& name) {
    {
        juce::ScopedLock sl(nameLock);
        if (idx < 0 || idx >= 4) return;
        macroNames[static_cast<size_t>(idx)] = name.trim().isEmpty()
            ? ("Macro " + juce::String(idx + 1)) : name.trim().substring(0, 18);
    }
    version.fetch_add(1, std::memory_order_release);
}

void ModulationMatrix::resetMacroNames() {
    {
        juce::ScopedLock sl(nameLock);
        macroNames = { "Macro 1", "Macro 2", "Macro 3", "Macro 4" };
    }
    version.fetch_add(1, std::memory_order_release);
}

juce::var ModulationMatrix::toVar() const {
    auto* obj = new juce::DynamicObject();
    juce::Array<juce::var> routesArr;
    for (const auto& r : getAllActiveRoutes()) {
        auto* robj = new juce::DynamicObject();
        robj->setProperty("s", static_cast<int>(r.source));
        robj->setProperty("d", static_cast<int>(r.dest));
        robj->setProperty("a", static_cast<double>(r.amount));
        routesArr.add(juce::var(robj));
    }
    obj->setProperty("routes", routesArr);

    juce::Array<juce::var> namesArr;
    for (int i = 0; i < 4; ++i)
        namesArr.add(getMacroName(i));
    obj->setProperty("macroNames", namesArr);

    return juce::var(obj);
}

void ModulationMatrix::fromVar(const juce::var& v) {
    clearAll();
    resetMacroNames();
    if (auto* obj = v.getDynamicObject()) {
        if (auto* arr = obj->getProperty("routes").getArray()) {
            for (const auto& item : *arr) {
                if (auto* robj = item.getDynamicObject()) {
                    int s = static_cast<int>(robj->getProperty("s"));
                    int d = static_cast<int>(robj->getProperty("d"));
                    float a = static_cast<float>(static_cast<double>(robj->getProperty("a")));
                    if (s >= 0 && s < kNumModSources && d >= 0 && d < kNumModDests)
                        setAmount(static_cast<ModSource>(s), static_cast<ModDest>(d), a);
                }
            }
        }
        if (auto* names = obj->getProperty("macroNames").getArray()) {
            for (int i = 0; i < juce::jmin(4, names->size()); ++i)
                setMacroName(i, (*names)[i].toString());
        }
    }
}

} // namespace ultracomb
