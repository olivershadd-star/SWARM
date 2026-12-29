#include "Mutator.h"
#include "PluginProcessor.h"
#include <string_view>

namespace
{
bool isOneOf (std::string_view key, std::initializer_list<std::string_view> names)
{
    return std::find (names.begin(), names.end(), key) != names.end();
}

std::string_view keyOf (size_t field) { return SwarmProcessor::patchParameterIds[field]; }
}

int Mutator::blockOf (size_t field) noexcept
{
    const auto key = keyOf (field);
    if (isOneOf (key, { "detuneA", "widthA", "motionA", "tuneA", "densityA", "shapeA", "centerA", "pulseA", "spreadA", "panMotionA", "ampMotionA", "lifeA" }))
        return swarmA;
    if (isOneOf (key, { "detuneB", "widthB", "motionB", "tuneB", "densityB", "shapeB", "centerB", "pulseB", "spreadB", "panMotionB", "ampMotionB", "lifeB", "mix" }))
        return swarmB;
    if (isOneOf (key, { "cutoff", "resonance", "filterMode", "keyTrack", "filterCharacter", "filterPush" }))
        return filter;
    if (isOneOf (key, { "drive", "driveShape", "driveBite", "driveMix", "driveTone", "bassSplit", "bassLevel" }))
        return dirt;
    if (isOneOf (key, { "metalMix", "metalMode", "metalRatio", "metalDecay", "plateMix", "plateSize", "plateDecay" }))
        return metal;
    if (isOneOf (key, { "lfoRate", "lfoDepth", "lfoMix", "lfoShape", "lfoDetune", "lfoWave", "lfoPoly", "routeDepth1", "routeDepth2" }))
        return curves;
    if (isOneOf (key, { "attack", "release", "decay", "sustain", "filterDecay", "filterEnv" }))
        return envelopes;
    if (isOneOf (key, { "delayMix", "delayTime", "delayFeedback", "chorusMix", "chorusRate", "chorusDepth", "reverbMix", "reverbDecay", "reverbDamping" }))
        return space;
    return -1; // Volume, playing style and wheel settings belong to the player.
}

Mutator::Mutator (SwarmProcessor& p) : processor (p) {}

float Mutator::gaussian()
{
    float sum = 0.0f;
    for (int i = 0; i < 6; ++i)
        sum += random.nextFloat();
    return (sum - 3.0f) * 1.414f;
}

juce::MemoryBlock Mutator::currentState() const
{
    juce::MemoryBlock state;
    processor.getStateInformation (state);
    return state;
}

void Mutator::restore (const juce::MemoryBlock& state)
{
    processor.restoreSound (state);
}

Mutator::Listening Mutator::listen (const anks::Patch& patch, const anks::OscillatorLayout& layout, anks::VoiceRoutes routes)
{
    constexpr int rate = 44100, note = 40, held = rate * 45 / 100, total = rate * 6 / 10;
    const auto engine = std::make_unique<anks::SwarmEngine>();
    engine->setPatch (patch);
    engine->setOscillatorLayout (layout);
    engine->setVoiceRoutes (routes);
    engine->prepare (rate);
    engine->noteOn (note, 0.85f);
    std::vector<float> sound (static_cast<size_t> (total));
    double loudest = 0.0, window = 0.0;
    float smooth = 0.0f;
    for (int i = 0; i < total; ++i)
    {
        if (i == held)
            engine->noteOff (note);
        float left = 0.0f, right = 0.0f;
        engine->renderSample (left, right);
        const float mono = 0.5f * (left + right);
        sound[static_cast<size_t> (i)] = mono;
        smooth += 0.02f * (mono - smooth);        // The ear is less sensitive to the low end.
        const float heard = mono - 0.6f * smooth;
        window += (static_cast<double> (heard) * heard - window) / (rate * 0.09);
        loudest = std::max (loudest, window);
    }
    Listening result;
    result.level = static_cast<float> (std::sqrt (loudest));
    const float period = static_cast<float> (rate) / 82.4f * 2.5f;
    float peak = 0.0001f;
    for (size_t i = 0; i < waveSize; ++i)
    {
        const auto at = static_cast<size_t> (rate / 6) + static_cast<size_t> (period * static_cast<float> (i) / waveSize);
        result.wave[i] = sound[at];
        peak = std::max (peak, std::abs (sound[at]));
    }
    for (auto& value : result.wave)
        value /= peak;
    return result;
}

Mutator::Listening Mutator::listenToCurrent() const
{
    return listen (processor.getEffectivePatch(), processor.getOscillatorLayout(), processor.getVoiceRoutes());
}

void Mutator::changeSound()
{
    // The same change is applied to the live knobs and to the four corners of the pad.
    std::array<anks::Patch, 5> sounds;
    sounds[0] = processor.getLivePatch();
    for (int i = 0; i < 4; ++i)
        sounds[static_cast<size_t> (i + 1)] = processor.getScene (i);

    const auto heard = processor.getEffectivePatch();
    for (size_t field = 0; field < anks::patchFields.size(); ++field)
    {
        const int block = blockOf (field);
        if (block < 0 || locked[static_cast<size_t> (block)])
            continue;
        const auto key = keyOf (field);
        const auto member = anks::patchFields[field];
        const auto& range = processor.getKnobRange (field);
        const auto setAll = [&] (float value)
        {
            for (auto& sound : sounds)
                sound.*member = value;
        };
        const auto chance = [this] (float probability) { return random.nextFloat() < probability; };

        if (key == "tuneA" || key == "tuneB")
        {
            constexpr std::array<float, 8> intervals { -12.0f, -12.0f, -7.0f, -5.0f, 0.0f, 5.0f, 7.0f, 12.0f };
            if (chance (0.30f * force))
                setAll (intervals[static_cast<size_t> (random.nextInt (8))]);
            continue;
        }
        if (key == "filterCharacter" || key == "driveShape" || key == "metalMode")
        {
            if (chance (0.45f * force))
                setAll (0.5f * static_cast<float> (random.nextInt (3)));
            continue;
        }
        const bool dosage = isOneOf (key, { "metalMix", "plateMix", "delayMix", "chorusMix", "reverbMix" });
        if (dosage && heard.*member < 0.01f)
        {
            if (chance (0.10f + 0.40f * force))
                setAll (0.10f + 0.45f * random.nextFloat() * (0.4f + 0.6f * force));
            continue;
        }
        if (isOneOf (key, { "routeDepth1", "routeDepth2", "lfoDepth", "lfoMix", "lfoShape", "lfoDetune" })
            && std::abs (heard.*member) < 0.01f && ! chance (0.35f * force))
            continue;
        if (! chance (0.35f + 0.5f * force))
            continue;
        const double change = gaussian() * (0.04f + 0.30f * force);
        for (auto& sound : sounds)
        {
            const auto position = std::clamp (range.convertTo0to1 (sound.*member) + change, 0.0, 1.0);
            sound.*member = static_cast<float> (range.convertFrom0to1 (position));
        }
        if (key == "cutoff")
            for (auto& sound : sounds)
                sound.cutoff = std::max (sound.cutoff, 170.0f);
        if (key == "attack" && heard.attack < 0.5f)
            for (auto& sound : sounds)
                sound.attack = std::min (sound.attack, 0.7f);
    }
    processor.replaceSound (sounds[0], { sounds[1], sounds[2], sounds[3], sounds[4] });
}

void Mutator::changeCurves()
{
    if (locked[curves])
        return;
    bool playing = false;
    for (size_t lane = 0; lane < MotionSequencer::laneCount; ++lane)
        for (size_t scope = 0; scope < MotionSequencer::scopeCount; ++scope)
        {
            if (scope != 0 && ! processor.motion.hasCornerLane (lane, scope))
                continue;
            unsigned revision = 0;
            auto settings = processor.motion.getLane (lane, revision, scope);
            if (! settings.playing)
                continue;
            playing = true;
            const float lift = gaussian() * 0.35f * force, stretch = 1.0f + gaussian() * 0.6f * force;
            const auto bend = [=] (float level) { return std::clamp (0.5f + (level - 0.5f) * stretch + lift, 0.0f, 1.0f); };
            for (auto& level : settings.curve) level = bend (level);
            for (size_t n = 0; n < settings.nodeCount; ++n)
                settings.nodes[n].level = bend (settings.nodes[n].level);
            for (auto& route : settings.routes)
                if (route.field >= 0)
                    route.depth = std::clamp (route.depth + gaussian() * 0.5f * force, -1.0f, 1.0f);
            if (settings.beatDivision == 0 && ! settings.recorded)
                settings.seconds = std::clamp (settings.seconds * std::exp2 (gaussian() * force), 0.2f, 24.0f);
            processor.motion.setLane (lane, settings, false, scope);
        }
    if (playing || random.nextFloat() > 0.5f * force)
        return;

    unsigned revision = 0;
    auto lane = processor.motion.getLane (0, revision);
    lane.playing = true;
    lane.recorded = false;
    lane.beatDivision = 3 + random.nextInt (5);
    lane.nodeCount = static_cast<size_t> (3 + random.nextInt (5));
    for (size_t i = 0; i < lane.nodeCount; ++i)
        lane.nodes[i] = { static_cast<float> (i) / static_cast<float> (lane.nodeCount - 1), random.nextFloat(), 1.6f * random.nextFloat() - 0.8f };
    constexpr std::array<const char*, 6> targets { "cutoff", "mix", "shapeB", "drive", "metalMix", "resonance" };
    const auto wanted = std::string_view (targets[static_cast<size_t> (random.nextInt (6))]);
    lane.routes = {};
    for (size_t field = 0; field < anks::patchFields.size(); ++field)
        if (keyOf (field) == wanted)
            lane.routes[0] = { static_cast<int> (field), 0.35f + 0.5f * random.nextFloat() };
    processor.motion.setSourceName (0, {});
    processor.motion.setLane (0, lane, true);
}

void Mutator::mutate (float amount)
{
    force = std::clamp (amount, 0.02f, 1.0f);
    if (trials.empty())
    {
        Trial start;
        start.state = currentState();
        start.wave = listenToCurrent().wave;
        start.kept = true;
        trials.push_back (std::move (start));
        active = base = 0;
        nextNumber = 1;
    }
    else
    {
        trials[active].state = currentState(); // Keep what was turned by hand since.
    }

    restore (trials[base].state);
    const auto reference = listenToCurrent().level;
    Listening found;
    for (int attempt = 0; attempt < 6; ++attempt)
    {
        if (attempt > 0)
            restore (trials[base].state);
        changeSound();
        found = listenToCurrent();
        if (std::isfinite (found.level) && found.level > 0.12f * reference)
            break;
    }
    if (reference > 0.0005f && found.level > 0.0001f)
        processor.scaleVolume (std::clamp (reference / found.level, 0.35f, 2.5f)); // Louder always sounds better: compare fairly.
    changeCurves();

    Trial trial;
    trial.state = currentState();
    trial.wave = found.wave;
    trial.number = nextNumber++;
    if (trials.size() == historySize)
    {
        size_t oldest = 1;
        while (oldest < trials.size() - 1 && (trials[oldest].kept || oldest == base))
            ++oldest;
        trials.erase (trials.begin() + static_cast<std::ptrdiff_t> (oldest));
        if (base > oldest)
            --base;
    }
    trials.push_back (std::move (trial));
    active = trials.size() - 1;
}

void Mutator::keep()
{
    if (trials.empty())
        return;
    trials[active].state = currentState();
    trials[active].kept = true;
    base = active;
}

void Mutator::discard()
{
    if (trials.empty() || active == base)
        return;
    trials.erase (trials.begin() + static_cast<std::ptrdiff_t> (active));
    if (base > active)
        --base;
    active = base;
    restore (trials[active].state);
}

void Mutator::select (size_t trial)
{
    if (trial >= trials.size() || trial == active)
        return;
    trials[active].state = currentState();
    active = trial;
    if (trials[trial].kept)
        base = trial;
    restore (trials[trial].state);
}

std::optional<gesture::Reading> gesture::read (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 64 || reader->sampleRate < 1000.0 || reader->numChannels == 0)
        return {};
    const auto longest = static_cast<juce::int64> (reader->sampleRate * MotionSequencer::maximumSeconds);
    const int length = static_cast<int> (std::min (reader->lengthInSamples, longest));
    juce::AudioBuffer<float> audio (static_cast<int> (std::min (2u, reader->numChannels)), length);
    if (! reader->read (&audio, 0, length, 0, true, true))
        return {};
    std::vector<float> mono (static_cast<size_t> (length), 0.0f);
    for (int c = 0; c < audio.getNumChannels(); ++c)
        for (int i = 0; i < length; ++i)
            if (std::isfinite (audio.getSample (c, i)))
                mono[static_cast<size_t> (i)] += audio.getSample (c, i) / static_cast<float> (audio.getNumChannels());

    float peak = 0.0f;
    for (const float value : mono)
        peak = std::max (peak, std::abs (value));
    if (peak < 0.00005f)
        return {};
    const auto audible = [peak] (float value) { return std::abs (value) > peak * 0.004f; };
    const auto first = std::find_if (mono.begin(), mono.end(), audible);
    const auto last = std::find_if (mono.rbegin(), mono.rend(), audible).base();
    mono = std::vector<float> (first, last);
    const auto count = mono.size();
    if (count < 64)
        return {};

    Reading result;
    result.name = file.getFileName();
    result.seconds = std::clamp (static_cast<float> (static_cast<double> (count) / reader->sampleRate),
                                 MotionSequencer::minimumSeconds, MotionSequencer::maximumSeconds);
    constexpr size_t columns = 180, points = MotionSequencer::intervals + 1;
    result.peaks.assign (columns, 0.0f);
    for (size_t i = 0; i < count; ++i)
        result.peaks[i * columns / count] = std::max (result.peaks[i * columns / count], std::abs (mono[i]) / peak);

    // Sums over any stretch of the sound in constant time.
    std::vector<double> energy (count + 1, 0.0), slope (count + 1, 0.0);
    for (size_t i = 0; i < count; ++i)
    {
        const double step = i == 0 ? 0.0 : static_cast<double> (mono[i]) - mono[i - 1];
        energy[i + 1] = energy[i] + static_cast<double> (mono[i]) * mono[i];
        slope[i + 1] = slope[i] + step * step;
    }
    const auto half = std::max<size_t> (16, static_cast<size_t> (reader->sampleRate * 0.012));
    double loudest = 1.0e-12;
    std::array<double, points> level {}, tone {};
    for (size_t p = 0; p < points; ++p)
    {
        const auto centre = p * (count - 1) / (points - 1);
        const auto from = centre > half ? centre - half : 0, to = std::min (count, centre + half);
        const double e = energy[to] - energy[from];
        level[p] = std::sqrt (e / static_cast<double> (to - from));
        loudest = std::max (loudest, level[p]);
        tone[p] = e > 0.0 ? std::log2 (20.0 + reader->sampleRate / (2.0 * anks::pi) * std::sqrt ((slope[to] - slope[from]) / e)) : 0.0;
    }
    double held = 0.0, low = 100.0, high = 0.0;
    for (size_t p = 0; p < points; ++p)
    {
        result.volume[p] = static_cast<float> (std::pow (level[p] / loudest, 0.6));
        if (level[p] > loudest * 0.02)
            held = held == 0.0 ? tone[p] : held + 0.25 * (tone[p] - held);
        tone[p] = held;
        if (held > 0.0)
        {
            low = std::min (low, held);
            high = std::max (high, held);
        }
    }
    for (size_t p = 0; p < points; ++p)
        result.brightness[p] = high - low < 0.05 ? 0.5f : static_cast<float> (std::clamp ((tone[p] - low) / (high - low), 0.0, 1.0));
    return result;
}
