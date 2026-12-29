#pragma once

// ANKS Labs SWARM / 01 -- character stages: filters that saturate from the inside,
// dirt kept away from the low end, and a resonating metal sheet.
// No allocation or locks: everything here lives in the audio callback.

#include "BandLimited.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace anks
{
class Random
{
public:
    void seed (std::uint32_t value) noexcept { state = value == 0 ? 1u : value; }
    float unipolar() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float> (state >> 8) * (1.0f / 16777216.0f);
    }
    float bipolar() noexcept { return 2.0f * unipolar() - 1.0f; }

private:
    std::uint32_t state = 0x51A7C0DEu;
};

inline float softClip (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float square = x * x;
    return x * (27.0f + square) / (27.0f + 9.0f * square);
}

struct FilterCoefficients
{
    float clean = 1.0f, creamy = 0.0f, aggressive = 0.0f;
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f;
    float cleanIn = 1.0f, cleanOut = 1.0f;
    float ladderGain = 0.0f, ladderState = 1.0f, feedback = 0.0f, feedbackScale = 1.0f, creamyIn = 1.0f, creamyOut = 1.0f;
    float b1 = 1.0f, b2 = 0.0f, b3 = 0.0f, roughK = 1.0f, roughIn = 1.0f, roughOut = 1.0f;
    bool pushed = false;

    void set (float cutoff, float sampleRate, float resonance, float character, float push) noexcept
    {
        resonance = std::clamp (resonance, 0.0f, 1.0f);
        character = std::clamp (character, 0.0f, 1.0f);
        push = std::clamp (push, 0.0f, 1.0f);
        const float g = std::tan (static_cast<float> (pi) * cutoff / sampleRate);
        clean = std::max (0.0f, 1.0f - 2.0f * character);
        aggressive = std::max (0.0f, 2.0f * character - 1.0f);
        creamy = std::max (0.0f, 1.0f - clean - aggressive);

        k = 1.0f / (0.55f + resonance * 7.5f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        pushed = push > 0.0001f;
        cleanIn = 1.0f + 4.0f * push * push + push;
        cleanOut = std::pow (cleanIn, -0.72f);

        // A loud resonance eats a bass note: it relaxes when the filter goes down.
        const float low = std::clamp ((cutoff - 40.0f) / 260.0f, 0.0f, 1.0f);
        const float colour = resonance * (0.62f + 0.38f * low);
        ladderState = 1.0f / (1.0f + g);
        ladderGain = g * ladderState;
        feedback = 4.15f * std::pow (colour, 0.8f);
        const float square = ladderGain * ladderGain;
        feedbackScale = 1.0f / (1.0f + feedback * square * square);
        creamyIn = 0.75f + 1.1f * push + 4.2f * push * push;
        creamyOut = 1.12f * std::pow (creamyIn, -0.70f);

        roughK = 1.0f / (0.60f + 1.6f * colour + 20.0f * colour * colour);
        b1 = 1.0f / (1.0f + g * (g + roughK));
        b2 = g * b1;
        b3 = g * b2;
        roughIn = 0.9f + 1.6f * push + 6.0f * push * push;
        roughOut = 1.02f * std::pow (roughIn, -0.70f) / (1.0f + 0.35f * colour);
    }
};

struct FilterState
{
    std::array<float, 2> svf {}, rough {};
    std::array<float, 4> ladder {};

    static float response (float low, float band, float high, float mode) noexcept
    {
        return mode < 0.5f ? low + (band - low) * mode * 2.0f : band + (high - band) * (mode * 2.0f - 1.0f);
    }

    static float settle (float value) noexcept { return std::abs (value) < 1.0e-20f ? 0.0f : value; }

    float process (float input, const FilterCoefficients& c, float mode) noexcept
    {
        float result = 0.0f;
        if (c.clean > 0.0f)
        {
            const float x = c.pushed ? softClip (input * c.cleanIn) * c.cleanOut : input;
            const float v3 = x - svf[1];
            const float band = c.a1 * svf[0] + c.a2 * v3;
            const float low = svf[1] + c.a2 * svf[0] + c.a3 * v3;
            svf[0] = settle (2.0f * band - svf[0]);
            svf[1] = settle (2.0f * low - svf[1]);
            result += c.clean * response (low, band, x - c.k * band - low, mode);
        }
        if (c.creamy > 0.0f)
        {
            // Four stages with the saturation inside the loop. Part of the bass lost to resonance is given back.
            const float g = c.ladderGain, b = c.ladderState;
            const float past = b * (g * (g * (g * ladder[0] + ladder[1]) + ladder[2]) + ladder[3]);
            const float x = input * c.creamyIn * (1.0f + 0.42f * c.feedback);
            const float u = softClip ((x - c.feedback * past) * c.feedbackScale);
            std::array<float, 4> y {};
            float stage = u;
            for (size_t i = 0; i < y.size(); ++i)
            {
                const float out = g * stage + b * ladder[i];
                ladder[i] = settle (2.0f * out - ladder[i]);
                y[i] = stage = out;
            }
            result += c.creamy * c.creamyOut * response (y[3], 2.0f * (y[0] - y[1]), u - 2.0f * y[0] + y[1], mode);
        }
        if (c.aggressive > 0.0f)
        {
            const float x = softClip (input * c.roughIn + 0.09f) - 0.0898f;
            const float v3 = x - rough[1];
            const float band = c.b1 * rough[0] + c.b2 * v3;
            const float low = rough[1] + c.b2 * rough[0] + c.b3 * v3;
            // The resonance hits its own ceiling: it screams instead of whistling.
            rough[0] = settle (1.15f * softClip ((2.0f * band - rough[0]) * 0.87f));
            rough[1] = settle (1.6f * softClip ((2.0f * low - rough[1]) * 0.625f));
            result += c.aggressive * c.roughOut * response (low, band, x - c.roughK * band - low, mode);
        }
        return result;
    }
};

class DirtStage
{
public:
    void prepare (float rate) noexcept
    {
        sampleRate = rate;
        channels = {};
        cached.fill (-1000.0f);
    }

    void update (float drive, float shape, float bite, float mix, float tone, float split, float bassDb) noexcept
    {
        const std::array<float, 7> wanted { drive, shape, bite, mix, tone, split, bassDb };
        if (wanted == cached)
            return;
        cached = wanted;
        gain = 1.0f + 2.0f * drive + 20.0f * drive * drive;
        hard = 1.0f - std::abs (2.0f * shape - 1.0f);
        fold = std::max (0.0f, 2.0f * shape - 1.0f);
        soft = std::max (0.0f, 1.0f - hard - fold);
        biteGain = 5.0f * bite;
        biteCoefficient = -std::expm1 (-2.0f * static_cast<float> (pi) * 1100.0f / sampleRate);
        wet = mix;
        toneAmount = std::clamp ((18000.0f - tone) / 1500.0f, 0.0f, 1.0f);
        toneCoefficient = -std::expm1 (-2.0f * static_cast<float> (pi) * std::min (tone, sampleRate * 0.4f) / sampleRate);
        splitAmount = std::clamp ((split - 20.0f) / 12.0f, 0.0f, 1.0f);
        bassGain = std::pow (10.0f, bassDb / 20.0f);
        const float g = std::tan (static_cast<float> (pi) * std::max (split, 20.0f) / sampleRate);
        a1 = 1.0f / (1.0f + g * (g + 2.0f));
        a2 = g * a1;
        a3 = g * a2;

        // What does this setting do to an ordinary signal? Undo exactly that change of level.
        constexpr float usual = 0.13f;
        constexpr std::array<float, 7> spread { 0.2f, 0.6f, 1.0f, 1.4f, 1.8f, 2.2f, 2.8f };
        float energy = 0.0f, reference = 0.0f;
        for (const float z : spread)
        {
            const float density = std::exp (-0.5f * z * z);
            const float value = curve (z * usual * gain * (1.0f + 0.9f * bite));
            energy += density * value * value;
            reference += density * z * z * usual * usual;
        }
        makeup = std::sqrt (reference / std::max (energy, 1.0e-9f)) * (1.0f - 0.22f * drive - 0.12f * bite);
    }

    void process (float& left, float& right, const BandLimitedTables& tables, float quality) noexcept
    {
        left = channel (left, channels[0], tables, quality);
        right = channel (right, channels[1], tables, quality);
    }

private:
    struct Channel
    {
        float ic1 = 0.0f, ic2 = 0.0f, bite = 0.0f, tone1 = 0.0f, tone2 = 0.0f, previous = 0.0f;
    };

    float curve (float x) const noexcept
    {
        float result = 0.0f;
        if (soft > 0.0f) result += soft * std::tanh (x);
        if (hard > 0.0f) result += hard * std::clamp (x * 1.15f, -1.0f, 0.86f);
        if (fold > 0.0f) result += fold * std::sin (x * 1.3f);
        return result;
    }

    // Average of the curve between two samples: fewer false notes in the treble.
    float smoothCurve (float x, float before, const BandLimitedTables& tables) const noexcept
    {
        const float difference = x - before;
        if (std::abs (difference) < 0.025f)
            return curve (0.5f * (x + before));
        float result = 0.0f;
        if (soft > 0.0f)
            result += soft * tables.tanhAverage (x, before);
        if (hard > 0.0f)
        {
            const auto area = [] (float value)
            {
                value *= 1.15f;
                if (value > 0.86f) return (0.86f * value - 0.3698f) / 1.15f;
                if (value < -1.0f) return (-value - 0.5f) / 1.15f;
                return 0.5f * value * value / 1.15f;
            };
            result += hard * (area (x) - area (before)) / difference;
        }
        if (fold > 0.0f)
            result += fold * (std::cos (before * 1.3f) - std::cos (x * 1.3f)) / (1.3f * difference);
        return result;
    }

    float channel (float input, Channel& c, const BandLimitedTables& tables, float quality) const noexcept
    {
        float low = 0.0f, high = input;
        {
            const float v3 = input - c.ic2;
            const float band = a1 * c.ic1 + a2 * v3;
            const float bottom = c.ic2 + a2 * c.ic1 + a3 * v3;
            c.ic1 = FilterState::settle (2.0f * band - c.ic1);
            c.ic2 = FilterState::settle (2.0f * bottom - c.ic2);
            if (splitAmount > 0.0f)
            {
                const float top = input - 2.0f * band - bottom;
                low = splitAmount * bassGain * bottom;
                high = input + splitAmount * (-top - input);
            }
        }
        c.bite += biteCoefficient * (high - c.bite);
        const float x = (high + biteGain * (high - c.bite)) * gain;
        const float direct = curve (x);
        float dirty = quality > 0.0f ? direct + quality * (smoothCurve (x, c.previous, tables) - direct) : direct;
        c.previous = x;
        dirty *= makeup;
        c.tone1 = FilterState::settle (c.tone1 + toneCoefficient * (dirty - c.tone1));
        c.tone2 = FilterState::settle (c.tone2 + toneCoefficient * (c.tone1 - c.tone2));
        dirty += toneAmount * (c.tone2 - dirty);
        return low + high + wet * (dirty - high);
    }

    std::array<Channel, 2> channels {};
    std::array<float, 7> cached {};
    float sampleRate = 48000.0f;
    float gain = 1.0f, soft = 1.0f, hard = 0.0f, fold = 0.0f, makeup = 1.0f, wet = 1.0f;
    float biteGain = 0.0f, biteCoefficient = 0.1f, toneAmount = 0.0f, toneCoefficient = 1.0f;
    float splitAmount = 0.0f, bassGain = 1.0f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
};

// A sheet of metal hung behind the synth. Its modes follow a plate, not a string.
class PlateResonator
{
public:
    void prepare (float rate) noexcept
    {
        sampleRate = rate;
        for (auto& mode : modes)
            mode = {};
        cachedSize = cachedDecay = -1.0f;
        countdown = 0;
        sleeping = true;
    }

    void process (float& left, float& right, float mix, float size, float decay) noexcept
    {
        if (mix <= 0.0f)
        {
            if (! sleeping)
            {
                for (auto& mode : modes)
                    mode.x = mode.y = 0.0f;
                sleeping = true;
            }
            return;
        }
        sleeping = false;
        if (--countdown <= 0)
        {
            countdown = 32;
            if (size != cachedSize || decay != cachedDecay)
                tune (size, decay);
        }
        const float strike = 0.5f * (left + right);
        float sheetL = 0.0f, sheetR = 0.0f;
        for (auto& mode : modes)
        {
            const float x = mode.cosine * mode.x - mode.sine * mode.y + mode.input * strike;
            mode.y = FilterState::settle (mode.sine * mode.x + mode.cosine * mode.y);
            mode.x = FilterState::settle (x);
            sheetL += mode.left * x;
            sheetR += mode.right * x;
        }
        const float dry = 1.0f - 0.65f * mix;
        left = dry * left + mix * 0.42f * std::tanh (sheetL * 1.7f);
        right = dry * right + mix * 0.42f * std::tanh (sheetR * 1.7f);
    }

private:
    struct Mode { float x = 0.0f, y = 0.0f, cosine = 0.0f, sine = 0.0f, input = 0.0f, left = 0.0f, right = 0.0f; };

    void tune (float size, float decay) noexcept
    {
        cachedSize = size;
        cachedDecay = decay;
        constexpr std::array<float, 16> ratios { 1.0f, 1.71f, 2.77f, 3.31f, 4.17f, 5.13f, 5.95f, 7.02f,
                                                 8.11f, 9.34f, 10.7f, 12.2f, 13.9f, 15.7f, 17.8f, 20.3f };
        const float root = 460.0f * std::exp2 (-3.2f * size);
        for (size_t i = 0; i < modes.size(); ++i)
        {
            auto& mode = modes[i];
            const float frequency = root * ratios[i];
            const float life = std::max (0.03f, decay / (1.0f + 0.16f * (ratios[i] - 1.0f)));
            const float radius = std::exp (-6.907755f / (life * sampleRate));
            const float angle = 2.0f * static_cast<float> (pi) * frequency / sampleRate;
            mode.cosine = radius * std::cos (angle);
            mode.sine = radius * std::sin (angle);
            mode.input = frequency < sampleRate * 0.45f ? std::pow (1.0f - radius, 0.62f) * 1.2f : 0.0f;
            const float place = 0.5f + 0.42f * std::sin (2.4f * static_cast<float> (i) + 0.6f);
            const float sign = i % 3 == 1 ? -1.0f : 1.0f;
            mode.left = std::sqrt (1.0f - place);
            mode.right = sign * std::sqrt (place);
        }
    }

    std::array<Mode, 16> modes {};
    float sampleRate = 48000.0f, cachedSize = -1.0f, cachedDecay = -1.0f;
    int countdown = 0;
    bool sleeping = true;
};
} // namespace anks
