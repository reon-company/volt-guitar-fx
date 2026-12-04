#pragma once
#include "Parameters.h"

namespace volt
{
struct FactoryPreset { const char* name; const char* description; ParameterValues values; };

inline constexpr ParameterValues makePreset (int preset) noexcept
{
    auto p = defaultValues();
    const auto set = [&p] (Param id, float v) { p[index(id)] = v; };
    switch (preset)
    {
        case 0:
            set(Param::ampModel,0); set(Param::ampGain,2.2f); set(Param::driveEnabled,0);
            set(Param::gateThreshold,-66); set(Param::cabModel,0); set(Param::bass,0.8f);
            set(Param::mid,-0.8f); set(Param::treble,1.5f); set(Param::reverbMix,18);
            set(Param::reverbSize,45); set(Param::output,-5); break;
        case 1:
            set(Param::ampGain,2.8f); set(Param::drive,1.8f); set(Param::bass,1);
            set(Param::mid,1.2f); set(Param::treble,1); set(Param::reverbMix,12);
            set(Param::output,-10); break;
        case 2:
            set(Param::ampGain,6); set(Param::drive,2.8f); set(Param::driveTone,5.4f);
            set(Param::bass,1); set(Param::mid,2); set(Param::treble,1.8f);
            set(Param::reverbMix,8); set(Param::reverbSize,30); set(Param::output,-12); break;
        case 3:
            set(Param::ampModel,2); set(Param::ampGain,6.3f); set(Param::drive,3);
            set(Param::driveTone,5.5f); set(Param::bass,2); set(Param::mid,1);
            set(Param::treble,0.5f); set(Param::cabModel,2); set(Param::gateThreshold,-56);
            set(Param::delayEnabled,1); set(Param::delayTime,330); set(Param::delayFeedback,25);
            set(Param::delayMix,17); set(Param::reverbMix,15); set(Param::output,-14); break;
        case 4:
            set(Param::ampModel,0); set(Param::ampGain,2.2f); set(Param::driveEnabled,0);
            set(Param::cabModel,0); set(Param::mid,-1); set(Param::treble,1.8f);
            set(Param::delayEnabled,1); set(Param::delayTime,520); set(Param::delayFeedback,44);
            set(Param::delayMix,32); set(Param::reverbMix,36); set(Param::reverbSize,82);
            set(Param::output,-8); break;
        case 5:
            set(Param::ampModel,2); set(Param::ampGain,8); set(Param::drive,4);
            set(Param::driveTone,6); set(Param::cabModel,2); set(Param::gateThreshold,-48);
            set(Param::bass,1.8f); set(Param::mid,-1.5f); set(Param::treble,1);
            set(Param::reverbMix,6); set(Param::reverbSize,25); set(Param::output,-14); break;
        case 6:
            set(Param::ampGain,3.8f); set(Param::drive,2.3f); set(Param::driveTone,3.8f);
            set(Param::gateThreshold,-64); set(Param::bass,1.5f); set(Param::mid,3);
            set(Param::treble,-2); set(Param::reverbMix,9); set(Param::output,-11); break;
        default: break;
    }
    return p;
}

inline constexpr std::array<FactoryPreset, 7> factoryPresets {{
    { "Glass Bloom", "Open, spacious clean tone", makePreset(0) },
    { "Edge of Breakup", "Light touch-sensitive crunch", makePreset(1) },
    { "Brit Rhythm", "Mid-forward rhythm overdrive", makePreset(2) },
    { "Modern Lead", "Sustaining lead with a stereo echo", makePreset(3) },
    { "Ambient Glass", "Clean echoes and a wide reverb tail", makePreset(4) },
    { "Tight Metal", "Focused high-gain rhythm", makePreset(5) },
    { "Warm Blues", "Rounded upper end and forward mids", makePreset(6) }
}};
}
