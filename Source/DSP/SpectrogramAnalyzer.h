#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>

namespace ultracomb {

// Lock-free SPSC audio-to-UI FFT spectrogram ring buffer.
// Captures mono-summed output audio on the audio thread (zero locks, zero allocations)
// and computes 1024-pt Hann-windowed log-frequency rows on the UI timer thread!
class SpectrogramAnalyzer {
public:
    static constexpr int kFFTOrder = 10;
    static constexpr int kFFTSize  = 1 << kFFTOrder; // 1024
    static constexpr int kRingSize = 8192;
    static constexpr int kRingMask = kRingSize - 1;

    SpectrogramAnalyzer() : fft(kFFTOrder), window(kFFTSize, juce::dsp::WindowingFunction<float>::hann) {
        ring.fill(0.0f);
        fftData.fill(0.0f);
    }

    void prepare(double sr) {
        sampleRate.store(sr, std::memory_order_relaxed);
        ring.fill(0.0f);
        writePos.store(0, std::memory_order_relaxed);
        readPos.store(0, std::memory_order_relaxed);
    }

    inline void pushSample(float monoSample) noexcept {
        const int w = writePos.load(std::memory_order_relaxed);
        ring[static_cast<size_t>(w)] = monoSample;
        writePos.store((w + 1) & kRingMask, std::memory_order_release);
    }

    // Pop latest FFT window if enough new samples have arrived; returns true if a new spectrum row is ready
    // Also returns instantaneous RMS level so the Visualizer can seamlessly blend live audio spectrogram
    // with a subtle analytical transfer-function shimmer during silence!
    bool computeNextRow(std::array<float, kFFTSize / 2>& outMagnitudesDb, float& outRms) {
        const int w = writePos.load(std::memory_order_acquire);
        const int r = readPos.load(std::memory_order_relaxed);
        const int avail = (w - r) & kRingMask;

        // Hop size = 384 samples (~125 rows/sec @ 48 kHz -> ultra-fluid waterfall!)
        constexpr int kHop = 384;
        if (avail < kHop)
            return false;

        // If UI lagged behind, jump closer to head to keep visualizer real-time with minimal latency
        int targetEnd = (r + kHop) & kRingMask;
        if (avail > kHop * 4)
            targetEnd = w;

        readPos.store(targetEnd, std::memory_order_relaxed);

        // Gather the kFFTSize samples ending at targetEnd
        float sumSq = 0.0f;
        for (int i = 0; i < kFFTSize; ++i) {
            const int idx = (targetEnd - kFFTSize + i) & kRingMask;
            const float s = ring[static_cast<size_t>(idx)];
            fftData[static_cast<size_t>(i)] = s;
            sumSq += s * s;
        }
        for (int i = kFFTSize; i < kFFTSize * 2; ++i)
            fftData[static_cast<size_t>(i)] = 0.0f;

        outRms = std::sqrt(sumSq / static_cast<float>(kFFTSize));

        window.multiplyWithWindowingTable(fftData.data(), kFFTSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        const float scale = 2.0f / static_cast<float>(kFFTSize);
        for (int bin = 0; bin < kFFTSize / 2; ++bin) {
            const float mag = fftData[static_cast<size_t>(bin)] * scale;
            const float db  = 20.0f * std::log10(std::max(1e-6f, mag));
            outMagnitudesDb[static_cast<size_t>(bin)] = db;
        }
        return true;
    }

    double getSampleRate() const noexcept { return sampleRate.load(std::memory_order_relaxed); }

private:
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, kRingSize> ring {};
    std::array<float, kFFTSize * 2> fftData {};
    std::atomic<int> writePos { 0 };
    std::atomic<int> readPos  { 0 };
    std::atomic<double> sampleRate { 48000.0 };
};

} // namespace ultracomb
