#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <thread>

namespace volt
{
/** Streaming, dependency-free guitar pitch analysis. Call on a worker thread.
    Frequency 0 means that the current frame has no reliable, in-range note.
    This class deliberately reports a single played note, not a chord. */
class PitchDetector
{
public:
    static constexpr double lowestFrequency = 45.0;
    static constexpr double highestFrequency = 1400.0;

    void setSampleRate (double newRate) noexcept
    {
        sampleRate = std::isfinite (newRate) && newRate >= 8000.0 && newRate <= 384000.0
            ? newRate : 0.0;
        decimation = sampleRate > 0.0
            ? std::max (1, static_cast<int> (std::lround (sampleRate / 12000.0))) : 1;
        analysisRate = sampleRate / decimation;
        filterCoefficient = sampleRate > 0.0
            ? static_cast<float> (1.0 - std::exp (-2.0 * 3.14159265358979323846 * 1800.0 / sampleRate))
            : 0.0f;
        history.fill (0.0f);
        lowPass.fill (0.0f);
        recent.fill (0.0f);
        writePosition = samplesInHistory = hop = recentCount = 0;
        decimationPhase = 0;
        frequency = 0.0f;
    }

    void push (const float* samples, std::size_t count) noexcept
    {
        if (sampleRate <= 0.0 || samples == nullptr) return;
        for (std::size_t i = 0; i < count; ++i)
        {
            float value = std::isfinite (samples[i]) ? std::clamp (samples[i], -4.0f, 4.0f) : 0.0f;
            // Low-pass before decimation; the tuner does not alter the audible signal.
            for (auto& stage : lowPass)
            {
                stage += filterCoefficient * (value - stage);
                value = stage;
            }
            if (++decimationPhase < decimation) continue;
            decimationPhase = 0;
            history[writePosition] = value;
            writePosition = (writePosition + 1) % frameSize;
            samplesInHistory = std::min (samplesInHistory + 1, frameSize);
            if (++hop < hopSize || samplesInHistory < frameSize) continue;
            hop = 0;
            const float candidate = estimateFrame();
            if (candidate <= 0.0f)
            {
                frequency = 0.0f;
                recentCount = 0;
                continue;
            }
            if (frequency > 0.0f && std::abs (std::log2 (candidate / frequency)) > 0.08f)
                recentCount = 0; // A changed note must not glide through unrelated pitches.
            recent[recentCount % recent.size()] = candidate;
            ++recentCount;
            if (recentCount < recent.size())
                frequency = candidate;
            else
            {
                auto sorted = recent;
                std::sort (sorted.begin(), sorted.end());
                frequency = sorted[1];
            }
        }
    }

    float getFrequencyHz() const noexcept { return frequency; }

private:
    static constexpr std::size_t frameSize = 2048;
    static constexpr std::size_t hopSize = 256;
    static constexpr std::size_t differenceSize = 512;

    float estimateFrame() noexcept
    {
        double mean = 0.0, energy = 0.0;
        for (std::size_t i = 0; i < frameSize; ++i)
        {
            frame[i] = history[(writePosition + i) % frameSize];
            mean += frame[i];
        }
        mean /= static_cast<double> (frameSize);
        for (auto& sample : frame)
        {
            sample -= static_cast<float> (mean);
            energy += static_cast<double> (sample) * sample;
        }
        if (energy / frameSize < 0.00000225) return 0.0f; // approximately -56.5 dBFS RMS

        const int maximumLag = std::min (static_cast<int> (differenceSize) - 2,
                                         static_cast<int> (std::ceil (analysisRate / lowestFrequency)) + 1);
        const int comparedSamples = static_cast<int> (frameSize) - maximumLag - 1;
        double accumulated = 0.0;
        differences[0] = normalised[0] = 1.0;
        for (int lag = 1; lag <= maximumLag + 1; ++lag)
        {
            double difference = 0.0;
            for (int i = 0; i < comparedSamples; ++i)
            {
                const auto delta = static_cast<double> (frame[static_cast<std::size_t> (i)])
                                 - frame[static_cast<std::size_t> (i + lag)];
                difference += delta * delta;
            }
            differences[static_cast<std::size_t> (lag)] = difference;
            accumulated += difference;
            normalised[static_cast<std::size_t> (lag)] = accumulated > 1.0e-16
                ? difference * lag / accumulated : 1.0;
        }

        int candidateLag = 0;
        for (int lag = 2; lag < maximumLag; ++lag)
        {
            if (normalised[static_cast<std::size_t> (lag)] < 0.20)
            {
                while (lag + 1 < maximumLag
                       && normalised[static_cast<std::size_t> (lag + 1)]
                            < normalised[static_cast<std::size_t> (lag)])
                    ++lag;
                candidateLag = lag;
                break;
            }
        }
        if (candidateLag == 0) return 0.0f;

        const auto interpolate = [this] (int lag) noexcept
        {
            const double previous = differences[static_cast<std::size_t> (lag - 1)];
            const double current = differences[static_cast<std::size_t> (lag)];
            const double next = differences[static_cast<std::size_t> (lag + 1)];
            const double denominator = previous - 2.0 * current + next;
            const double offset = std::abs (denominator) > 1.0e-16
                ? std::clamp (0.5 * (previous - next) / denominator, -0.5, 0.5) : 0.0;
            return lag + offset;
        };

        double period = interpolate (candidateLag);
        double measured = analysisRate / period;
        if (measured < lowestFrequency || measured > highestFrequency) return 0.0f;

        // A longer integer multiple of the period improves cent resolution for
        // high guitar notes without an FFT or upsampling interpolation kernel.
        const int multiple = std::clamp (static_cast<int> (std::lround (128.0 / period)), 1, 8);
        if (multiple > 1)
        {
            const int centre = static_cast<int> (std::lround (period * multiple));
            if (centre > 3 && centre + 3 < maximumLag)
            {
                int refinedLag = centre;
                for (int lag = centre - 2; lag <= centre + 2; ++lag)
                    if (differences[static_cast<std::size_t> (lag)]
                        < differences[static_cast<std::size_t> (refinedLag)])
                        refinedLag = lag;
                period = interpolate (refinedLag) / multiple;
                measured = analysisRate / period;
            }
        }
        return measured >= lowestFrequency && measured <= highestFrequency
            && std::isfinite (measured) ? static_cast<float> (measured) : 0.0f;
    }

    std::array<float, frameSize> history {}, frame {};
    std::array<double, differenceSize> differences {}, normalised {};
    std::array<float, 3> lowPass {}, recent {};
    double sampleRate = 0.0, analysisRate = 0.0;
    float filterCoefficient = 0.0f, frequency = 0.0f;
    std::size_t writePosition = 0, samplesInHistory = 0, hop = 0, recentCount = 0;
    int decimation = 1, decimationPhase = 0;
};

/** Raw mono capture for the standalone tuner.

    setSampleRate and pushMono are bounded, lock-free operations suitable for
    device setup/audio callbacks. All filtering and pitch estimation happens on
    an owned worker thread. Stop calling pushMono before destroying this object.
    The audible audio path never passes through this analyser. */
class Tuner
{
public:
    Tuner() : worker ([this] { run(); }) {}
    ~Tuner()
    {
        running.store (false, std::memory_order_release);
        if (worker.joinable()) worker.join();
    }
    Tuner (const Tuner&) = delete;
    Tuner& operator= (const Tuner&) = delete;

    void setSampleRate (double rate) noexcept
    {
        requestedRate.store (rate, std::memory_order_relaxed);
        frequency.store (0.0f, std::memory_order_relaxed);
        generation.fetch_add (1, std::memory_order_release);
    }

    void pushMono (const float* samples, int count) noexcept
    {
        if (samples == nullptr || count <= 0) return;
        const auto write = writeIndex.load (std::memory_order_relaxed);
        const auto read = readIndex.load (std::memory_order_acquire);
        const auto free = capacity - std::min (capacity, write - read);
        const auto accepted = std::min (static_cast<std::uint32_t> (count), free);
        for (std::uint32_t i = 0; i < accepted; ++i)
            ring[(write + i) & mask] = samples[i];
        writeIndex.store (write + accepted, std::memory_order_release);
    }

    float getFrequencyHz() const noexcept
    {
        const auto current = generation.load (std::memory_order_acquire);
        if (publishedGeneration.load (std::memory_order_acquire) != current) return 0.0f;
        const auto value = frequency.load (std::memory_order_relaxed);
        return generation.load (std::memory_order_acquire) == current ? value : 0.0f;
    }

private:
    static_assert (std::atomic<float>::is_always_lock_free
                   && std::atomic<double>::is_always_lock_free
                   && std::atomic<std::uint32_t>::is_always_lock_free,
                   "The tuner requires lock-free scalar atomics on the target CPU");
    static constexpr std::uint32_t capacity = 32768, mask = capacity - 1;

    void run() noexcept
    {
        using Clock = std::chrono::steady_clock;
        PitchDetector detector;
        std::array<float, 8192> batch {};
        std::uint32_t currentGeneration = 0;
        auto lastInput = Clock::now();
        bool inputTimedOut = true;
        while (running.load (std::memory_order_acquire))
        {
            const auto nextGeneration = generation.load (std::memory_order_acquire);
            if (nextGeneration != currentGeneration)
            {
                readIndex.store (writeIndex.load (std::memory_order_acquire), std::memory_order_release);
                detector.setSampleRate (requestedRate.load (std::memory_order_relaxed));
                currentGeneration = nextGeneration;
                frequency.store (0.0f, std::memory_order_relaxed);
                lastInput = Clock::now();
                inputTimedOut = true;
            }

            auto read = readIndex.load (std::memory_order_relaxed);
            const auto write = writeIndex.load (std::memory_order_acquire);
            auto available = write - read;
            if (available > batch.size())
            {
                read += available - static_cast<std::uint32_t> (batch.size());
                available = static_cast<std::uint32_t> (batch.size());
            }
            for (std::uint32_t i = 0; i < available; ++i)
                batch[i] = ring[(read + i) & mask];
            readIndex.store (read + available, std::memory_order_release);
            if (available > 0)
            {
                detector.push (batch.data(), available);
                if (generation.load (std::memory_order_acquire) == currentGeneration)
                {
                    frequency.store (detector.getFrequencyHz(), std::memory_order_relaxed);
                    publishedGeneration.store (currentGeneration, std::memory_order_release);
                }
                lastInput = Clock::now();
                inputTimedOut = false;
            }
            else if (! inputTimedOut && Clock::now() - lastInput > std::chrono::milliseconds (350))
            {
                frequency.store (0.0f, std::memory_order_relaxed);
                detector.setSampleRate (requestedRate.load (std::memory_order_relaxed));
                inputTimedOut = true;
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (5));
        }
    }

    std::array<float, capacity> ring {};
    alignas (64) std::atomic<std::uint32_t> writeIndex { 0 };
    alignas (64) std::atomic<std::uint32_t> readIndex { 0 };
    std::atomic<double> requestedRate { 0.0 };
    std::atomic<std::uint32_t> generation { 0 };
    std::atomic<std::uint32_t> publishedGeneration { 0 };
    std::atomic<float> frequency { 0.0f };
    std::atomic<bool> running { true };
    std::thread worker;
};
} // namespace volt
