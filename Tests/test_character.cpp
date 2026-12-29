// SWARM 0.14: steady loudness, living swarms, clean bass, metal, mono / legato and unison.
#include "../Source/DSP/SwarmEngine.h"
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

using namespace anks;

namespace
{
constexpr int rate = 48000;
bool allPassed = true;

void check (bool passed, const char* name, double value)
{
    std::printf ("%s  %-46s %.4f\n", passed ? "ok    " : "ECHEC ", name, value);
    allPassed = allPassed && passed;
}

struct Biquad
{
    double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    double process (double x)
    {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

// ITU-R BS.1770 weighting: what the ear judges as loud, not what the meter shows.
double loudness (const Patch& patch, std::initializer_list<int> notes)
{
    auto engine = std::make_unique<SwarmEngine>();
    engine->setPatch (patch);
    engine->prepare (rate);
    for (const int note : notes)
        engine->noteOn (note, 0.8f);
    const Biquad shelf { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 };
    const Biquad high { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };
    Biquad s[2] { shelf, shelf }, h[2] { high, high };
    double sum = 0.0;
    int count = 0;
    for (int i = 0; i < rate * 4; ++i)
    {
        float out[2] {};
        engine->renderSample (out[0], out[1]);
        for (int c = 0; c < 2; ++c)
        {
            const double v = h[c].process (s[c].process (out[c]));
            if (i > rate)
                sum += v * v;
        }
        count += i > rate ? 1 : 0;
    }
    return -0.691 + 10.0 * std::log10 (sum / count + 1.0e-12);
}

double spread (Patch patch, float Patch::* field, std::initializer_list<float> values)
{
    double low = 100.0, highest = -100.0;
    for (const float value : values)
    {
        patch.*field = value;
        const double level = loudness (patch, { 48, 52, 55, 59 });
        low = std::min (low, level);
        highest = std::max (highest, level);
    }
    return highest - low;
}

std::vector<float> play (SwarmEngine& engine, int samples)
{
    std::vector<float> result (static_cast<size_t> (samples));
    for (auto& value : result)
    {
        float right = 0.0f;
        engine.renderSample (value, right);
    }
    return result;
}

double magnitude (const std::vector<float>& signal, double frequency)
{
    double re = 0.0, im = 0.0;
    const double n = static_cast<double> (signal.size());
    for (size_t i = 0; i < signal.size(); ++i)
    {
        const double t = static_cast<double> (i);
        const double window = 0.5 - 0.5 * std::cos (2.0 * pi * t / n);
        re += window * signal[i] * std::cos (2.0 * pi * frequency * t / rate);
        im += window * signal[i] * std::sin (2.0 * pi * frequency * t / rate);
    }
    return 4.0 * std::sqrt (re * re + im * im) / n;
}

double pitch (const std::vector<float>& signal, double low, double high)
{
    double best = 0.0, at = 0.0;
    for (double f = low; f < high; f *= 1.003)
        if (const double m = magnitude (signal, f); m > best)
        {
            best = m;
            at = f;
        }
    return at;
}

Patch plain()
{
    Patch p;
    p.mix = 0.0f; p.densityA = 1.0f; p.motionA = 0.0f; p.motionB = 0.0f; p.detuneA = 0.0f;
    p.attack = 0.005f; p.release = 0.05f; p.cutoff = 900.0f; p.drive = 0.0f;
    return p;
}

double repeatedDifference (float life)
{
    auto engine = std::make_unique<SwarmEngine>();
    Patch p;
    p.lifeA = p.lifeB = life;
    p.release = 0.05f;
    engine->setPatch (p);
    engine->prepare (rate);
    std::vector<float> takes[2];
    for (auto& take : takes)
    {
        engine->noteOn (40, 0.8f);
        take = play (*engine, rate / 2);
        engine->noteOff (40);
        play (*engine, rate);
    }
    // The free motion phases of the engine restart with each note, so stable notes are twins.
    double difference = 0.0, energy = 0.0;
    for (size_t i = 0; i < takes[0].size(); ++i)
    {
        const double d = takes[0][i] - takes[1][i];
        difference += d * d;
        energy += takes[0][i] * takes[0][i];
    }
    return std::sqrt (difference / energy);
}
}

int main()
{
    // 1. Loudness
    {
        Patch p;
        p.voiceFilter = 1.0f;
        const double drive = spread (p, &Patch::drive, { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f });
        check (drive < 4.0, "volume : saturation, ecart en dB", drive);
        p.bassSplit = 110.0f;
        const double split = spread (p, &Patch::drive, { 0.0f, 0.5f, 1.0f });
        check (split < 4.0, "volume : saturation avec grave propre", split);
        p.drive = 0.6f;
        const double shape = spread (p, &Patch::driveShape, { 0.0f, 0.5f, 1.0f });
        check (shape < 3.0, "volume : douce / dure / pliee", shape);
        Patch density;
        density.densityB = 7.0f; density.mix = 0.0f;
        const double dens = spread (density, &Patch::densityA, { 1.0f, 3.0f, 5.0f, 7.0f });
        check (dens < 4.0, "volume : densite, ecart en dB", dens);
        Patch filter;
        filter.voiceFilter = 1.0f; filter.cutoff = 900.0f; filter.resonance = 0.4f;
        const double character = spread (filter, &Patch::filterCharacter, { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f });
        check (character < 5.0, "volume : propre / cremeux / agressif", character);
        filter.filterCharacter = 1.0f;
        const double push = spread (filter, &Patch::filterPush, { 0.0f, 0.5f, 1.0f });
        check (push < 4.0, "volume : pousser le filtre", push);
        Patch metal;
        const double ring = spread (metal, &Patch::metalMix, { 0.0f, 0.3f, 0.6f, 1.0f });
        metal.metalMode = 1.0f;
        const double fm = spread (metal, &Patch::metalMix, { 0.0f, 0.3f, 0.6f, 1.0f });
        check (ring < 5.0, "volume : metal anneau", ring);
        check (fm < 5.0, "volume : metal FM", fm);
    }

    // 2. Life
    const double still = repeatedDifference (0.0f), alive = repeatedDifference (0.6f);
    check (still < 0.001, "stable : deux notes identiques", still);
    check (alive > 0.3, "vivant : deux notes differentes", alive);
    {
        auto engine = std::make_unique<SwarmEngine>();
        Patch p = plain();
        p.lifeA = 1.0f;
        engine->setPatch (p);
        engine->prepare (rate);
        engine->noteOn (69, 0.9f);
        double worst = 0.0;
        for (int i = 0; i < 12; ++i)
            worst = std::max (worst, std::abs (1200.0 * std::log2 (pitch (play (*engine, rate / 2), 425.0, 455.0) / 440.0)));
        check (worst > 0.5 && worst < 14.0, "vivant : derive en centiemes", worst);
    }

    // 3. Clean bass under the dirt
    {
        const auto secondPartial = [] (float split)
        {
            auto engine = std::make_unique<SwarmEngine>();
            Patch p = plain();
            p.shapeA = 1.0f; p.cutoff = 300.0f; p.resonance = 0.0f; p.drive = 0.6f; p.driveShape = 0.5f; p.bassSplit = split;
            engine->setPatch (p);
            engine->prepare (rate);
            for (const int note : { 28, 28, 28 })
                engine->noteOn (note, 1.0f);
            play (*engine, rate / 2);
            const auto signal = play (*engine, rate);
            // A square wave has no second partial: whatever is there was made by the dirt.
            return magnitude (signal, 2.0 * 41.2034) / magnitude (signal, 41.2034);
        };
        const double full = secondPartial (20.0f), split = secondPartial (200.0f);
        check (split < full * 0.6, "grave propre : salete restante dans le grave", split / full);
    }

    // 4. Metal
    {
        const auto partial = [] (float mode, float mix)
        {
            auto engine = std::make_unique<SwarmEngine>();
            Patch p = plain();
            p.cutoff = 12000.0f; p.metalMix = mix; p.metalMode = mode; p.metalRatio = 1.41f; p.detuneB = 0.0f;
            engine->setPatch (p);
            engine->prepare (rate);
            engine->noteOn (57, 0.9f);
            play (*engine, rate / 4);
            const auto signal = play (*engine, rate);
            return magnitude (signal, 220.0 * 2.41) / magnitude (signal, 220.0);
        };
        const double none = partial (0.0f, 0.0f), ring = partial (0.0f, 0.5f), fm = partial (1.0f, 0.8f);
        check (none < 0.01 && ring > 0.05, "metal anneau : partiel hors de la note", ring);
        check (fm > 0.05, "metal FM : partiel hors de la note", fm);
        auto engine = std::make_unique<SwarmEngine>();
        Patch p = plain();
        p.plateMix = 0.6f; p.plateDecay = 3.0f;
        engine->setPatch (p);
        engine->prepare (rate);
        engine->noteOn (48, 0.9f);
        play (*engine, rate / 5);
        engine->noteOff (48);
        play (*engine, rate);
        double tail = 0.0;
        for (const float value : play (*engine, rate / 4))
            tail = std::max (tail, static_cast<double> (std::abs (value)));
        check (tail > 0.001 && engine->getActiveVoiceCount() == 0, "tole : resonne apres la note", tail);
    }

    // 5. Playing
    {
        auto engine = std::make_unique<SwarmEngine>();
        Patch p = plain();
        p.glide = 0.4f;
        engine->setPatch (p);
        engine->prepare (rate);
        engine->setVoiceMode (VoiceMode::legato);
        engine->noteOn (57, 0.9f);
        play (*engine, rate / 4);
        engine->noteOn (69, 0.9f);
        play (*engine, rate * 3 / 20);
        const double middle = pitch (play (*engine, rate / 10), 200.0, 480.0);
        play (*engine, rate / 2);
        const double arrived = pitch (play (*engine, rate / 4), 200.0, 480.0);
        check (middle > 280.0 && middle < 345.0, "lie : hauteur a mi-chemin du glisse (Hz)", middle);
        check (std::abs (arrived - 440.0) < 3.0 && engine->getActiveVoiceCount() == 1, "lie : hauteur finale (Hz)", arrived);
        engine->noteOff (69);
        play (*engine, rate * 3 / 4);
        const double back = pitch (play (*engine, rate / 4), 200.0, 480.0);
        check (std::abs (back - 220.0) < 2.0, "lie : retour a la note tenue (Hz)", back);
        engine->noteOff (57);
        play (*engine, rate);
        check (engine->getActiveVoiceCount() == 0, "lie : silence apres la derniere note", engine->getActiveVoiceCount());

        engine->noteOn (69, 0.9f);
        const double fresh = pitch (play (*engine, rate / 10), 200.0, 480.0);
        check (std::abs (fresh - 440.0) < 8.0, "lie : pas de glisse sans chevauchement (Hz)", fresh);
        engine->noteOff (69);
        play (*engine, rate);

        engine->setVoiceMode (VoiceMode::mono);
        for (const int note : { 48, 50, 52, 53 })
        {
            engine->noteOn (note, 0.9f);
            play (*engine, 2000);
        }
        check (engine->getActiveVoiceCount() == 1, "mono : une seule voix", engine->getActiveVoiceCount());
        for (const int note : { 48, 53, 50, 52 })
            engine->noteOff (note);
        play (*engine, rate);
        check (engine->getActiveVoiceCount() == 0, "mono : silence apres la derniere note", engine->getActiveVoiceCount());

        engine->setVoiceMode (VoiceMode::poly);
        p.glide = 0.0f;
        p.unison = 3.0f;
        engine->setPatch (p);
        engine->noteOn (60, 0.9f);
        engine->noteOn (64, 0.9f);
        play (*engine, 100);
        check (engine->getActiveVoiceCount() == 6, "unisson 3 : deux notes, six voix", engine->getActiveVoiceCount());
        engine->noteOff (60);
        engine->noteOff (64);
        play (*engine, rate);
        check (engine->getActiveVoiceCount() == 0, "unisson : tout s'arrete", engine->getActiveVoiceCount());
    }

    // 6. Random settings at every sample rate: never a broken number, never above full scale.
    {
        Random random;
        random.seed (20261229u);
        double peak = 0.0;
        bool finite = true;
        for (int turn = 0; turn < 90 && finite; ++turn)
        {
            auto engine = std::make_unique<SwarmEngine>();
            engine->setQuality (turn % 2 == 0 ? Quality::precise : Quality::eco);
            engine->prepare (std::array<double, 4> { 44100.0, 48000.0, 96000.0, 22050.0 }[static_cast<size_t> (turn % 4)]);
            engine->setVoiceMode (static_cast<VoiceMode> (turn % 3));
            for (int change = 0; change < 5; ++change)
            {
                Patch p;
                const auto pick = [&random] (float low, float high) { return low + random.unipolar() * (high - low); };
                p.lifeA = pick (0, 1); p.lifeB = pick (0, 1); p.filterCharacter = pick (0, 1); p.filterPush = pick (0, 1);
                p.resonance = pick (0, 1); p.cutoff = 100.0f * std::pow (180.0f, random.unipolar()); p.drive = pick (0, 1);
                p.driveShape = pick (0, 1); p.driveBite = pick (0, 1); p.driveTone = pick (500, 18000); p.bassSplit = pick (20, 400);
                p.bassLevel = pick (-12, 12); p.metalMix = pick (0, 1); p.metalMode = pick (0, 1); p.metalRatio = pick (0.25f, 8);
                p.metalDecay = pick (0.02f, 8); p.plateMix = pick (0, 1); p.plateSize = pick (0, 1); p.plateDecay = pick (0.1f, 8);
                p.glide = pick (0, 0.3f); p.unison = pick (1, 4); p.voiceFilter = pick (0, 1) > 0.4f ? 1.0f : 0.0f;
                p.filterEnv = pick (-1, 1); p.filterMode = pick (0, 1); p.detuneA = pick (0, 60); p.tuneB = pick (-12, 12);
                p.shapeA = pick (0, 1); p.shapeB = pick (0, 1); p.output = 1.0f; p.lfoDepth = pick (0, 1); p.lfoRate = pick (0.1f, 12);
                engine->setPatch (p);
                for (int n = 0; n < 3; ++n)
                    engine->noteOn (24 + static_cast<int> (random.unipolar() * 80.0f), pick (0.3f, 1.0f));
                for (int i = 0; i < 6000; ++i)
                {
                    float l = 0.0f, r = 0.0f;
                    engine->renderSample (l, r);
                    finite = finite && std::isfinite (l) && std::isfinite (r);
                    peak = std::max ({ peak, static_cast<double> (std::abs (l)), static_cast<double> (std::abs (r)) });
                }
            }
        }
        check (finite && peak <= 1.0, "reglages au hasard : crete maximale", peak);
    }
    return allPassed ? 0 : 1;
}
