#include "Tuner.h"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace allocationProbe
{
thread_local bool enabled = false;
thread_local std::size_t count = 0;
}

void* operator new (std::size_t size)
{
    if (allocationProbe::enabled) ++allocationProbe::count;
    if (void* result = std::malloc (size == 0 ? 1 : size)) return result;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t size) { return ::operator new (size); }
void operator delete (void* pointer) noexcept { std::free (pointer); }
void operator delete[] (void* pointer) noexcept { std::free (pointer); }
void operator delete (void* pointer, std::size_t) noexcept { std::free (pointer); }
void operator delete[] (void* pointer, std::size_t) noexcept { std::free (pointer); }

namespace
{
int checks = 0;
constexpr double pi = 3.14159265358979323846;

void require (bool ok, const std::string& message)
{
    ++checks;
    if (! ok) throw std::runtime_error (message);
}

std::vector<float> tone (double rate, double frequency, bool guitar = false)
{
    std::vector<float> samples (static_cast<std::size_t> (rate * 0.40));
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const auto time = static_cast<double> (i) / rate;
        const auto phase = 2.0 * pi * frequency * time;
        const auto value = guitar
            ? (0.45 * std::sin (phase) + 0.60 * std::sin (2.0 * phase + 0.2)
               + 0.27 * std::sin (3.0 * phase - 0.3) + 0.15 * std::sin (4.0 * phase))
                * std::exp (-time / 0.8)
            : std::sin (phase);
        samples[i] = static_cast<float> (0.22 * value);
    }
    return samples;
}

float analyse (double rate, const std::vector<float>& samples)
{
    volt::PitchDetector detector;
    detector.setSampleRate (rate);
    for (std::size_t position = 0; position < samples.size(); position += 137)
        detector.push (samples.data() + position, std::min<std::size_t> (137, samples.size() - position));
    return detector.getFrequencyHz();
}

void checkTone (double rate, double target, bool guitar)
{
    const auto measured = analyse (rate, tone (rate, target, guitar));
    const auto cents = measured > 0.0f ? 1200.0 * std::log2 (measured / target) : 99999.0;
    require (std::abs (cents) < 2.0, "Pitch error rate=" + std::to_string (rate)
             + " expected=" + std::to_string (target) + " measured=" + std::to_string (measured)
             + " cents=" + std::to_string (cents) + (guitar ? " harmonics" : " sine"));
}

void testPitches()
{
    const double strings[] = { 61.73541266, 73.41619198, 82.40688923, 110.0,
                               146.83238396, 195.99771799, 246.94165063, 329.62755691,
                               440.0, 659.25511383, 1318.51022765 };
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (double target : strings)
        {
            checkTone (rate, target, false);
            checkTone (rate, target * std::pow (2.0, -13.0 / 1200.0), true);
            checkTone (rate, target * std::pow (2.0, 17.0 / 1200.0), true);
        }
}

void testRejectionsAndReset()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        std::vector<float> silence (static_cast<std::size_t> (rate * 0.4), 0.0f);
        require (analyse (rate, silence) == 0.0f, "Silence produces no note");
        std::fill (silence.begin(), silence.end(), 0.2f);
        require (analyse (rate, silence) == 0.0f, "DC produces no note");
        std::mt19937 random (42);
        std::uniform_real_distribution<float> noise (-0.2f, 0.2f);
        for (auto& value : silence) value = noise (random);
        require (analyse (rate, silence) == 0.0f, "Unpitched noise produces no note");
        require (analyse (rate, tone (rate, 25.0)) == 0.0f, "Below-range tone is rejected");
        require (analyse (rate, tone (rate, 2000.0)) == 0.0f, "Above-range tone is rejected");

        volt::PitchDetector detector;
        detector.setSampleRate (rate);
        const auto guitar = tone (rate, 110.0, true);
        detector.push (guitar.data(), guitar.size());
        require (detector.getFrequencyHz() > 100.0f, "Signal locks before reset");
        detector.setSampleRate (rate);
        require (detector.getFrequencyHz() == 0.0f, "Sample-rate setup clears old pitch");
        std::fill (silence.begin(), silence.end(), std::numeric_limits<float>::quiet_NaN());
        detector.push (silence.data(), silence.size());
        require (detector.getFrequencyHz() == 0.0f, "Nonfinite input is rejected");
        detector.push (guitar.data(), guitar.size());
        require (detector.getFrequencyHz() > 100.0f, "Detector recovers after invalid input");
        std::fill (silence.begin(), silence.end(), 0.0f);
        detector.push (silence.data(), silence.size());
        require (detector.getFrequencyHz() == 0.0f, "Silence clears a previous note");
    }
}

void testRealtimeCapture()
{
    using namespace std::chrono_literals;
    volt::Tuner tuner;
    tuner.setSampleRate (48000.0);
    const auto samples = tone (48000.0, 110.0, true);
    const auto allocationsBefore = allocationProbe::count;
    for (std::size_t position = 0; position < samples.size(); position += 256)
    {
        const auto count = static_cast<int> (std::min<std::size_t> (256, samples.size() - position));
        allocationProbe::enabled = true;
        tuner.pushMono (samples.data() + position, count);
        allocationProbe::enabled = false;
        std::this_thread::sleep_for (4ms);
    }
    require (allocationProbe::count == allocationsBefore,
             "Audio-thread pushMono performs no C++ new/new[] allocations");

    const auto deadline = std::chrono::steady_clock::now() + 300ms;
    while (tuner.getFrequencyHz() == 0.0f && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for (5ms);
    const auto captured = tuner.getFrequencyHz();
    require (captured > 0.0f && std::abs (1200.0 * std::log2 (captured / 110.0)) < 2.0,
             "Worker detects raw captured guitar input independently of playback");
    std::this_thread::sleep_for (450ms);
    require (tuner.getFrequencyHz() == 0.0f, "No-input timeout clears a stale tuner note");
    tuner.setSampleRate (96000.0);
    require (tuner.getFrequencyHz() == 0.0f, "Changing device rate hides stale worker output");

    // A full producer queue drops excess samples instead of blocking or writing
    // outside its fixed storage. These are intentionally faster than real time.
    const auto overrun = tone (96000.0, 220.0);
    for (int i = 0; i < 10; ++i)
        tuner.pushMono (overrun.data(), static_cast<int> (overrun.size()));
    tuner.pushMono (nullptr, 128);
    tuner.pushMono (overrun.data(), -1);
    require (std::isfinite (tuner.getFrequencyHz()), "Queue overload and invalid callback arguments remain safe");
}
}

int main()
{
    try
    {
        testPitches();
        testRejectionsAndReset();
        testRealtimeCapture();
        std::cout << "PASS " << checks << " tuner checks: guitar notes, detuning, harmonics, 44.1/48/96 kHz, silence/noise/range, worker capture/timeout and zero callback allocations\n";
        return 0;
    }
    catch (const std::exception& exception)
    {
        std::cerr << "FAIL " << exception.what() << '\n';
        return 1;
    }
}
