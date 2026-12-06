#include "../Source/DSP/SwarmEngine.h"
#include <iostream>

namespace
{
constexpr int frames = 2048;
using Cycle = std::array<float, frames>;

double nonHarmonicRatio (const Cycle& cycle, int fundamental)
{
    double signal = 0.0, residual = 0.0;
    for (int bin = 0; bin <= frames / 2; ++bin)
    {
        const double recurrence = 2.0 * std::cos (2.0 * anks::pi * bin / frames);
        double previous = 0.0, older = 0.0;
        for (const float sample : cycle)
        {
            const double current = sample + recurrence * previous - older;
            older = previous;
            previous = current;
        }
        const double magnitude = std::max (0.0, previous * previous + older * older - recurrence * previous * older);
        const double energy = magnitude * ((bin == 0 || bin == frames / 2) ? 1.0 : 2.0);
        signal += energy;
        if (bin == 0 || bin % fundamental != 0)
            residual += energy;
    }
    return residual / std::max (signal, 1.0e-30);
}

double decibels (double x)
{
    return 10.0 * std::log10 (std::max (x, 1.0e-30));
}

bool testAliasing()
{
    const auto& tables = anks::BandLimitedTables::shared();
    bool passed = true;
    for (const int bin : {151, 233, 377, 571})
    {
        constexpr std::array<std::array<float, 2>, 5> waves {{
            {0.0f, 0.5f}, {0.65f, 0.5f}, {1.0f, 0.5f}, {0.65f, 0.15f}, {1.0f, 0.84f}
        }};
        for (const auto& [shape, duty] : waves)
        {
            const float delta = static_cast<float> (bin) / frames;
            Cycle eco {}, precise {};
            for (int n = 0; n < frames; ++n)
            {
                float phase = static_cast<float> ((bin * n) % frames) / frames + 0.023471f;
                if (phase >= 1.0f)
                    phase -= 1.0f;
                eco[static_cast<size_t> (n)] = anks::sawPulse (phase, delta, shape, 0.0f, tables, duty);
                precise[static_cast<size_t> (n)] = anks::sawPulse (phase, delta, shape, 1.0f, tables, duty);
            }
            const auto before = decibels (nonHarmonicRatio (eco, bin));
            const auto after = decibels (nonHarmonicRatio (precise, bin));
            std::cout << "Saw/Pulse " << bin * 48000 / frames << " Hz, shape " << shape << ", duty " << duty
                      << ": " << before << " -> " << after << " dB\n";
            passed = passed && after < before - 25.0;
        }
    }

    for (const int bin : {103, 233, 377})
    {
        Cycle direct {}, antialiased {};
        const auto input = [bin] (int n) {
            return static_cast<float> (3.4 * std::sin (2.0 * anks::pi * bin * n / frames));
        };
        for (int n = 0; n < frames; ++n)
        {
            direct[static_cast<size_t> (n)] = std::tanh (input (n));
            antialiased[static_cast<size_t> (n)] = tables.tanhAverage (input (n), input (n - 1));
        }
        const auto before = decibels (nonHarmonicRatio (direct, bin));
        const auto after = decibels (nonHarmonicRatio (antialiased, bin));
        std::cout << "Drive " << bin * 48000 / frames << " Hz: " << before << " -> " << after << " dB\n";
        passed = passed && after < before - 4.0;
    }

    return passed && std::abs (anks::sawPulse (0.2f, 0.55f, 0.5f, 1.0f, tables)) < 1.0e-8f;
}

void render (anks::SwarmEngine& engine, int samples)
{
    for (int i = 0; i < samples; ++i)
    {
        float left, right;
        engine.renderSample (left, right);
    }
}

bool testPolyphony()
{
    anks::SwarmEngine engine;
    anks::Patch patch;
    patch.release = 0.03f;
    engine.setPatch (patch);
    engine.prepare (48000.0);
    engine.setVoiceLimit (16);
    for (int note = 48; note < 64; ++note) engine.noteOn (note, 0.75f);
    if (engine.getActiveVoiceCount() != 16)
        return false;
    render (engine, 1024);
    engine.setVoiceLimit (4);
    if (engine.getActiveVoiceCount() != 4)
        return false;
    for (int note = 72; note < 79; ++note) engine.noteOn (note, 0.75f);
    if (engine.getActiveVoiceCount() != 4)
        return false;
    engine.setVoiceLimit (16);
    render (engine, 1024);
    if (engine.getActiveVoiceCount() != 4)
        return false;

    engine.allNotesOff();
    engine.noteOn (60, 0.8f, 1);
    engine.noteOn (60, 0.9f, 2);
    render (engine, 2400);
    engine.setSustainPedal (true, 1);
    engine.noteOff (60, 1);
    engine.noteOff (60, 2);
    render (engine, 24000);
    if (engine.getActiveVoiceCount() != 1)
        return false;
    engine.setSustainPedal (false, 1);
    render (engine, 24000);
    if (engine.getActiveVoiceCount() != 0)
        return false;

    engine.noteOn (66, 0.8f);
    engine.noteOn (66, 0.8f);
    engine.noteOff (66);
    render (engine, 24000);
    if (engine.getActiveVoiceCount() != 1)
        return false;
    engine.noteOff (66);
    render (engine, 24000);
    return engine.getActiveVoiceCount() == 0;
}

bool testFilterHeadroom()
{
    anks::SwarmEngine engine;
    anks::Patch patch;
    patch.cutoff = 12600.0f;
    patch.lfoDepth = 0.8f;
    patch.lfoRate = 2.0f;
    engine.setPatch (patch);
    engine.prepare (48000.0);
    float low = 18000.0f, high = 0.0f;
    for (int i = 0; i < 24000; ++i)
    {
        float left, right;
        engine.renderSample (left, right);
        const auto cutoff = engine.getFilterCutoff();
        low = std::min (low, cutoff);
        high = std::max (high, cutoff);
    }
    std::cout << "LFO filtered sweep: " << low << " .. " << high << " Hz\n";
    return low < 5000.0f && high > 16000.0f && high < 17990.0f;
}
bool testSpaceTail()
{
    const auto energyAfterImpulse = [] (float mix, float decay)
    {
        anks::SpaceEffects space;
        space.prepare (48000.0f);
        double energy = 0.0, stereo = 0.0;
        for (int i = 0; i < 96000; ++i)
        {
            float left = i == 0 ? 1.0f : 0.0f, right = 0.0f;
            space.processRoom (left, right, mix, decay, 0.43f);
            if (i > 12000)
            {
                energy += left * left + right * right;
                stereo += (left - right) * (left - right);
            }
        }
        return std::array<double, 2> { energy, stereo };
    };
    const auto dry = energyAfterImpulse (0.0f, 3.0f);
    const auto shortRoom = energyAfterImpulse (0.75f, 0.35f);
    const auto longRoom = energyAfterImpulse (0.75f, 3.0f);
    std::cout << "Room tail energy after 250 ms: " << shortRoom[0] << " -> " << longRoom[0] << '\n';
    return dry[0] < 1e-12 && std::isfinite (longRoom[0]) && longRoom[0] > 0.001
           && longRoom[0] > 10.0 * shortRoom[0] && longRoom[1] > 0.0001;
}
}

int main()
{
    const bool aliases = testAliasing();
    const bool voices = testPolyphony();
    const bool filter = testFilterHeadroom();
    std::cout << "Aliasing " << aliases << ", voice budget " << voices << ", cutoff headroom " << filter << '\n';
    return aliases && voices && filter && testSpaceTail() ? 0 : 1;
}
