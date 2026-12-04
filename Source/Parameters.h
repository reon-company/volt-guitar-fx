#pragma once

#include <array>
#include <cstddef>

namespace volt
{
enum class Param : std::size_t
{
    input, gateThreshold, gateEnabled, drive, driveTone, driveEnabled,
    ampGain, ampModel, bass, mid, treble, cabModel, cabEnabled,
    delayTime, delayFeedback, delayMix, delayEnabled,
    reverbSize, reverbMix, reverbEnabled, output, bypass,
    driveModel, driveLevel,
    centaurEnabled, centaurDrive, centaurTone, centaurLevel,
    ratEnabled, ratDrive, ratTone, ratLevel, pedalOrder, count
};

struct ParameterSpec
{
    const char* id;
    const char* name;
    const char* unit;
    float minimum, maximum, initial, step;
    enum Kind { continuous, boolean, ampChoice, cabChoice, driveChoice, orderChoice } kind;
};

inline constexpr std::size_t parameterCount = static_cast<std::size_t>(Param::count);
inline constexpr std::array<ParameterSpec, parameterCount> parameterSpecs {{
    { "input",         "Input",           "dB", -24, 24, 0, 0.1f, ParameterSpec::continuous },
    { "gateThreshold", "Gate threshold",  "dB", -80,-15,-62, 0.1f, ParameterSpec::continuous },
    { "gateEnabled",   "Noise gate",      "",     0, 1, 1, 1, ParameterSpec::boolean },
    { "drive",         "Drive",           "",     0,10, 2.5f, 0.01f, ParameterSpec::continuous },
    { "driveTone",     "Drive tone",      "",     0,10, 5, 0.01f, ParameterSpec::continuous },
    { "driveEnabled",  "Overdrive",       "",     0, 1, 1, 1, ParameterSpec::boolean },
    { "ampGain",       "Amp gain",        "",     0,10, 4, 0.01f, ParameterSpec::continuous },
    { "ampModel",      "Amp model",       "",     0, 2, 1, 1, ParameterSpec::ampChoice },
    { "bass",          "Bass",            "dB", -12,12, 0, 0.1f, ParameterSpec::continuous },
    { "mid",           "Mid",             "dB", -12,12, 0, 0.1f, ParameterSpec::continuous },
    { "treble",        "Treble",          "dB", -12,12, 0, 0.1f, ParameterSpec::continuous },
    { "cabModel",      "Cabinet",         "",     0, 2, 1, 1, ParameterSpec::cabChoice },
    { "cabEnabled",    "Cabinet enabled", "",     0, 1, 1, 1, ParameterSpec::boolean },
    { "delayTime",     "Delay time",      "ms",  40,1000,380, 1, ParameterSpec::continuous },
    { "delayFeedback", "Delay feedback",  "%",    0,85, 30, 0.1f, ParameterSpec::continuous },
    { "delayMix",      "Delay mix",       "%",    0,60, 18, 0.1f, ParameterSpec::continuous },
    { "delayEnabled",  "Delay enabled",   "",     0, 1, 0, 1, ParameterSpec::boolean },
    { "reverbSize",    "Reverb size",     "%",    0,100,45, 0.1f, ParameterSpec::continuous },
    { "reverbMix",     "Reverb mix",      "%",    0,60, 14, 0.1f, ParameterSpec::continuous },
    { "reverbEnabled", "Reverb enabled",  "",     0, 1, 1, 1, ParameterSpec::boolean },
    { "output",        "Output",          "dB", -36, 6,-12, 0.1f, ParameterSpec::continuous },
    { "bypass",        "Bypass",          "",     0, 1, 0, 1, ParameterSpec::boolean },
    { "driveModel",    "Drive model",     "",     0, 2, 0, 1, ParameterSpec::driveChoice },
    { "driveLevel",    "Drive level",     "dB", -18,18, 0, 0.1f, ParameterSpec::continuous },
    { "centaurEnabled", "Centaur enabled", "",    0, 1, 0, 1, ParameterSpec::boolean },
    { "centaurDrive",   "Centaur drive",   "",    0,10, 2.5f, 0.01f, ParameterSpec::continuous },
    { "centaurTone",    "Centaur tone",    "",    0,10, 5, 0.01f, ParameterSpec::continuous },
    { "centaurLevel",   "Centaur level",   "dB",-18,18, 0, 0.1f, ParameterSpec::continuous },
    { "ratEnabled",     "RAT enabled",     "",    0, 1, 0, 1, ParameterSpec::boolean },
    { "ratDrive",       "RAT drive",       "",    0,10, 5, 0.01f, ParameterSpec::continuous },
    { "ratTone",        "RAT tone",        "",    0,10, 4.5f, 0.01f, ParameterSpec::continuous },
    { "ratLevel",       "RAT level",       "dB",-18,18, 0, 0.1f, ParameterSpec::continuous },
    { "pedalOrder",     "Pedal order",     "",    0, 5, 0, 1, ParameterSpec::orderChoice }
}};

using ParameterValues = std::array<float, parameterCount>;
constexpr std::size_t index (Param param) noexcept { return static_cast<std::size_t>(param); }
inline constexpr ParameterValues defaultValues() noexcept
{
    ParameterValues result {};
    for (std::size_t i = 0; i < parameterCount; ++i) result[i] = parameterSpecs[i].initial;
    return result;
}

inline constexpr std::array<const char*, 3> ampNames { "Two-Rock Style", "Marshall Style", "Mesa/Boogie Style" };
inline constexpr std::array<const char*, 3> ampTargets { "Classic Reverb", "JCM800", "Dual Rectifier" };
inline constexpr std::array<const char*, 3> driveNames { "TS9 Style", "Centaur Style", "RAT Style" };
inline constexpr std::array<const char*, 6> pedalOrderNames {
    "Drive 1 > Centaur > RAT", "Drive 1 > RAT > Centaur",
    "Centaur > Drive 1 > RAT", "Centaur > RAT > Drive 1",
    "RAT > Drive 1 > Centaur", "RAT > Centaur > Drive 1"
};
inline constexpr std::array<std::array<int, 3>, 6> pedalOrders {{
    { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 },
    { 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 }
}};
inline constexpr std::array<const char*, 3> cabNames { "Open 1x12", "Vintage 2x12", "Modern 4x12" };
}
