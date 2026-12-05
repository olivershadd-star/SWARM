#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace anks
{
constexpr double pi = 3.1415926535897932384626433832795;

enum class Quality { eco, precise };

// Shared immutable tables. Initialise once from prepare(), outside the render callback.
class BandLimitedTables
{
public:
    static const BandLimitedTables& shared()
    {
        static const BandLimitedTables tables;
        return tables;
    }

    float sine (float phase) const noexcept
    {
        return sampleSaw (phase, 1) * static_cast<float> (-pi * 0.5);
    }

    float bandLimitedSaw (float phase, float harmonicLimit) const noexcept
    {
        const float count = std::clamp (harmonicLimit, 1.0f, static_cast<float> (maxHarmonics));
        const int hi = static_cast<int> (count);
        if (hi == 1 || hi == maxHarmonics)
            return sampleSaw (phase, hi);

        // A harmonic fades in only after it fits below the spectral guard band.
        const float low = sampleSaw (phase, hi - 1);
        return low + (sampleSaw (phase, hi) - low) * (count - static_cast<float> (hi));
    }

    float tanhAverage (float current, float previous) const noexcept
    {
        const float difference = current - previous;
        if (std::abs (difference) < 0.025f)
            return std::tanh (0.5f * (current + previous));

        // First-order ADAA: integrate tanh along the linear interval between samples.
        const float average = (sampleIntegral (std::abs (current)) - sampleIntegral (std::abs (previous))) / difference;
        return std::clamp (average, -1.0f, 1.0f);
    }

private:
    static constexpr int maxHarmonics = 16;
    static constexpr size_t cycleSize = 1024;
    static constexpr size_t integralSize = 4096;
    static constexpr float integralScale = 256.0f;
    static constexpr float integralMax = static_cast<float> (integralSize) / integralScale;

    BandLimitedTables()
    {
        for (size_t sample = 0; sample < cycleSize; ++sample)
        {
            const auto theta = 2.0 * pi * static_cast<double> (sample) / static_cast<double> (cycleSize);
            double sum = 0.0;
            for (int harmonic = 1; harmonic <= maxHarmonics; ++harmonic)
            {
                sum -= (2.0 / pi) * std::sin (theta * harmonic) / harmonic;
                saws[static_cast<size_t> (harmonic - 1)][sample] = static_cast<float> (sum);
            }
        }
        for (auto& saw : saws)
            saw[cycleSize] = saw[0];

        for (size_t i = 0; i <= integralSize; ++i)
        {
            const auto x = static_cast<double> (i) / integralScale;
            tanhIntegral[i] = static_cast<float> (x + std::log1p (std::exp (-2.0 * x)) - std::log (2.0));
        }
    }

    float sampleSaw (float phase, int harmonics) const noexcept
    {
        const float position = phase * static_cast<float> (cycleSize);
        const auto i = std::min (static_cast<size_t> (position), cycleSize - 1);
        const auto& row = saws[static_cast<size_t> (harmonics - 1)];
        return row[i] + (row[i + 1] - row[i]) * (position - static_cast<float> (i));
    }

    float sampleIntegral (float x) const noexcept
    {
        if (x >= integralMax)
            return x - 0.69314718056f;
        const float position = x * integralScale;
        const auto i = static_cast<size_t> (position);
        return tanhIntegral[i] + (tanhIntegral[i + 1] - tanhIntegral[i]) * (position - static_cast<float> (i));
    }

    std::array<std::array<float, cycleSize + 1>, maxHarmonics> saws {};
    std::array<float, integralSize + 1> tanhIntegral {};
};

inline float polyBlepCorrection (float phase, float delta) noexcept
{
    if (phase < delta)
    {
        phase /= delta;
        return phase + phase - phase * phase - 1.0f;
    }
    if (phase > 1.0f - delta)
    {
        phase = (phase - 1.0f) / delta;
        return phase * phase + phase + phase + 1.0f;
    }
    return 0.0f;
}

inline float sawPulse (float phase, float delta, float shape, float qualityBlend,
                       const BandLimitedTables& tables, float duty = 0.5f) noexcept
{
    if (delta >= 0.49f)
        return 0.0f;

    const float edge = 1.0f - duty;
    const float shiftedPhase = phase < edge ? phase + duty : phase - edge;
    const auto morphWave = [phase, shiftedPhase, shape] (auto saw)
    {
        const float base = saw (phase);
        if (shape <= 0.0001f)
            return base;
        return base + ((base - saw (shiftedPhase)) - base) * shape;
    };

    const float blend = qualityBlend > 0.0f && delta > 0.035f
        ? qualityBlend * std::min ((delta - 0.035f) * 50.0f, 1.0f) : 0.0f;
    float wave = 0.0f;
    if (blend < 1.0f)
        wave = morphWave ([delta] (float t) { return 2.0f * t - 1.0f - polyBlepCorrection (t, delta); });
    if (blend > 0.0f)
    {
        const float limit = 0.46f / delta;
        const float clean = morphWave ([&tables, limit] (float t) { return tables.bandLimitedSaw (t, limit); });
        wave += (clean - wave) * blend;
    }

    if (delta > 0.44f)
        wave *= (0.49f - delta) * 20.0f;
    return wave;
}
} // namespace anks
