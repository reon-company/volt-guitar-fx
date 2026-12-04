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
            set(Param::ampModel,0); set(Param::ampGain,2.0f); set(Param::driveEnabled,0);
            set(Param::driveModel,1); set(Param::driveLevel,0);
            set(Param::gateThreshold,-66); set(Param::cabModel,0); set(Param::bass,0.8f);
            set(Param::mid,-0.8f); set(Param::treble,1.5f); set(Param::reverbMix,18);
            set(Param::reverbSize,45); set(Param::output,-5); break;
        case 1:
            set(Param::ampModel,0); set(Param::ampGain,4.2f); set(Param::drive,2.5f);
            set(Param::driveModel,1); set(Param::driveTone,5.2f); set(Param::driveLevel,2.0f); set(Param::bass,1);
            set(Param::mid,1.2f); set(Param::treble,1); set(Param::reverbMix,12);
            set(Param::output,-7.5f); break;
        case 2:
            set(Param::ampModel,1); set(Param::ampGain,5.8f); set(Param::drive,1.4f); set(Param::driveTone,5.5f);
            set(Param::driveModel,0); set(Param::driveLevel,1.5f);
            set(Param::bass,1); set(Param::mid,2); set(Param::treble,1.8f);
            set(Param::reverbMix,8); set(Param::reverbSize,30); set(Param::output,-11); break;
        case 3:
            set(Param::ampModel,2); set(Param::ampGain,6.4f); set(Param::drive,1.2f);
            set(Param::driveModel,0); set(Param::driveLevel,4.0f);
            set(Param::driveTone,5.2f); set(Param::bass,2); set(Param::mid,1);
            set(Param::treble,0.5f); set(Param::cabModel,2); set(Param::gateThreshold,-56);
            set(Param::delayEnabled,1); set(Param::delayTime,330); set(Param::delayFeedback,25);
            set(Param::delayMix,17); set(Param::reverbMix,15); set(Param::output,-12.5f); break;
        case 4:
            set(Param::ampModel,0); set(Param::ampGain,2.4f); set(Param::driveEnabled,0);
            set(Param::driveModel,1); set(Param::driveLevel,0);
            set(Param::cabModel,0); set(Param::mid,-1); set(Param::treble,1.8f);
            set(Param::delayEnabled,1); set(Param::delayTime,520); set(Param::delayFeedback,44);
            set(Param::delayMix,32); set(Param::reverbMix,36); set(Param::reverbSize,82);
            set(Param::output,-8); break;
        case 5:
            set(Param::ampModel,1); set(Param::ampGain,4.5f); set(Param::drive,6.8f);
            set(Param::driveModel,2); set(Param::driveLevel,-2.0f);
            set(Param::driveTone,3.8f); set(Param::cabModel,2); set(Param::gateThreshold,-48);
            set(Param::bass,1.8f); set(Param::mid,-1.0f); set(Param::treble,0.6f);
            set(Param::reverbMix,6); set(Param::reverbSize,25); set(Param::output,-11); break;
        case 6:
            set(Param::ampModel,0); set(Param::ampGain,4.0f); set(Param::drive,3.2f); set(Param::driveTone,4.2f);
            set(Param::driveModel,0); set(Param::driveLevel,2.0f);
            set(Param::gateThreshold,-64); set(Param::bass,1.5f); set(Param::mid,2.2f);
            set(Param::treble,-1.2f); set(Param::reverbMix,9); set(Param::output,-8.5f); break;
        case 7:
            set(Param::driveEnabled,1); set(Param::driveModel,0); set(Param::drive,2.0f);
            set(Param::driveTone,4.8f); set(Param::driveLevel,0);
            set(Param::centaurEnabled,1); set(Param::centaurDrive,1.5f);
            set(Param::centaurTone,5.5f); set(Param::centaurLevel,2.0f);
            set(Param::ampModel,0); set(Param::ampGain,3.2f); set(Param::bass,0.5f);
            set(Param::mid,1.0f); set(Param::treble,0.5f); set(Param::reverbMix,12);
            set(Param::reverbSize,40); set(Param::output,-10); break;
        case 8:
            set(Param::driveEnabled,1); set(Param::driveModel,0); set(Param::drive,1.5f);
            set(Param::driveTone,5.2f); set(Param::driveLevel,-2);
            set(Param::centaurEnabled,1); set(Param::centaurDrive,1.2f);
            set(Param::centaurTone,5.5f); set(Param::centaurLevel,-1);
            set(Param::ratEnabled,1); set(Param::ratDrive,3.5f);
            set(Param::ratTone,4.2f); set(Param::ratLevel,-5);
            set(Param::pedalOrder,0); set(Param::ampModel,0); set(Param::ampGain,2.2f);
            set(Param::bass,1); set(Param::mid,0.5f); set(Param::treble,-0.5f);
            set(Param::cabModel,1); set(Param::gateThreshold,-58);
            set(Param::reverbMix,8); set(Param::reverbSize,35); set(Param::output,-9); break;
        default: break;
    }
    return p;
}

inline constexpr std::array<FactoryPreset, 9> factoryPresets {{
    { "Two-Rock Clean", "Boutique headroom and open clean response", makePreset(0) },
    { "Centaur Edge", "Blended boost into touch-sensitive boutique break-up", makePreset(1) },
    { "Marshall Crunch", "TS-style tightening into upper-mid British crunch", makePreset(2) },
    { "Mesa Lead", "Cascaded modern high gain and stereo echo", makePreset(3) },
    { "Ambient Two-Rock", "Boutique clean, long echoes and spacious reverb", makePreset(4) },
    { "RAT Tight Metal", "Hard-clipped distortion into British gain", makePreset(5) },
    { "TS9 Blues", "Mid-focused soft clipping and rounded boutique drive", makePreset(6) },
    { "TS9 + Centaur", "Mid-focused overdrive into an independent Centaur boost", makePreset(7) },
    { "TS9 + Centaur + RAT", "Three independent pedals stacked into boutique headroom", makePreset(8) }
}};
}
