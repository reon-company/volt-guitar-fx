#pragma once

#include "Parameters.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace volt
{
// The DSP is deliberately independent of JUCE, so its numerical and real-time
// properties can be checked without loading a host. Pedals and amps are original
// algorithmic voicings inspired by broad tonal characteristics, not measured
// circuit clones. Cabinet models are filters, not measured impulse responses.
class DspEngine
{
    static constexpr int firLength = 65;
    static constexpr int latency = 32;
    static constexpr double pi = 3.14159265358979323846;

    static float finite (float x) noexcept
    {
        return std::isfinite (x) ? std::clamp (x, -32.0f, 32.0f) : 0.0f;
    }

    static float zap (float x) noexcept
    {
        return std::abs (x) < 1.0e-20f ? 0.0f : x;
    }

    static float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
    static float interpolate (float a, float b, float t) noexcept { return a + (b - a) * t; }
    static float selectModel (const std::array<float, 3>& values, float choice) noexcept
    {
        const auto position = std::clamp (choice, 0.0f, 2.0f);
        const auto left = static_cast<int> (position);
        return interpolate (values[static_cast<std::size_t> (left)],
                            values[static_cast<std::size_t> (std::min (2, left + 1))],
                            position - static_cast<float> (left));
    }

    struct Fir
    {
        std::array<float, firLength> data {};
        int write = 0;
        void reset() noexcept { data.fill (0.0f); write = 0; }
        float tick (float x, const std::array<float, firLength>& taps) noexcept
        {
            data[static_cast<std::size_t> (write)] = x;
            double result = 0.0;
            auto position = write;
            for (int i = 0; i < firLength; ++i)
            {
                result += static_cast<double> (taps[static_cast<std::size_t> (i)])
                          * data[static_cast<std::size_t> (position)];
                if (--position < 0) position = firLength - 1;
            }
            if (++write == firLength) write = 0;
            return static_cast<float> (result);
        }
    };

    struct OnePole
    {
        float state = 0.0f;
        float low (float x, float pole) noexcept
        {
            state = zap (x + pole * (state - x));
            return state;
        }
        float high (float x, float pole) noexcept { return x - low (x, pole); }
        void reset() noexcept { state = 0.0f; }
    };

    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
        enum Type { lowpass, highpass, peak, lowShelf, highShelf };
        void reset() noexcept { z1 = z2 = 0.0; }
        float tick (float input) noexcept
        {
            const auto y = b0 * input + z1;
            z1 = b1 * input - a1 * y + z2;
            z2 = b2 * input - a2 * y;
            if (std::abs (z1) < 1.0e-25) z1 = 0.0;
            if (std::abs (z2) < 1.0e-25) z2 = 0.0;
            return static_cast<float> (y);
        }
        void configure (Type type, double sampleRate, double frequency,
                        double q = 0.70710678, double gainDb = 0.0) noexcept
        {
            frequency = std::clamp (frequency, 10.0, sampleRate * 0.45);
            const auto w = 2.0 * pi * frequency / sampleRate;
            const auto c = std::cos (w), s = std::sin (w);
            const auto alpha = s / (2.0 * q);
            const auto A = std::pow (10.0, gainDb / 40.0);
            double aa0 = 1.0, aa1 = 0.0, aa2 = 0.0;
            double bb0 = 1.0, bb1 = 0.0, bb2 = 0.0;
            if (type == lowpass)
            {
                bb0 = (1.0 - c) * 0.5; bb1 = 1.0 - c; bb2 = bb0;
                aa0 = 1.0 + alpha; aa1 = -2.0 * c; aa2 = 1.0 - alpha;
            }
            else if (type == highpass)
            {
                bb0 = (1.0 + c) * 0.5; bb1 = -(1.0 + c); bb2 = bb0;
                aa0 = 1.0 + alpha; aa1 = -2.0 * c; aa2 = 1.0 - alpha;
            }
            else if (type == peak)
            {
                bb0 = 1.0 + alpha * A; bb1 = -2.0 * c; bb2 = 1.0 - alpha * A;
                aa0 = 1.0 + alpha / A; aa1 = -2.0 * c; aa2 = 1.0 - alpha / A;
            }
            else
            {
                // RBJ shelf, slope S = 1.0.
                const auto root = 2.0 * std::sqrt (A) * (s / std::sqrt (2.0));
                if (type == lowShelf)
                {
                    bb0 = A * ((A + 1.0) - (A - 1.0) * c + root);
                    bb1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * c);
                    bb2 = A * ((A + 1.0) - (A - 1.0) * c - root);
                    aa0 = (A + 1.0) + (A - 1.0) * c + root;
                    aa1 = -2.0 * ((A - 1.0) + (A + 1.0) * c);
                    aa2 = (A + 1.0) + (A - 1.0) * c - root;
                }
                else
                {
                    bb0 = A * ((A + 1.0) + (A - 1.0) * c + root);
                    bb1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * c);
                    bb2 = A * ((A + 1.0) + (A - 1.0) * c - root);
                    aa0 = (A + 1.0) - (A - 1.0) * c + root;
                    aa1 = 2.0 * ((A - 1.0) - (A + 1.0) * c);
                    aa2 = (A + 1.0) - (A - 1.0) * c - root;
                }
            }
            b0 = bb0 / aa0; b1 = bb1 / aa0; b2 = bb2 / aa0;
            a1 = aa1 / aa0; a2 = aa2 / aa0;
        }
    };

    struct DelayLine
    {
        std::vector<float> data;
        std::size_t position = 0;
        void prepare (std::size_t length) { data.assign (std::max<std::size_t> (length, 4), 0.0f); position = 0; }
        void reset() noexcept { std::fill (data.begin(), data.end(), 0.0f); position = 0; }
        float read (float delay) const noexcept
        {
            delay = std::clamp (delay, 1.0f, static_cast<float> (data.size() - 2));
            double readPosition = static_cast<double> (position) - delay;
            if (readPosition < 0.0) readPosition += static_cast<double> (data.size());
            const auto first = static_cast<std::size_t> (readPosition);
            const auto second = first + 1 < data.size() ? first + 1 : 0;
            return interpolate (data[first], data[second], static_cast<float> (readPosition - static_cast<double> (first)));
        }
        void push (float value) noexcept
        {
            data[position] = zap (value);
            if (++position == data.size()) position = 0;
        }
    };

    struct Comb
    {
        std::vector<float> data;
        std::size_t position = 0;
        float damped = 0.0f;
        void prepare (std::size_t length) { data.assign (std::max<std::size_t> (length, 4), 0.0f); reset(); }
        void reset() noexcept { std::fill (data.begin(), data.end(), 0.0f); position = 0; damped = 0.0f; }
        float tick (float input, float feedback) noexcept
        {
            const auto value = data[position];
            damped = zap (value * 0.65f + damped * 0.35f);
            data[position] = zap (input + damped * feedback);
            if (++position == data.size()) position = 0;
            return value;
        }
    };

    struct Allpass
    {
        std::vector<float> data;
        std::size_t position = 0;
        void prepare (std::size_t length) { data.assign (std::max<std::size_t> (length, 4), 0.0f); reset(); }
        void reset() noexcept { std::fill (data.begin(), data.end(), 0.0f); position = 0; }
        float tick (float x) noexcept
        {
            const auto delayed = data[position];
            const auto value = x + 0.5f * delayed;
            data[position] = zap (value);
            if (++position == data.size()) position = 0;
            return delayed - 0.5f * value;
        }
    };

    struct Cabinet
    {
        Biquad high, lowA, lowB, body, cone;
        void reset() noexcept { high.reset(); lowA.reset(); lowB.reset(); body.reset(); cone.reset(); }
        void prepare (double rate, int model)
        {
            constexpr std::array<double, 3> lows { 65.0, 80.0, 95.0 };
            constexpr std::array<double, 3> highs { 6800.0, 5400.0, 4400.0 };
            constexpr std::array<double, 3> bodies { 180.0, 145.0, 120.0 };
            const auto i = static_cast<std::size_t> (model);
            high.configure (Biquad::highpass, rate, lows[i]);
            lowA.configure (Biquad::lowpass, rate, highs[i]);
            lowB.configure (Biquad::lowpass, rate, highs[i]);
            body.configure (Biquad::peak, rate, bodies[i], 0.75, 2.0 + model);
            cone.configure (Biquad::peak, rate, 1600.0 + 250.0 * model, 0.85, -2.5);
            reset();
        }
        float tick (float x) noexcept { return lowB.tick (lowA.tick (cone.tick (body.tick (high.tick (x))))); }
    };

    struct DriveVoice
    {
        OnePole inputHigh, lowBand, outputLow, secondLow;
        Biquad emphasis;
        float highPole = 0.0f, bandPole = 0.0f, slewLimit = 1.0f, slew = 0.0f;
        int kind = 0;

        void prepare (double sampleRate, int model) noexcept
        {
            kind = model;
            const std::array<double, 3> highCutoffs { 40.0, 35.0, 100.0 };
            const std::array<double, 3> bandCutoffs { 650.0, 300.0, 720.0 };
            highPole = static_cast<float> (std::exp (-2.0 * pi * highCutoffs[static_cast<std::size_t> (kind)] / sampleRate));
            bandPole = static_cast<float> (std::exp (-2.0 * pi * bandCutoffs[static_cast<std::size_t> (kind)] / sampleRate));
            emphasis.configure (Biquad::peak, sampleRate, kind == 0 ? 780.0 : 1100.0,
                                0.65, kind == 0 ? 3.5 : (kind == 1 ? 1.8 : 0.0));
            slewLimit = static_cast<float> (20000.0 / sampleRate);
            reset();
        }

        void reset() noexcept
        {
            inputHigh.reset(); lowBand.reset(); outputLow.reset(); secondLow.reset();
            emphasis.reset(); slew = 0.0f;
        }

        float tick (float input, float gain, float tonePole) noexcept
        {
            const auto x = inputHigh.high (input, highPole);
            const auto low = lowBand.low (x, bandPole);
            const auto amount = gain * 0.1f;
            if (kind == 0)
            {
                // Mid-forward soft clipping with bass removed ahead of the
                // clipper: a TS9-inspired tightening overdrive.
                const auto focused = emphasis.tick (x - 0.80f * low);
                const auto clipped = 1.10f * std::tanh (focused * (1.4f + 26.0f * amount));
                return outputLow.low (clipped, tonePole);
            }
            if (kind == 1)
            {
                // A gain-dependent clean/clipped blend retains pick dynamics
                // and provides a useful low-gain boost (Centaur-inspired).
                const auto focused = emphasis.tick (x - 0.55f * low);
                const auto clipped = 0.78f * std::tanh (focused * (1.5f + 32.0f * amount * amount));
                const auto clean = x * (1.45f + 0.35f * amount);
                const auto blended = interpolate (clean, clipped, 0.12f + 0.78f * amount);
                return outputLow.low (blended, tonePole);
            }
            // RAT-inspired hard clipping, upper-mid pre-emphasis and a rounded
            // post-clipping filter. Slew limiting adds level-dependent texture.
            const auto focused = x + 0.65f * (x - low);
            const auto clipped = std::clamp (focused * (2.5f + 60.0f * amount * amount), -0.66f, 0.60f);
            slew += std::clamp (clipped - slew, -slewLimit, slewLimit);
            return secondLow.low (outputLow.low (slew * 1.45f, tonePole), tonePole);
        }
    };

    struct PedalChain
    {
        std::array<DriveVoice, 3> drives;
        DriveVoice centaur, rat;

        void prepare (double sampleRate) noexcept
        {
            for (int model = 0; model < 3; ++model)
                drives[static_cast<std::size_t> (model)].prepare (sampleRate, model);
            centaur.prepare (sampleRate, 1);
            rat.prepare (sampleRate, 2);
        }

        void reset() noexcept
        {
            for (auto& drive : drives) drive.reset();
            centaur.reset(); rat.reset();
        }
    };

    struct AmpVoice
    {
        OnePole inputHigh, lowBand, interstageHigh, bodyLow, postLow;
        Biquad character, presence;
        float inputPole = 0.0f, bandPole = 0.0f, interstagePole = 0.0f;
        float bodyPole = 0.0f, postPole = 0.0f, attackPole = 0.0f, releasePole = 0.0f;
        float envelope = 0.0f;
        int kind = 0;

        void prepare (double sampleRate, int model) noexcept
        {
            kind = model;
            const auto pole = [sampleRate] (double hz)
            {
                return static_cast<float> (std::exp (-2.0 * pi * std::min (hz, sampleRate * 0.40) / sampleRate));
            };
            const std::array<double, 3> inputHz { 38.0, 85.0, 65.0 };
            const std::array<double, 3> postHz { 10500.0, 8800.0, 7600.0 };
            inputPole = pole (inputHz[static_cast<std::size_t> (kind)]);
            bandPole = pole (kind == 0 ? 180.0 : (kind == 1 ? 1900.0 : 330.0));
            interstagePole = pole (kind == 1 ? 150.0 : 220.0);
            bodyPole = pole (130.0);
            postPole = pole (postHz[static_cast<std::size_t> (kind)]);
            attackPole = static_cast<float> (std::exp (-1.0 / (sampleRate * 0.008)));
            releasePole = static_cast<float> (std::exp (-1.0 / (sampleRate * 0.12)));
            if (kind == 0)
            {
                character.configure (Biquad::peak, sampleRate, 650.0, 0.6, 1.0);
                presence.configure (Biquad::highShelf, sampleRate, 3200.0, 0.7071, 1.2);
            }
            else if (kind == 1)
            {
                character.configure (Biquad::peak, sampleRate, 1300.0, 0.75, 2.8);
                presence.configure (Biquad::highShelf, sampleRate, 2800.0, 0.7071, 1.8);
            }
            else
            {
                character.configure (Biquad::peak, sampleRate, 650.0, 0.75, -3.5);
                presence.configure (Biquad::peak, sampleRate, 3200.0, 0.7, 1.6);
            }
            reset();
        }

        void reset() noexcept
        {
            inputHigh.reset(); lowBand.reset(); interstageHigh.reset(); bodyLow.reset(); postLow.reset();
            character.reset(); presence.reset(); envelope = 0.0f;
        }

        static float tube (float x, float bias) noexcept
        {
            // Subtract the exact zero-input operating point to keep reset/silence
            // deterministic even for asymmetrically biased clipping stages.
            return std::tanh (x + bias) - std::tanh (bias);
        }

        float tick (float input, float gain) noexcept
        {
            auto x = inputHigh.high (input, inputPole);
            const auto low = lowBand.low (x, bandPole);
            float output = 0.0f;
            if (kind == 0)
            {
                // Boutique high-headroom clean voice inspired by Classic Reverb:
                // broad low-mid body, gentle tube break-up and a restrained sag.
                x = character.tick (x + 0.14f * low);
                const auto preamp = tube (x * (1.0f + 0.22f * gain), 0.025f);
                output = tube (preamp * 1.18f, 0.012f) / (1.18f + 0.025f * gain);
            }
            else if (kind == 1)
            {
                // JCM800-inspired upper-mid attack and two asymmetric gain
                // stages, with interstage bass tightening before power clipping.
                const auto focused = character.tick (x + 0.30f * (x - low));
                const auto preamp = tube (focused * (2.0f + 2.8f * gain), 0.12f);
                const auto coupled = interstageHigh.high (preamp, interstagePole);
                output = 0.66f * tube (coupled * (1.6f + 0.08f * gain), 0.045f);
            }
            else
            {
                // Dual Rectifier-inspired cascaded high gain, a tightened
                // clipping input, scooped low mids and post-gain low-end body.
                const auto focused = x - 0.38f * low;
                const auto first = tube (focused * (3.0f + 3.8f * gain), 0.08f);
                const auto coupled = interstageHigh.high (first, interstagePole);
                const auto second = tube (coupled * (2.2f + 0.12f * gain), 0.17f);
                output = 0.64f * std::tanh (second * 1.8f);
                output = character.tick (output + 0.18f * bodyLow.low (output, bodyPole));
            }
            const auto level = std::abs (output);
            const auto pole = level > envelope ? attackPole : releasePole;
            envelope = zap (level + pole * (envelope - level));
            const auto sag = kind == 0 ? 0.10f : (kind == 1 ? 0.22f : 0.28f);
            output /= 1.0f + sag * envelope;
            return postLow.low (presence.tick (output), postPole);
        }
    };

    struct Channel
    {
        Fir up, down;
        OnePole preHigh, dc, delayDamp;
        Biquad bass, mid, treble;
        std::array<PedalChain, 6> pedalChains;
        std::array<AmpVoice, 3> amps;
        std::array<Cabinet, 3> cabs;
        DelayLine delay;
        std::array<Comb, 4> combs;
        std::array<Allpass, 2> allpasses;
        std::array<float, latency> dry {};
        std::size_t dryPosition = 0;
        void reset() noexcept
        {
            up.reset(); down.reset(); preHigh.reset(); dc.reset(); delayDamp.reset();
            bass.reset(); mid.reset(); treble.reset();
            for (auto& chain : pedalChains) chain.reset();
            for (auto& amp : amps) amp.reset();
            for (auto& cabinet : cabs) cabinet.reset();
            delay.reset();
            for (auto& comb : combs) comb.reset();
            for (auto& ap : allpasses) ap.reset();
            dry.fill (0.0f); dryPosition = 0;
        }
        float alignDry (float input) noexcept
        {
            const auto result = dry[dryPosition];
            dry[dryPosition] = input;
            if (++dryPosition == dry.size()) dryPosition = 0;
            return result;
        }
    };

public:
    DspEngine() = default;

    void prepare (double sampleRate, int maximumBlockSize)
    {
        (void) maximumBlockSize; // State is sample based and supports arbitrary block sizes.
        rate = std::isfinite (sampleRate) ? std::clamp (sampleRate, 8000.0, 384000.0) : 48000.0;
        smoothingPole = static_cast<float> (std::exp (-1.0 / (rate * 0.015)));
        bypassPole = static_cast<float> (std::exp (-1.0 / (rate * 0.005)));
        delayTimePole = static_cast<float> (std::exp (-1.0 / (rate * 0.05)));
        envelopeAttack = static_cast<float> (std::exp (-1.0 / (rate * 0.0005)));
        envelopeRelease = static_cast<float> (std::exp (-1.0 / (rate * 0.06)));
        gateAttack = static_cast<float> (std::exp (-1.0 / (rate * 0.001)));
        gateRelease = static_cast<float> (std::exp (-1.0 / (rate * 0.04)));
        preHighPole = static_cast<float> (std::exp (-2.0 * pi * 55.0 / (rate * 2.0)));
        dcPole = static_cast<float> (std::exp (-2.0 * pi * 18.0 / rate));
        delayDampPole = static_cast<float> (std::exp (-2.0 * pi * std::min (3500.0, rate * 0.2) / rate));

        double sum = 0.0;
        constexpr double cutoff = 0.235; // cycles / oversampled sample; 6.5% Nyquist transition margin
        for (int i = 0; i < firLength; ++i)
        {
            const auto offset = static_cast<double> (i - (firLength - 1) / 2);
            const auto sinc = i == (firLength - 1) / 2 ? 2.0 * cutoff : std::sin (2.0 * pi * cutoff * offset) / (pi * offset);
            const auto phase = 2.0 * pi * i / (firLength - 1);
            const auto window = 0.42 - 0.5 * std::cos (phase) + 0.08 * std::cos (2.0 * phase);
            taps[static_cast<std::size_t> (i)] = static_cast<float> (sinc * window);
            sum += sinc * window;
        }
        for (auto& tap : taps) tap = static_cast<float> (tap / sum);

        constexpr std::array<int, 4> combLengths { 1279, 1499, 1699, 1877 };
        constexpr std::array<int, 2> allpassLengths { 389, 137 };
        for (std::size_t c = 0; c < channels.size(); ++c)
        {
            auto& channel = channels[c];
            channel.delay.prepare (static_cast<std::size_t> (std::ceil (rate * 1.1)) + 4);
            for (int model = 0; model < 3; ++model)
            {
                const auto m = static_cast<std::size_t> (model);
                channel.cabs[m].prepare (rate, model);
                channel.amps[m].prepare (rate * 2.0, model);
            }
            for (auto& chain : channel.pedalChains) chain.prepare (rate * 2.0);
            for (std::size_t i = 0; i < combLengths.size(); ++i)
                channel.combs[i].prepare (static_cast<std::size_t> (std::lround ((combLengths[i] + 31.0 * c) * rate / 44100.0)));
            for (std::size_t i = 0; i < allpassLengths.size(); ++i)
                channel.allpasses[i].prepare (static_cast<std::size_t> (std::lround ((allpassLengths[i] + 17.0 * c) * rate / 44100.0)));
        }
        prepared = true;
        reset();
    }

    void reset() noexcept
    {
        for (auto& channel : channels) channel.reset();
        current = target;
        for (std::size_t i = 0; i < parameterCount; ++i) smoothState[i] = target[i];
        orderWeights.fill (0.0);
        orderWeights[targetOrder] = 1.0;
        gateEnvelope = 0.0f; gateGain = 0.0f;
        inputPeak = outputPeak = 0.0f;
        gateReduction = 0.0f;
        inputGain = dbToGain (current[index (Param::input)]);
        outputGain = dbToGain (current[index (Param::output)]);
        controlCounter = 0;
        updateControl();
    }

    void setParameters (const ParameterValues& parameters) noexcept
    {
        for (std::size_t i = 0; i < parameterCount; ++i)
        {
            const auto& spec = parameterSpecs[i];
            target[i] = std::isfinite (parameters[i])
                      ? std::clamp (parameters[i], spec.minimum, spec.maximum) : spec.initial;
        }
        targetOrder = static_cast<std::size_t> (std::lround (target[index (Param::pedalOrder)]));
    }

    void process (float* const* data, int numChannels, int numSamples) noexcept
    {
        if (data == nullptr || numChannels <= 0 || numSamples <= 0) return;
        const auto count = std::min (numChannels, 2);
        if (! prepared)
        {
            for (int c = 0; c < count; ++c)
                if (data[c] != nullptr) std::fill_n (data[c], numSamples, 0.0f);
            return;
        }
        for (int c = 0; c < count; ++c) if (data[c] == nullptr) return;
        inputPeak = outputPeak = 0.0f;
        for (int sample = 0; sample < numSamples; ++sample)
        {
            smooth();
            if (--controlCounter <= 0) { updateControl(); controlCounter = 16; }
            std::array<float, 2> inputs {}, dry {}, wet {}, echoes {};
            float detector = 0.0f;
            for (int c = 0; c < count; ++c)
            {
                const auto channelIndex = static_cast<std::size_t> (c);
                const auto input = finite (data[c][sample]);
                inputPeak = std::max (inputPeak, std::abs (input));
                dry[channelIndex] = channels[channelIndex].alignDry (input);
                inputs[channelIndex] = input * inputGain;
                detector = std::max (detector, std::abs (inputs[channelIndex]));
            }
            const auto envelopePole = detector > gateEnvelope ? envelopeAttack : envelopeRelease;
            gateEnvelope = zap (detector + envelopePole * (gateEnvelope - detector));
            const auto ratio = std::min (1.0f, gateEnvelope / gateThreshold);
            const auto wantedGate = ratio * ratio;
            const auto gatePole = wantedGate > gateGain ? gateAttack : gateRelease;
            gateGain = zap (wantedGate + gatePole * (gateGain - wantedGate));
            const auto gate = interpolate (1.0f, gateGain, current[index (Param::gateEnabled)]);

            for (int c = 0; c < count; ++c)
            {
                const auto i = static_cast<std::size_t> (c);
                auto& channel = channels[i];
                const auto input = inputs[i] * gate;
                float decimated = 0.0f;
                for (int phase = 0; phase < 2; ++phase)
                {
                    auto x = channel.up.tick (phase == 0 ? input * 2.0f : 0.0f, taps);
                    x = nonlinear (channel, x);
                    const auto downsampled = channel.down.tick (x, taps);
                    if (phase == 0) decimated = downsampled;
                }
                auto x = channel.dc.high (decimated, dcPole);
                x = channel.treble.tick (channel.mid.tick (channel.bass.tick (x)));
                std::array<float, 3> cabinetValues {};
                for (std::size_t model = 0; model < 3; ++model) cabinetValues[model] = channel.cabs[model].tick (x);
                x = interpolate (x, selectModel (cabinetValues, current[index (Param::cabModel)]), current[index (Param::cabEnabled)]);
                wet[i] = finite (x);
                const auto delaySamples = current[index (Param::delayTime)] * static_cast<float> (rate * 0.001)
                                        * (c == 0 || count == 1 ? 1.0f : 1.017f);
                echoes[i] = channel.delayDamp.low (channel.delay.read (delaySamples), delayDampPole);
            }

            for (int c = 0; c < count; ++c)
            {
                const auto i = static_cast<std::size_t> (c);
                auto& channel = channels[i];
                const auto other = count == 2 ? 1 - i : i;
                const auto delayEnabled = current[index (Param::delayEnabled)];
                const auto feedback = current[index (Param::delayFeedback)] * 0.01f;
                channel.delay.push (wet[i] * delayEnabled + feedback * (echoes[i] * 0.8f + echoes[other] * 0.2f));
                auto x = interpolate (wet[i], echoes[i], current[index (Param::delayMix)] * 0.01f * delayEnabled);
                const auto reverbEnabled = current[index (Param::reverbEnabled)];
                const auto reverbInput = x * 0.32f * reverbEnabled;
                const auto reverbFeedback = 0.70f + current[index (Param::reverbSize)] * 0.0025f;
                float reflected = 0.0f;
                for (auto& comb : channel.combs) reflected += comb.tick (reverbInput, reverbFeedback);
                reflected *= 0.25f;
                for (auto& allpass : channel.allpasses) reflected = allpass.tick (reflected);
                x = interpolate (x, reflected, current[index (Param::reverbMix)] * 0.01f * reverbEnabled);
                x = protectOutput (finite (x) * outputGain);
                // The dry signal sees exactly the reported FIR delay. After the
                // transition reaches its target, bypass is sample-exact unity.
                const auto bypass = current[index (Param::bypass)];
                x = bypass >= 1.0f ? dry[i] : (bypass <= 0.0f ? x : interpolate (x, dry[i], bypass));
                data[c][sample] = finite (x);
                outputPeak = std::max (outputPeak, std::abs (data[c][sample]));
            }
        }
        const auto effectiveGate = interpolate (1.0f, gateGain, current[index (Param::gateEnabled)]);
        gateReduction = 20.0f * std::log10 (std::max (effectiveGate, 0.000001f));
    }

    float getInputPeak() const noexcept { return inputPeak; }
    float getOutputPeak() const noexcept { return outputPeak; }
    float getGateReductionDb() const noexcept { return gateReduction; }
    int getLatencySamples() const noexcept { return latency; }

private:
    static float protectOutput (float x) noexcept
    {
        const auto magnitude = std::abs (x);
        if (magnitude <= 0.90f) return x;
        return std::copysign (0.90f + 0.10f * std::tanh ((magnitude - 0.90f) * 10.0f), x);
    }

    void smooth() noexcept
    {
        for (std::size_t i = 0; i < parameterCount; ++i)
        {
            auto pole = i == index (Param::bypass) ? bypassPole : smoothingPole;
            if (i == index (Param::delayTime)) pole = delayTimePole;
            // Double state prevents float rounding from stalling a bypass
            // transition just below unity at high sample rates.
            smoothState[i] = target[i] + static_cast<double> (pole) * (smoothState[i] - target[i]);
            if (std::abs (smoothState[i] - target[i]) < 1.0e-7) smoothState[i] = target[i];
            current[i] = static_cast<float> (smoothState[i]);
        }
        // Fade directly toward the selected routing, without sweeping through
        // unrelated order indices. A changed target retains the current mix.
        // Keeping the selected weight as the remainder preserves a unit sum.
        double otherWeights = 0.0;
        for (std::size_t order = 0; order < orderWeights.size(); ++order)
            if (order != targetOrder)
            {
                orderWeights[order] *= static_cast<double> (smoothingPole);
                if (orderWeights[order] < 1.0e-7) orderWeights[order] = 0.0;
                otherWeights += orderWeights[order];
            }
        orderWeights[targetOrder] = 1.0 - otherWeights;
    }

    void updateControl() noexcept
    {
        // Control coefficients are updated every 16 samples, independently of
        // host block boundaries, so changing block size does not change audio.
        inputGain = dbToGain (current[index (Param::input)]);
        outputGain = dbToGain (current[index (Param::output)]);
        gateThreshold = dbToGain (current[index (Param::gateThreshold)]);
        driveLevelGain = dbToGain (current[index (Param::driveLevel)]);
        centaurLevelGain = dbToGain (current[index (Param::centaurLevel)]);
        ratLevelGain = dbToGain (current[index (Param::ratLevel)]);
        const auto tone = current[index (Param::driveTone)] * 0.1f;
        const std::array<double, 3> toneHz {
            1000.0 + 5000.0 * tone, 1800.0 + 7200.0 * tone, 700.0 + 5800.0 * tone
        };
        for (std::size_t model = 0; model < 3; ++model)
            driveTonePoles[model] = static_cast<float> (std::exp (
                -2.0 * pi * std::min (toneHz[model], rate * 0.40) / (rate * 2.0)));
        const auto centaurTone = current[index (Param::centaurTone)] * 0.1f;
        centaurTonePole = static_cast<float> (std::exp (
            -2.0 * pi * std::min (1800.0 + 7200.0 * centaurTone, rate * 0.40) / (rate * 2.0)));
        const auto ratTone = current[index (Param::ratTone)] * 0.1f;
        ratTonePole = static_cast<float> (std::exp (
            -2.0 * pi * std::min (700.0 + 5800.0 * ratTone, rate * 0.40) / (rate * 2.0)));
        for (auto& channel : channels)
        {
            channel.bass.configure (Biquad::lowShelf, rate, 140.0, 0.7071, current[index (Param::bass)]);
            channel.mid.configure (Biquad::peak, rate, 750.0, 0.8, current[index (Param::mid)]);
            channel.treble.configure (Biquad::highShelf, rate, 2800.0, 0.7071, current[index (Param::treble)]);
        }
    }

    float nonlinear (Channel& channel, float x) noexcept
    {
        x = channel.preHigh.high (x, preHighPole);
        std::array<float, 6> ordered {};
        // Every routing owns independent filters and is kept warm. Routing
        // changes crossfade completed chains instead of reusing filter history
        // for a different signal path. All three pedals share the 2x FIR pair.
        for (std::size_t order = 0; order < ordered.size(); ++order)
        {
            auto& chain = channel.pedalChains[order];
            auto value = x;
            for (const auto pedal : pedalOrders[order])
            {
                if (pedal == 0)
                {
                    std::array<float, 3> driveValues {};
                    for (std::size_t model = 0; model < driveValues.size(); ++model)
                        driveValues[model] = chain.drives[model].tick (
                            value, current[index (Param::drive)], driveTonePoles[model]);
                    const auto driven = selectModel (driveValues, current[index (Param::driveModel)]) * driveLevelGain;
                    value = interpolate (value, driven, current[index (Param::driveEnabled)]);
                }
                else if (pedal == 1)
                {
                    const auto driven = chain.centaur.tick (
                        value, current[index (Param::centaurDrive)], centaurTonePole) * centaurLevelGain;
                    value = interpolate (value, driven, current[index (Param::centaurEnabled)]);
                }
                else
                {
                    const auto driven = chain.rat.tick (
                        value, current[index (Param::ratDrive)], ratTonePole) * ratLevelGain;
                    value = interpolate (value, driven, current[index (Param::ratEnabled)]);
                }
            }
            ordered[order] = value;
        }
        if (orderWeights[targetOrder] == 1.0)
            x = ordered[targetOrder];
        else
        {
            double mixed = 0.0;
            for (std::size_t order = 0; order < ordered.size(); ++order)
                mixed += static_cast<double> (ordered[order]) * orderWeights[order];
            x = static_cast<float> (mixed);
        }
        std::array<float, 3> ampValues {};
        for (std::size_t model = 0; model < 3; ++model)
            ampValues[model] = channel.amps[model].tick (x, current[index (Param::ampGain)]);
        return selectModel (ampValues, current[index (Param::ampModel)]);
    }

    ParameterValues target = defaultValues(), current = defaultValues();
    std::array<double, parameterCount> smoothState {};
    std::array<double, 6> orderWeights { 1.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    std::size_t targetOrder = 0;
    std::array<Channel, 2> channels;
    std::array<float, firLength> taps {};
    double rate = 48000.0;
    bool prepared = false;
    int controlCounter = 0;
    float smoothingPole = 0.0f, bypassPole = 0.0f, delayTimePole = 0.0f;
    float envelopeAttack = 0.0f, envelopeRelease = 0.0f, gateAttack = 0.0f, gateRelease = 0.0f;
    float preHighPole = 0.0f, dcPole = 0.0f, delayDampPole = 0.0f;
    std::array<float, 3> driveTonePoles {};
    float centaurTonePole = 0.0f, centaurLevelGain = 1.0f;
    float ratTonePole = 0.0f, ratLevelGain = 1.0f;
    float gateThreshold = 0.001f, gateEnvelope = 0.0f, gateGain = 0.0f;
    float inputGain = 1.0f, outputGain = 0.25118864f, driveLevelGain = 1.0f;
    float inputPeak = 0.0f, outputPeak = 0.0f, gateReduction = 0.0f;
};
}
