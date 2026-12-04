#include "../Source/DspEngine.h"
#include "../Source/FactoryPresets.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace { std::atomic<bool> watchAllocations { false }; std::atomic<int> allocations { 0 }; }
void* operator new (std::size_t n)
{
    if (watchAllocations.load()) ++allocations;
    if (auto* p = std::malloc (n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return ::operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
using Audio = std::array<std::vector<float>, 2>;
int checks = 0;
void require (bool condition, const char* message)
{
    ++checks;
    if (! condition) { std::fprintf (stderr, "FAIL: %s\n", message); std::exit (1); }
}
Audio makeAudio (int length) { return { std::vector<float> (static_cast<std::size_t> (length)), std::vector<float> (static_cast<std::size_t> (length)) }; }
void process (volt::DspEngine& engine, Audio& data, int block = 257, int channels = 2)
{
    const auto length = static_cast<int> (data[0].size());
    for (int at = 0; at < length; at += block)
    {
        std::array<float*, 2> pointers { data[0].data() + at, data[1].data() + at };
        engine.process (pointers.data(), channels, std::min (block, length - at));
    }
}
double energy (const std::vector<float>& x, int first = 0)
{
    double result = 0.0;
    for (auto i = static_cast<std::size_t> (first); i < x.size(); ++i) result += static_cast<double> (x[i]) * x[i];
    return result;
}
volt::ParameterValues neutral()
{
    auto p = volt::defaultValues();
    p[volt::index (volt::Param::gateEnabled)] = 0;
    p[volt::index (volt::Param::driveEnabled)] = 0;
    p[volt::index (volt::Param::ampModel)] = 0;
    p[volt::index (volt::Param::ampGain)] = 0;
    p[volt::index (volt::Param::cabEnabled)] = 0;
    p[volt::index (volt::Param::delayEnabled)] = 0;
    p[volt::index (volt::Param::reverbEnabled)] = 0;
    p[volt::index (volt::Param::output)] = 0;
    return p;
}
Audio sine (int samples, double rate, double frequency, float level)
{
    auto result = makeAudio (samples);
    for (int n = 0; n < samples; ++n)
    {
        const auto value = level * static_cast<float> (std::sin (6.283185307179586 * frequency * n / rate));
        result[0][static_cast<std::size_t> (n)] = result[1][static_cast<std::size_t> (n)] = value;
    }
    return result;
}
}

int main()
{
    // Bypass is unity with exact, declared delay on every supported rate/layout.
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (const int channels : { 1, 2 })
        {
            volt::DspEngine engine;
            auto p = volt::defaultValues(); p[volt::index (volt::Param::bypass)] = 1;
            engine.setParameters (p); engine.prepare (rate, 64);
            auto input = makeAudio (4099);
            std::mt19937 random (1234);
            std::uniform_real_distribution<float> distribution (-0.8f, 0.8f);
            for (auto& channel : input) for (auto& x : channel) x = distribution (random);
            const auto reference = input;
            process (engine, input, 113, channels);
            bool exact = true;
            for (int c = 0; c < channels; ++c)
                for (std::size_t i = 0; i < input[0].size(); ++i)
                {
                    const auto expected = i < 32 ? 0.0f : reference[static_cast<std::size_t> (c)][i - 32];
                    exact = exact && input[static_cast<std::size_t> (c)][i] == expected;
                }
            require (engine.getLatencySamples() == 32 && exact, "unity bypass / reported latency at all sample rates");
        }
    std::puts ("PASS  bypass: 32-sample unity-aligned mono/stereo at 44.1/48/96/192 kHz");

    // Sample-clock coefficients must be independent of DAW block boundaries.
    {
        volt::DspEngine a, b;
        auto p = volt::factoryPresets[3].values;
        a.setParameters (p); b.setParameters (p); a.prepare (48000, 512); b.prepare (48000, 1);
        auto x = sine (16011, 48000, 196, 0.25f), y = x;
        process (a, x, 512); process (b, y, 37);
        require (x == y, "sample-exact variable host block partitioning");
        a.reset(); auto silence = makeAudio (4096); process (a, silence);
        require (energy (silence[0]) < 1.0e-18, "reset completely clears previous audio and tails");
    }
    std::puts ("PASS  variable blocks and reset");

    // Every factory tone has finite, nonzero bounded output at all rates.
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (const auto& preset : volt::factoryPresets)
        {
            volt::DspEngine engine; engine.setParameters (preset.values); engine.prepare (rate, 256);
            auto sound = sine (static_cast<int> (rate * 0.14), rate, 110, 0.31f);
            process (engine, sound);
            bool bounded = true;
            for (const auto& channel : sound) for (const auto x : channel) bounded = bounded && std::isfinite (x) && std::abs (x) <= 1.0f;
            require (bounded && energy (sound[0]) > 0.01, "factory presets produce finite bounded audio");
        }
    std::puts ("PASS  7 factory presets across 4 sample rates");

    // Gate suppresses quiet noise, cabinet suppresses high-frequency content.
    {
        volt::DspEngine on, off;
        auto p = neutral(); p[volt::index (volt::Param::gateEnabled)] = 1;
        on.setParameters (p); on.prepare (48000, 128);
        p[volt::index (volt::Param::gateEnabled)] = 0;
        off.setParameters (p); off.prepare (48000, 128);
        auto a = sine (24000, 48000, 997, 0.00001f), b = a;
        process (on, a); process (off, b);
        require (energy (a[0], 10000) < energy (b[0], 10000) * 0.001, "gate reduces subthreshold signal by >30dB");
        require (on.getGateReductionDb() < -30.0f, "gate reduction meter");

        p = neutral(); p[volt::index (volt::Param::cabEnabled)] = 1;
        p[volt::index (volt::Param::cabModel)] = 2;
        on.setParameters (p); on.prepare (48000, 128);
        p[volt::index (volt::Param::cabEnabled)] = 0;
        off.setParameters (p); off.prepare (48000, 128);
        a = sine (12000, 48000, 9000, 0.05f); b = a;
        process (on, a); process (off, b);
        require (energy (a[0], 4000) < energy (b[0], 4000) * 0.03, "cabinet attenuates 9kHz by >15dB");
    }
    std::puts ("PASS  noise gate suppression and cabinet high-cut response");

    // Delay must actually produce repeats and stereo width; reverb has a tail.
    {
        volt::DspEngine engine;
        auto p = neutral();
        p[volt::index (volt::Param::delayEnabled)] = 1;
        p[volt::index (volt::Param::delayTime)] = 100;
        p[volt::index (volt::Param::delayMix)] = 50;
        p[volt::index (volt::Param::delayFeedback)] = 40;
        engine.setParameters (p); engine.prepare (48000, 256);
        auto x = makeAudio (24000); x[0][0] = x[1][0] = 0.2f; process (engine, x);
        require (energy (x[0], 4000) > 0.00001, "delay repeats exist after dry signal");
        require (x[0] != x[1], "stereo delay decorrelation");
        p = neutral(); p[volt::index (volt::Param::reverbEnabled)] = 1;
        p[volt::index (volt::Param::reverbMix)] = 60; p[volt::index (volt::Param::reverbSize)] = 70;
        engine.setParameters (p); engine.prepare (48000, 256);
        x = makeAudio (48000); x[0][0] = x[1][0] = 0.2f; process (engine, x);
        require (energy (x[0], 4000) > 0.0000001, "reverb tail exists");
        require (x[0] != x[1], "stereo reverb decorrelation");
    }
    std::puts ("PASS  stereo echo, feedback and reverb tail");

    // Faulted audio/automation must not poison state or produce NaNs.
    {
        volt::DspEngine engine;
        auto p = volt::defaultValues();
        for (std::size_t i = 0; i < p.size(); ++i) p[i] = i % 2 == 0 ? std::numeric_limits<float>::quiet_NaN() : 1.0e30f;
        p[volt::index (volt::Param::bypass)] = 0;
        engine.setParameters (p); engine.prepare (48000, 512);
        auto x = makeAudio (12000);
        for (std::size_t i = 0; i < x[0].size(); ++i)
            x[0][i] = x[1][i] = i % 3 == 0 ? std::numeric_limits<float>::infinity() : (i % 3 == 1 ? 1.0e20f : std::numeric_limits<float>::quiet_NaN());
        process (engine, x);
        bool bounded = true;
        for (const auto& channel : x) for (auto value : channel) bounded = bounded && std::isfinite (value) && std::abs (value) <= 1.0f;
        require (bounded, "non-finite input and parameter sanitation");
        p = neutral(); engine.setParameters (p); engine.reset();
        auto silence = makeAudio (2048); process (engine, silence);
        require (energy (silence[0]) == 0.0, "silence remains silent after fault recovery/reset");
        engine.process (nullptr, 2, 256);
        engine.process (nullptr, 0, 0);
    }
    std::puts ("PASS  invalid input, parameter extremes, and fault recovery");

    // Audio callback and parameter updates do not allocate.
    {
        volt::DspEngine engine; engine.prepare (48000, 512);
        auto x = sine (512, 48000, 220, 0.2f);
        float* pointers[] { x[0].data(), x[1].data() };
        allocations = 0; watchAllocations = true;
        for (int n = 0; n < 25; ++n)
        {
            engine.setParameters (volt::factoryPresets[static_cast<std::size_t> (n) % volt::factoryPresets.size()].values);
            engine.process (pointers, 2, 512);
        }
        watchAllocations = false;
        require (allocations == 0, "no audio-thread dynamic allocations");
    }
    std::puts ("PASS  realtime callback and setParameters: zero allocations");

    // A bypass transition converges to sample-exact dry instead of leaving a
    // residual processed signal due to an asymptotic smoother.
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        volt::DspEngine engine; engine.prepare (rate, 128);
        auto p = volt::defaultValues(); p[volt::index (volt::Param::bypass)] = 1; engine.setParameters (p);
        auto x = sine (static_cast<int> (rate * 0.4), rate, 440, 0.2f); const auto reference = x; process (engine, x);
        bool exact = true;
        for (auto i = static_cast<std::size_t> (rate * 0.3); i < x[0].size(); ++i) exact = exact && x[0][i] == reference[0][i - 32];
        require (exact, "bypass transition converges to exact delayed unity at all rates");
    }
    std::puts ("PASS  bypass transition converges exactly");

    const auto start = std::chrono::steady_clock::now();
    volt::DspEngine engine; engine.setParameters (volt::factoryPresets[3].values); engine.prepare (48000, 256);
    auto benchmark = sine (240000, 48000, 110, 0.3f); process (engine, benchmark, 256);
    const auto elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    std::printf ("PASS  %d checks; 5s stereo/48kHz rendered in %.3fs (%.1fx realtime, this machine only)\n", checks, elapsed, 5.0 / elapsed);
    return 0;
}
