#include "../Source/DspEngine.h"
#include "../Source/FactoryPresets.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// This source synthesizes a plucked-string test phrase. It does not claim to be
// a recording of an electric guitar, pickup, amplifier, or cabinet.
namespace
{
constexpr double pi = 3.14159265358979323846;
constexpr int sampleRate = 48000, durationSeconds = 12;
using Audio = std::array<std::vector<float>, 2>;

void little16 (std::ostream& stream, std::uint16_t x)
{
    const char bytes[] { static_cast<char> (x & 255u), static_cast<char> ((x >> 8u) & 255u) };
    stream.write (bytes, 2);
}
void little32 (std::ostream& stream, std::uint32_t x)
{
    const char bytes[] { static_cast<char> (x & 255u), static_cast<char> ((x >> 8u) & 255u),
                         static_cast<char> ((x >> 16u) & 255u), static_cast<char> ((x >> 24u) & 255u) };
    stream.write (bytes, 4);
}
void writeWav (const std::filesystem::path& path, const Audio& audio)
{
    std::ofstream file (path, std::ios::binary);
    if (! file) throw std::runtime_error ("Cannot open WAV output: " + path.string());
    const auto bytes = static_cast<std::uint32_t> (audio[0].size() * 4);
    file.write ("RIFF", 4); little32 (file, bytes + 36); file.write ("WAVEfmt ", 8);
    little32 (file, 16); little16 (file, 1); little16 (file, 2); little32 (file, sampleRate);
    little32 (file, sampleRate * 4); little16 (file, 4); little16 (file, 16);
    file.write ("data", 4); little32 (file, bytes);
    for (std::size_t i = 0; i < audio[0].size(); ++i)
        for (std::size_t c = 0; c < 2; ++c)
        {
            const auto value = static_cast<std::int16_t> (std::lround (std::clamp (audio[c][i], -1.0f, 1.0f) * 32767.0f));
            little16 (file, static_cast<std::uint16_t> (value));
        }
    if (! file) throw std::runtime_error ("Failed writing WAV output: " + path.string());
}
void pluck (Audio& result, double start, double frequency, double velocity, double decay)
{
    const auto offset = static_cast<int> (start * sampleRate);
    const auto available = std::min (static_cast<int> (sampleRate * 2.5), static_cast<int> (result[0].size()) - offset);
    std::uint32_t random = 0x8e35a13bu + static_cast<std::uint32_t> (offset);
    float previousNoise = 0.0f;
    for (int i = 0; i < available; ++i)
    {
        const auto time = i / static_cast<double> (sampleRate);
        double sample = 0.0;
        for (int harmonic = 1; harmonic <= 16; ++harmonic)
        {
            const auto hz = frequency * harmonic * std::sqrt (1.0 + 0.00006 * harmonic * harmonic);
            const auto amplitude = std::sin (pi * harmonic * 0.18) / std::pow (harmonic, 1.22);
            sample += amplitude * std::sin (2.0 * pi * hz * time) * std::exp (-time * (1.0 + harmonic * 0.16) / decay);
        }
        random = random * 1664525u + 1013904223u;
        const auto noise = static_cast<float> (static_cast<int> (random >> 8u) - 8388608) / 8388608.0f;
        sample += (noise - previousNoise) * 0.06 * std::exp (-time * 280.0);
        previousNoise = noise;
        sample *= velocity * (1.0 - std::exp (-time * 1500.0));
        const auto index = static_cast<std::size_t> (offset + i);
        result[0][index] += static_cast<float> (sample);
        result[1][index] += static_cast<float> (sample);
    }
}
Audio synthesize()
{
    Audio result { std::vector<float> (sampleRate * durationSeconds), std::vector<float> (sampleRate * durationSeconds) };
    constexpr std::array<double, 8> notes { 110.0, 164.813778, 220.0, 261.625565, 329.627557, 261.625565, 220.0, 164.813778 };
    for (std::size_t i = 0; i < notes.size(); ++i) pluck (result, 0.25 + i * 0.32, notes[i], 0.44, 0.62);
    constexpr std::array<double, 4> roots { 82.406889, 97.998859, 110.0, 73.416192 };
    for (std::size_t i = 0; i < roots.size(); ++i)
        for (int stroke = 0; stroke < 2; ++stroke)
        {
            const auto start = 3.05 + i * 0.70 + stroke * 0.26;
            pluck (result, start, roots[i], 0.38, stroke == 0 ? 0.19 : 0.30);
            pluck (result, start + 0.004, roots[i] * 1.5, 0.22, 0.28);
            pluck (result, start + 0.008, roots[i] * 2.0, 0.18, 0.27);
        }
    pluck (result, 6.10, 220.0, 0.34, 0.85);
    pluck (result, 6.65, 293.664768, 0.35, 0.75);
    pluck (result, 7.20, 329.627557, 0.38, 1.0);
    float peak = 0;
    for (const auto value : result[0]) peak = std::max (peak, std::abs (value));
    const auto gain = peak > 0 ? 0.55f / peak : 1.0f;
    for (auto& channel : result) for (auto& value : channel) value *= gain;
    return result;
}
}
int main (int argc, char** argv)
{
    try
    {
        const std::filesystem::path destination = argc > 1 ? argv[1] : "demo-audio";
        std::filesystem::create_directories (destination);
        const auto dry = synthesize();
        writeWav (destination / "00_synthetic_plucked_dry.wav", dry);
        constexpr std::array<int, 4> presets { 0, 2, 3, 4 };
        constexpr std::array<const char*, 4> filenames { "01_two_rock_clean.wav", "02_marshall_crunch.wav", "03_mesa_lead.wav", "04_ambient_two_rock.wav" };
        for (std::size_t item = 0; item < presets.size(); ++item)
        {
            const auto& preset = volt::factoryPresets[static_cast<std::size_t> (presets[item])];
            volt::DspEngine engine; engine.setParameters (preset.values); engine.prepare (sampleRate, 256);
            auto wet = dry;
            for (std::size_t offset = 0; offset < wet[0].size(); offset += 256)
            {
                float* pointers[] { wet[0].data() + offset, wet[1].data() + offset };
                engine.process (pointers, 2, static_cast<int> (std::min<std::size_t> (256, wet[0].size() - offset)));
            }
            writeWav (destination / filenames[item], wet);
            std::cout << "Rendered " << preset.name << " -> " << filenames[item] << '\n';
        }
        std::ofstream note (destination / "ABOUT_DEMOS.txt");
        note << "VOLT Guitar FX - synthesized test phrase\n\n"
             << "These WAV files use a computer-synthesized plucked-string input, not a recorded electric guitar.\n"
             << "00 is the identical dry source. 01-04 run that source through the actual shared C++ DSP engine\n"
             << "and the corresponding factory preset, at 48 kHz / stereo / PCM16.\n"
             << "Wet files retain each preset's output level; they are not loudness normalized.\n"
             << "The effects path has 32 samples of declared FIR latency (about 0.67 ms at 48 kHz).\n"
             << "The final seconds let the delay/reverb tail decay. Real pickup/audio-interface recordings\n"
             << "and DAW listening tests on macOS are still needed to judge the final playing experience.\n";
        return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
