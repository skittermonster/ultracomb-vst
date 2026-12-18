#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

namespace ultracomb {

// Power-of-2 ring buffer fractional delay line with 4-point Hermite (Catmull-Rom) interpolation.
// Zero allocations during audio processing; click-free under rapid modulation.
class FractionalDelay {
public:
    void prepare(int maxDelaySamples) {
        int size = 64;
        while (size < maxDelaySamples + 16)
            size <<= 1;
        buffer.assign(static_cast<size_t>(size), 0.0);
        mask = size - 1;
        writePos = 0;
    }

    void reset() noexcept {
        std::fill(buffer.begin(), buffer.end(), 0.0);
        writePos = 0;
    }

    inline void push(double sample) noexcept {
        buffer[static_cast<size_t>(writePos)] = sample;
        writePos = (writePos + 1) & mask;
    }

    // Read at fractional delay `delaySamples` (0.0 = most recently pushed sample, 1.0 = one sample ago, etc.)
    inline double read(double delaySamples) const noexcept {
        const double maxD = static_cast<double>(mask - 4);
        const double d = std::clamp(delaySamples, 0.0, maxD);
        if (d < 1e-6) {
            return buffer[static_cast<size_t>((writePos - 1) & mask)];
        }
        const int intD = static_cast<int>(d);
        const double frac = d - static_cast<double>(intD);

        // Most recent sample is at writePos - 1
        const int idx0 = (writePos - 1 - intD) & mask;
        const double ym1 = buffer[static_cast<size_t>((idx0 + 1) & mask)];
        const double y0  = buffer[static_cast<size_t>(idx0)];
        const double y1  = buffer[static_cast<size_t>((idx0 - 1) & mask)];
        const double y2  = buffer[static_cast<size_t>((idx0 - 2) & mask)];

        // 4-point, 3rd-order Hermite polynomial interpolation
        const double c0 = y0;
        const double c1 = 0.5 * (y1 - ym1);
        const double c2 = ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2;
        const double c3 = 0.5 * (y2 - ym1) + 1.5 * (y0 - y1);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    // Read at exact delay >= 1.0 before pushing current sample (useful for causal feedback loops!)
    inline double readBeforePush(double delaySamples) const noexcept {
        const double maxD = static_cast<double>(mask - 4);
        const double d = std::clamp(delaySamples, 1.0, maxD) - 1.0;
        const int intD = static_cast<int>(d);
        const double frac = d - static_cast<double>(intD);

        const int idx0 = (writePos - 1 - intD) & mask;
        const double ym1 = buffer[static_cast<size_t>((idx0 + 1) & mask)];
        const double y0  = buffer[static_cast<size_t>(idx0)];
        const double y1  = buffer[static_cast<size_t>((idx0 - 1) & mask)];
        const double y2  = buffer[static_cast<size_t>((idx0 - 2) & mask)];

        const double c0 = y0;
        const double c1 = 0.5 * (y1 - ym1);
        const double c2 = ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2;
        const double c3 = 0.5 * (y2 - ym1) + 1.5 * (y0 - y1);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

private:
    std::vector<double> buffer;
    int mask = 0;
    int writePos = 0;
};

} // namespace ultracomb
