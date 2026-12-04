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
double harmonicRatio (const std::vector<float>& audio, double frequency, int first)
{
    const auto binEnergy = [&audio, first] (double hz)
    {
        double real = 0.0, imaginary = 0.0;
        for (auto i = static_cast<std::size_t> (first); i < audio.size(); ++i)
        {
            const auto phase = 6.283185307179586 * hz * static_cast<double> (i) / 48000.0;
            real += audio[i] * std::cos (phase);
            imaginary += audio[i] * std::sin (phase);
        }
        return real * real + imaginary * imaginary;
    };
    return (binEnergy (frequency * 3.0) + binEnergy (frequency * 5.0))
        / std::max (1.0e-20, binEnergy (frequency));
}
Audio render (const volt::ParameterValues& parameters, const Audio& source, double rate = 48000.0)
{
    volt::DspEngine engine; engine.setParameters (parameters); engine.prepare (rate, 257);
    auto audio = source; process (engine, audio);
    return audio;
}
double relativeDifference (const Audio& a, const Audio& b, int first = 0)
{
    double difference = 0.0;
    for (auto i = static_cast<std::size_t> (first); i < a[0].size(); ++i)
    {
        const auto delta = static_cast<double> (a[0][i]) - b[0][i];
        difference += delta * delta;
    }
    return difference / std::max (1.0e-20, energy (a[0], first) + energy (b[0], first));
}
bool bounded (const Audio& audio)
{
    for (const auto& channel : audio)
        for (const auto value : channel)
            if (! std::isfinite (value) || std::abs (value) > 1.0f) return false;
    return true;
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
    for (const std::size_t preset : { std::size_t (3), std::size_t (7), std::size_t (8) })
    {
        volt::DspEngine a, b;
        auto p = volt::factoryPresets[preset].values;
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
    std::puts ("PASS  9 factory presets across 4 sample rates");

    // The nine pedal/amp combinations are actual separate audio algorithms.
    // Compare a harmonic guitar-like input rather than names or enum values.
    {
        std::array<Audio, 9> sounds;
        auto source = sine (12000, 48000, 110, 0.13f);
        for (std::size_t i = 0; i < source[0].size(); ++i)
        {
            const auto harmonic = 0.05f * static_cast<float> (std::sin (6.283185307179586 * 330.0 * i / 48000.0));
            source[0][i] += harmonic;
            source[1][i] += harmonic;
        }
        for (int pedal = 0; pedal < 3; ++pedal)
            for (int amp = 0; amp < 3; ++amp)
            {
                auto p = neutral();
                p[volt::index (volt::Param::driveEnabled)] = 1;
                p[volt::index (volt::Param::driveModel)] = static_cast<float> (pedal);
                p[volt::index (volt::Param::drive)] = 4.5f;
                p[volt::index (volt::Param::ampModel)] = static_cast<float> (amp);
                p[volt::index (volt::Param::ampGain)] = 3.5f;
                p[volt::index (volt::Param::output)] = -12;
                volt::DspEngine engine; engine.setParameters (p); engine.prepare (48000, 257);
                auto& audio = sounds[static_cast<std::size_t> (pedal * 3 + amp)];
                audio = source; process (engine, audio);
                bool finite = true;
                for (const auto& channel : audio)
                    for (const auto value : channel)
                        finite = finite && std::isfinite (value) && std::abs (value) <= 1.0f;
                require (finite && energy (audio[0], 2048) > 0.01,
                         "all three pedal by three amp combinations produce bounded audio");
            }
        for (std::size_t a = 0; a < sounds.size(); ++a)
            for (std::size_t b = a + 1; b < sounds.size(); ++b)
            {
                double difference = 0.0;
                for (std::size_t i = 2048; i < sounds[a][0].size(); ++i)
                {
                    const auto delta = static_cast<double> (sounds[a][0][i]) - sounds[b][0][i];
                    difference += delta * delta;
                }
                require (difference / (energy (sounds[a][0], 2048) + energy (sounds[b][0], 2048)) > 0.0005,
                         "pedal and amp combinations have measurably distinct responses");
            }
    }
    std::puts ("PASS  3 drive x 3 amp voices: finite and measurably distinct");

    // Pedal level is an active preamp boost and must disappear in pedal bypass.
    {
        auto base = neutral();
        auto source = sine (12000, 48000, 220, 0.1f);
        volt::DspEngine reference; reference.setParameters (base); reference.prepare (48000, 128);
        auto unchanged = source; process (reference, unchanged);
        for (int pedal = 0; pedal < 3; ++pedal)
        {
            auto p = base;
            p[volt::index (volt::Param::driveModel)] = static_cast<float> (pedal);
            p[volt::index (volt::Param::driveLevel)] = pedal == 1 ? -18.0f : 18.0f;
            volt::DspEngine bypassed; bypassed.setParameters (p); bypassed.prepare (48000, 128);
            auto result = source; process (bypassed, result);
            require (result == unchanged, "disabled drive ignores model and output level exactly");
        }
        auto p = base;
        p[volt::index (volt::Param::driveEnabled)] = 1;
        p[volt::index (volt::Param::driveModel)] = 1;
        p[volt::index (volt::Param::drive)] = 0;
        source = sine (19200, 48000, 300, 0.008f);
        volt::DspEngine clean, boost;
        clean.setParameters (base); clean.prepare (48000, 256);
        boost.setParameters (p); boost.prepare (48000, 256);
        auto a = source, b = source; process (clean, a); process (boost, b);
        require (energy (b[0], 9600) > energy (a[0], 9600) * 1.20,
                 "low-gain Centaur-style clean blend provides a real boost");

        p[volt::index (volt::Param::ampModel)] = 1;
        p[volt::index (volt::Param::ampGain)] = 3;
        p[volt::index (volt::Param::output)] = -12;
        clean.setParameters (p); clean.prepare (48000, 256);
        p[volt::index (volt::Param::driveLevel)] = 12;
        boost.setParameters (p); boost.prepare (48000, 256);
        source = sine (19200, 48000, 300, 0.02f);
        a = source; b = source; process (clean, a); process (boost, b);
        require (harmonicRatio (b[0], 300, 9600) > harmonicRatio (a[0], 300, 9600) * 1.8,
                 "drive output level changes amp saturation rather than only final volume");

        p = base;
        p[volt::index (volt::Param::driveEnabled)] = 1;
        p[volt::index (volt::Param::drive)] = 5;
        p[volt::index (volt::Param::output)] = -12;
        clean.setParameters (p); clean.prepare (48000, 256);
        p[volt::index (volt::Param::driveModel)] = 2;
        boost.setParameters (p); boost.prepare (48000, 256);
        source = sine (19200, 48000, 300, 0.08f);
        a = source; b = source; process (clean, a); process (boost, b);
        require (harmonicRatio (b[0], 300, 9600) > harmonicRatio (a[0], 300, 9600) * 1.3,
                 "RAT-style hard clipping produces stronger higher harmonics than TS-style soft clipping");
    }
    std::puts ("PASS  drive bypass/level, Centaur boost and RAT harmonic character");

    // Both pedals can sound independently or in series, and bypassed controls
    // cannot leak into the other pedal. Check all four switch combinations.
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto p = neutral();
        p[volt::index (volt::Param::drive)] = 2.8f;
        p[volt::index (volt::Param::driveTone)] = 4.7f;
        p[volt::index (volt::Param::driveLevel)] = 1;
        p[volt::index (volt::Param::centaurDrive)] = 2;
        p[volt::index (volt::Param::centaurTone)] = 5.4f;
        p[volt::index (volt::Param::centaurLevel)] = 2;
        p[volt::index (volt::Param::ampGain)] = 2;
        p[volt::index (volt::Param::output)] = -12;
        auto source = sine (static_cast<int> (rate * 0.16), rate, 110, 0.08f);
        for (std::size_t i = 0; i < source[0].size(); ++i)
        {
            const auto harmonic = 0.025f * static_cast<float> (std::sin (6.283185307179586 * 330.0 * i / rate));
            source[0][i] += harmonic; source[1][i] += harmonic;
        }
        const auto first = static_cast<int> (rate * 0.04);
        std::array<Audio, 4> sounds;
        for (int state = 0; state < 4; ++state)
        {
            p[volt::index (volt::Param::driveEnabled)] = static_cast<float> (state & 1);
            p[volt::index (volt::Param::centaurEnabled)] = static_cast<float> ((state >> 1) & 1);
            sounds[static_cast<std::size_t> (state)] = render (p, source, rate);
            require (bounded (sounds[static_cast<std::size_t> (state)])
                     && energy (sounds[static_cast<std::size_t> (state)][0], first) > 0.01,
                     "both independent pedal switches produce finite nonzero audio at all rates");
        }
        for (std::size_t a = 0; a < sounds.size(); ++a)
            for (std::size_t b = a + 1; b < sounds.size(); ++b)
                require (relativeDifference (sounds[a], sounds[b], first) > 0.0005,
                         "TS9 alone, Centaur alone, series stack and both bypassed are distinct");

        auto changed = p;
        changed[volt::index (volt::Param::driveEnabled)] = 0;
        changed[volt::index (volt::Param::driveModel)] = 2;
        changed[volt::index (volt::Param::drive)] = 10;
        changed[volt::index (volt::Param::driveTone)] = 0;
        changed[volt::index (volt::Param::driveLevel)] = 18;
        require (render (changed, source, rate) == sounds[2],
                 "bypassed first pedal controls leave active second pedal unchanged");

        changed = p;
        changed[volt::index (volt::Param::centaurEnabled)] = 0;
        changed[volt::index (volt::Param::centaurDrive)] = 10;
        changed[volt::index (volt::Param::centaurTone)] = 0;
        changed[volt::index (volt::Param::centaurLevel)] = 18;
        require (render (changed, source, rate) == sounds[1],
                 "bypassed second pedal controls leave active first pedal unchanged");

        changed[volt::index (volt::Param::driveEnabled)] = 0;
        changed[volt::index (volt::Param::driveModel)] = 2;
        changed[volt::index (volt::Param::drive)] = 10;
        changed[volt::index (volt::Param::driveTone)] = 0;
        changed[volt::index (volt::Param::driveLevel)] = -18;
        require (render (changed, source, rate) == sounds[0],
                 "both bypassed pedals ignore all their controls exactly");

        // The second Centaur is the same voice with separate state. It must
        // match the original Centaur in slot 1 when the other slot is off.
        for (const float gain : { 0.0f, 2.5f, 10.0f })
        {
            auto firstPedal = neutral();
            firstPedal[volt::index (volt::Param::driveEnabled)] = 1;
            firstPedal[volt::index (volt::Param::driveModel)] = 1;
            firstPedal[volt::index (volt::Param::drive)] = gain;
            firstPedal[volt::index (volt::Param::driveTone)] = 3.7f;
            firstPedal[volt::index (volt::Param::driveLevel)] = 3;
            auto secondPedal = neutral();
            secondPedal[volt::index (volt::Param::centaurEnabled)] = 1;
            secondPedal[volt::index (volt::Param::centaurDrive)] = gain;
            secondPedal[volt::index (volt::Param::centaurTone)] = 3.7f;
            secondPedal[volt::index (volt::Param::centaurLevel)] = 3;
            require (render (firstPedal, source, rate) == render (secondPedal, source, rate),
                     "independent Centaur matches the existing voice at equal settings");
            firstPedal[volt::index (volt::Param::driveModel)] = 2;
            secondPedal = neutral();
            secondPedal[volt::index (volt::Param::ratEnabled)] = 1;
            secondPedal[volt::index (volt::Param::ratDrive)] = gain;
            secondPedal[volt::index (volt::Param::ratTone)] = 3.7f;
            secondPedal[volt::index (volt::Param::ratLevel)] = 3;
            require (render (firstPedal, source, rate) == render (secondPedal, source, rate),
                     "independent RAT matches the existing voice at equal settings");
        }
    }
    std::puts ("PASS  independent pedal bypass, series stack and matching Centaur/RAT voices at four sample rates");

    // With both pedals on, each Level changes a different point in the chain.
    // Equal total boost cannot cancel the effect of driving the second clipper.
    {
        auto p = neutral();
        p[volt::index (volt::Param::driveEnabled)] = 1;
        p[volt::index (volt::Param::drive)] = 1;
        p[volt::index (volt::Param::centaurEnabled)] = 1;
        p[volt::index (volt::Param::centaurDrive)] = 5;
        p[volt::index (volt::Param::output)] = -12;
        const auto source = sine (19200, 48000, 300, 0.025f);
        const auto reference = render (p, source);
        auto boosted = p; boosted[volt::index (volt::Param::driveLevel)] = 9;
        require (relativeDifference (render (boosted, source), reference, 9600) > 0.005,
                 "first pedal Level independently changes the series stack");
        boosted = p; boosted[volt::index (volt::Param::centaurLevel)] = 9;
        require (relativeDifference (render (boosted, source), reference, 9600) > 0.005,
                 "second pedal Level independently changes the series stack");
        boosted[volt::index (volt::Param::driveLevel)] = 9;
        boosted[volt::index (volt::Param::centaurLevel)] = -9;
        require (relativeDifference (render (boosted, source), reference, 9600) > 0.005,
                 "gain distribution between serial pedals changes tone even at equal total dB");

        p = neutral();
        p[volt::index (volt::Param::centaurEnabled)] = 1;
        p[volt::index (volt::Param::centaurDrive)] = 0;
        p[volt::index (volt::Param::ampModel)] = 1;
        p[volt::index (volt::Param::ampGain)] = 3;
        p[volt::index (volt::Param::output)] = -12;
        const auto low = render (p, source);
        p[volt::index (volt::Param::centaurLevel)] = 12;
        const auto high = render (p, source);
        require (harmonicRatio (high[0], 300, 9600) > harmonicRatio (low[0], 300, 9600) * 1.8,
                 "second pedal Level drives amp saturation before the amp");
    }
    std::puts ("PASS  two independent Levels act at distinct points ahead of the amp");

    // Exercise all six routings and all eight on/off combinations. Moving a
    // bypassed pedal cannot affect the relative order or sound of active pedals.
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        constexpr std::array<volt::Param, 3> switches {
            volt::Param::driveEnabled, volt::Param::centaurEnabled, volt::Param::ratEnabled
        };
        auto p = neutral();
        p[volt::index (volt::Param::drive)] = 3;
        p[volt::index (volt::Param::driveTone)] = 6;
        p[volt::index (volt::Param::centaurDrive)] = 4;
        p[volt::index (volt::Param::centaurTone)] = 4.7f;
        p[volt::index (volt::Param::centaurLevel)] = 1;
        p[volt::index (volt::Param::ratDrive)] = 4.5f;
        p[volt::index (volt::Param::ratTone)] = 3.8f;
        p[volt::index (volt::Param::ratLevel)] = -4;
        p[volt::index (volt::Param::ampGain)] = 1;
        p[volt::index (volt::Param::output)] = -12;
        auto source = sine (static_cast<int> (rate * 0.08), rate, 110, 0.12f);
        for (std::size_t i = 0; i < source[0].size(); ++i)
        {
            const auto harmonic = static_cast<float> (
                0.03 * std::sin (6.283185307179586 * 330.0 * i / rate)
                + 0.02 * std::sin (6.283185307179586 * 997.0 * i / rate));
            source[0][i] += harmonic; source[1][i] += harmonic;
        }
        const auto first = static_cast<int> (rate * 0.03);
        for (int state = 0; state < 8; ++state)
        {
            for (int pedal = 0; pedal < 3; ++pedal)
                p[volt::index (switches[static_cast<std::size_t> (pedal)])]
                    = static_cast<float> ((state >> pedal) & 1);
            std::array<Audio, 6> sounds;
            std::array<int, 6> activeOrders {};
            for (std::size_t order = 0; order < volt::pedalOrders.size(); ++order)
            {
                p[volt::index (volt::Param::pedalOrder)] = static_cast<float> (order);
                sounds[order] = render (p, source, rate);
                for (const auto pedal : volt::pedalOrders[order])
                    if (((state >> pedal) & 1) != 0)
                        activeOrders[order] = activeOrders[order] * 4 + pedal + 1;
                require (bounded (sounds[order]) && energy (sounds[order][0], first) > 0.001,
                         "six orders by eight switch states produce bounded audio at all rates");
            }
            bool identicalActiveOrders = true, changedActiveOrders = true;
            for (std::size_t a = 0; a < sounds.size(); ++a)
                for (std::size_t b = a + 1; b < sounds.size(); ++b)
                    if (activeOrders[a] == activeOrders[b])
                        identicalActiveOrders = identicalActiveOrders && sounds[a] == sounds[b];
                    else
                        changedActiveOrders = changedActiveOrders
                            && relativeDifference (sounds[a], sounds[b], first) > 0.000001;
            require (identicalActiveOrders, "moving bypassed pedals preserves the exact active signal path");
            if (state == 3 || state == 5 || state == 6 || state == 7)
                require (changedActiveOrders, "changing active pedal order produces a distinct waveform");
        }
    }
    std::puts ("PASS  6 orders x 8 switch combinations, active-order differences and bypass invariance at four rates");

    // Controls belong to pedals, not their positions. Each active Level affects
    // the sound; the full control set of any disabled pedal is neutral.
    {
        constexpr std::array<volt::Param, 3> switches {
            volt::Param::driveEnabled, volt::Param::centaurEnabled, volt::Param::ratEnabled
        };
        constexpr std::array<volt::Param, 3> gains {
            volt::Param::drive, volt::Param::centaurDrive, volt::Param::ratDrive
        };
        constexpr std::array<volt::Param, 3> tones {
            volt::Param::driveTone, volt::Param::centaurTone, volt::Param::ratTone
        };
        constexpr std::array<volt::Param, 3> levels {
            volt::Param::driveLevel, volt::Param::centaurLevel, volt::Param::ratLevel
        };
        auto p = neutral();
        for (const auto parameter : switches) p[volt::index (parameter)] = 1;
        p[volt::index (volt::Param::drive)] = 1;
        p[volt::index (volt::Param::centaurDrive)] = 2;
        p[volt::index (volt::Param::ratDrive)] = 3;
        p[volt::index (volt::Param::ratLevel)] = -6;
        p[volt::index (volt::Param::ampGain)] = 2;
        p[volt::index (volt::Param::output)] = -12;
        const auto source = sine (9600, 48000, 300, 0.02f);
        const auto reference = render (p, source);
        for (const auto level : levels)
        {
            auto changed = p; changed[volt::index (level)] += 9;
            require (relativeDifference (render (changed, source), reference, 4800) > 0.001,
                     "each of three active pedal Levels independently changes sound");
        }
        for (int order = 0; order < 6; ++order)
        {
            p[volt::index (volt::Param::pedalOrder)] = static_cast<float> (order);
            for (std::size_t pedal = 0; pedal < switches.size(); ++pedal)
            {
                auto off = p; off[volt::index (switches[pedal])] = 0;
                auto changed = off;
                changed[volt::index (gains[pedal])] = 10;
                changed[volt::index (tones[pedal])] = 0;
                changed[volt::index (levels[pedal])] = 18;
                if (pedal == 0) changed[volt::index (volt::Param::driveModel)] = 2;
                require (render (off, source) == render (changed, source),
                         "disabled pedal controls are neutral at every routing position");
            }
            auto off = p;
            for (const auto parameter : switches) off[volt::index (parameter)] = 0;
            auto changed = off;
            for (std::size_t pedal = 0; pedal < switches.size(); ++pedal)
            {
                changed[volt::index (gains[pedal])] = 10;
                changed[volt::index (tones[pedal])] = 0;
                changed[volt::index (levels[pedal])] = 18;
            }
            require (render (off, source) == render (changed, source),
                     "all three bypassed pedals ignore controls in every order");
        }
    }
    std::puts ("PASS  three independent Levels and pedal-owned controls across all positions");

    // Sustained guitar-like excitation exercises the new preset's complete
    // chain and stereo effects beyond a short note or impulse.
    {
        auto source = sine (240000, 48000, 110, 0.3f);
        for (std::size_t i = 0; i < source[0].size(); ++i)
        {
            const auto envelope = static_cast<float> (std::exp (-4.0 * (i % 24000) / 24000.0));
            const auto harmonic = 0.08f * static_cast<float> (std::sin (6.283185307179586 * 330.0 * i / 48000.0));
            source[0][i] = source[1][i] = (source[0][i] + harmonic) * envelope;
        }
        const auto stacked = render (volt::factoryPresets[7].values, source);
        require (bounded (stacked) && energy (stacked[0], 48000) > 1.0,
                 "five-second TS9 plus Centaur factory tone remains stable and audible");
        const auto triple = render (volt::factoryPresets[8].values, source);
        require (bounded (triple) && energy (triple[0], 48000) > 1.0,
                 "five-second triple-pedal factory tone remains stable and audible");
        for (int model = 0; model < 3; ++model)
        {
            auto p = volt::factoryPresets[7].values;
            p[volt::index (volt::Param::driveModel)] = static_cast<float> (model);
            p[volt::index (volt::Param::ampModel)] = static_cast<float> (model);
            p[volt::index (volt::Param::input)] = 24;
            p[volt::index (volt::Param::drive)] = 10;
            p[volt::index (volt::Param::driveLevel)] = 18;
            p[volt::index (volt::Param::centaurDrive)] = 10;
            p[volt::index (volt::Param::centaurLevel)] = 18;
            p[volt::index (volt::Param::ratEnabled)] = 1;
            p[volt::index (volt::Param::ratDrive)] = 10;
            p[volt::index (volt::Param::ratLevel)] = 18;
            p[volt::index (volt::Param::ampGain)] = 10;
            p[volt::index (volt::Param::output)] = 6;
            const auto extreme = render (p, source);
            require (bounded (extreme) && energy (extreme[0], 48000) > 1.0,
                     "sustained maximum three-pedal gain and boosts remain finite and bounded");
        }
    }
    std::puts ("PASS  five-second stacked presets and sustained maximum three-pedal gain");

    // Boutique clean maintains more level dynamics than cascaded modern gain.
    {
        std::array<double, 3> dynamics {};
        for (int amp = 0; amp < 3; ++amp)
        {
            auto p = neutral(); p[volt::index (volt::Param::ampModel)] = static_cast<float> (amp);
            p[volt::index (volt::Param::ampGain)] = 4;
            volt::DspEngine quiet, loud; quiet.setParameters (p); loud.setParameters (p);
            quiet.prepare (48000, 256); loud.prepare (48000, 256);
            auto a = sine (19200, 48000, 220, 0.005f), b = sine (19200, 48000, 220, 0.1f);
            process (quiet, a); process (loud, b);
            dynamics[static_cast<std::size_t> (amp)] = energy (b[0], 9600) / energy (a[0], 9600);
        }
        require (dynamics[0] > dynamics[1] * 1.5 && dynamics[1] > dynamics[2] * 1.2,
                 "boutique, British crunch and modern gain have progressively stronger compression");
    }
    std::puts ("PASS  amp voicings retain distinct input-level dynamics");

    // Model, gain, tone and boost automation at their extremes stays stable.
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        volt::DspEngine engine; engine.prepare (rate, 128);
        auto p = neutral(); p[volt::index (volt::Param::driveEnabled)] = 1;
        auto audio = sine (128, rate, 330, 0.8f);
        bool bounded = true;
        for (int change = 0; change < 72; ++change)
        {
            p[volt::index (volt::Param::driveModel)] = static_cast<float> (change % 3);
            p[volt::index (volt::Param::ampModel)] = static_cast<float> ((change / 3) % 3);
            p[volt::index (volt::Param::drive)] = change % 2 == 0 ? 0.0f : 10.0f;
            p[volt::index (volt::Param::driveTone)] = change % 2 == 0 ? 10.0f : 0.0f;
            p[volt::index (volt::Param::driveLevel)] = change % 2 == 0 ? 18.0f : -18.0f;
            p[volt::index (volt::Param::driveEnabled)] = change % 4 == 0 ? 0.0f : 1.0f;
            p[volt::index (volt::Param::centaurEnabled)] = change % 3 == 0 ? 0.0f : 1.0f;
            p[volt::index (volt::Param::centaurDrive)] = change % 2 == 0 ? 10.0f : 0.0f;
            p[volt::index (volt::Param::centaurTone)] = change % 2 == 0 ? 0.0f : 10.0f;
            p[volt::index (volt::Param::centaurLevel)] = change % 2 == 0 ? 18.0f : -18.0f;
            p[volt::index (volt::Param::ratEnabled)] = change % 4 == 0 ? 0.0f : 1.0f;
            p[volt::index (volt::Param::ratDrive)] = change % 2 == 0 ? 0.0f : 10.0f;
            p[volt::index (volt::Param::ratTone)] = change % 2 == 0 ? 10.0f : 0.0f;
            p[volt::index (volt::Param::ratLevel)] = change % 2 == 0 ? -18.0f : 18.0f;
            p[volt::index (volt::Param::pedalOrder)] = static_cast<float> ((change * 5) % 6);
            p[volt::index (volt::Param::ampGain)] = change % 2 == 0 ? 10.0f : 0.0f;
            for (std::size_t i = 0; i < audio[0].size(); ++i)
                audio[0][i] = audio[1][i] = 0.8f * static_cast<float> (std::sin (
                    6.283185307179586 * 330.0 * (change * 128 + i) / rate));
            engine.setParameters (p); process (engine, audio, 128);
            for (const auto& channel : audio) for (const auto value : channel)
                bounded = bounded && std::isfinite (value) && std::abs (value) <= 1.0f;
        }
        require (bounded, "extreme drive/amp automation stays finite at every supported sample rate");
    }
    std::puts ("PASS  rapid routing, three-pedal controls and amp automation at four sample rates");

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
    volt::DspEngine engine; engine.setParameters (volt::factoryPresets[8].values); engine.prepare (48000, 256);
    auto benchmark = sine (240000, 48000, 110, 0.3f); process (engine, benchmark, 256);
    const auto elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    std::printf ("PASS  %d checks; 5s three-pedal stereo/48kHz rendered in %.3fs (%.1fx realtime, this machine only)\n", checks, elapsed, 5.0 / elapsed);
    return 0;
}
