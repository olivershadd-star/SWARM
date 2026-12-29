#include "MotionSequencer.h"

namespace
{
float bounded (float value, float low, float high, float fallback) noexcept
{
    return std::isfinite (value) ? std::clamp (value, low, high) : fallback;
}

double wrapPhase (double phase) noexcept
{
    return phase - std::floor (phase);
}
}

static_assert (MotionSequencer::fieldCount <= 128);

MotionSequencer::MotionSequencer (const ParameterIds& parameterIds)
    : ids (parameterIds), tracks (std::make_unique<Tracks>())
{
    const auto defaults = defaultLanes();
    for (size_t i = 0; i < laneCount; ++i)
        setLane (i, defaults[i], true);
}

MotionSequencer::Curve MotionSequencer::reboundCurve() noexcept
{
    constexpr std::array<double, 6> times { 0.0, 0.32, 0.61, 0.73, 0.87, 1.0 };
    constexpr std::array<float, 6> levels { 0.12f, 0.96f, 0.08f, 0.34f, 0.12f, 0.12f };
    Curve curve;
    for (size_t i = 0; i <= intervals; ++i)
    {
        const auto phase = wrapPhase (3.0 * static_cast<double> (i) / intervals);
        const auto next = std::upper_bound (times.begin(), times.end(), phase);
        const auto j = static_cast<size_t> (next - times.begin() - 1);
        const auto t = static_cast<float> ((phase - times[j]) / (times[j + 1] - times[j]));
        curve[i] = anks::lerp (levels[j], levels[j + 1], t * t * (3.0f - 2.0f * t));
    }
    return curve;
}

float MotionSequencer::evaluate (const Curve& curve, double phase) noexcept
{
    const auto index = std::clamp (phase, 0.0, 1.0) * intervals;
    const auto i = std::min (static_cast<size_t> (index), intervals - 1);
    return anks::lerp (curve[i], curve[i + 1], static_cast<float> (index - static_cast<double> (i)));
}

int MotionSequencer::findField (const juce::String& id) const
{
    const auto item = std::find_if (ids.begin(), ids.end(), [&id] (const char* name) { return id == name; });
    return item != ids.end() ? static_cast<int> (item - ids.begin()) : -1;
}

std::array<MotionSequencer::Lane, MotionSequencer::laneCount> MotionSequencer::defaultLanes() const
{
    std::array<Lane, laneCount> result;
    const auto example = reboundCurve();
    for (auto& lane : result)
        lane.curve = example;
    result[0].routes[0] = { findField ("cutoff"), 0.75f };
    result[0].routes[1] = { findField ("shapeB"), -0.65f };
    return result;
}

void MotionSequencer::Snapshot::store (const Lane& lane, bool restart, bool isDefined) noexcept
{
    ++revision;
    for (size_t i = 0; i < curve.size(); ++i)
        curve[i].store (lane.curve[i]);
    for (size_t i = 0; i < routeCount; ++i)
    {
        fields[i].store (lane.routes[i].field);
        depths[i].store (lane.routes[i].depth);
    }
    seconds.store (lane.seconds);
    beatDivision.store (lane.beatDivision);
    recorded.store (lane.recorded);
    playing.store (lane.playing);
    defined.store (isDefined);
    if (restart)
        ++reset;
    ++revision;
}

bool MotionSequencer::Snapshot::tryLoad (Lane& destination, unsigned& lastRevision, unsigned& restart, bool& isDefined) const noexcept
{
    const auto before = revision.load();
    if ((before & 1u) != 0 || before == lastRevision)
        return false;
    Lane candidate;
    for (size_t i = 0; i < curve.size(); ++i)
        candidate.curve[i] = curve[i].load();
    for (size_t i = 0; i < routeCount; ++i)
        candidate.routes[i] = { fields[i].load(), depths[i].load() };
    candidate.seconds = seconds.load();
    candidate.beatDivision = beatDivision.load();
    candidate.recorded = recorded.load();
    candidate.playing = playing.load();
    const auto newReset = reset.load();
    const auto newDefined = defined.load();
    if (before != revision.load())
        return false;
    restart = newReset;
    isDefined = newDefined;
    lastRevision = before;
    destination = candidate;
    return true;
}

MotionSequencer::Lane MotionSequencer::getLane (size_t lane, unsigned& revision, size_t scope) const
{
    const std::lock_guard<std::mutex> guard (editMutex);
    revision = getRevision (lane, scope);
    return (*tracks)[hasCornerLane (lane, scope) ? scope : 0][lane].settings;
}

unsigned MotionSequencer::getRevision (size_t lane, size_t scope) const noexcept
{
    const auto shared = (*tracks)[0][lane].snapshot.revision.load (std::memory_order_acquire);
    if (scope == 0)
        return shared;
    return shared + (*tracks)[scope][lane].snapshot.revision.load (std::memory_order_acquire);
}

bool MotionSequencer::hasCornerLane (size_t lane, size_t scope) const noexcept
{
    return scope != 0 && (*tracks)[scope][lane].snapshot.defined.load (std::memory_order_acquire);
}

void MotionSequencer::useSharedLane (size_t lane, size_t scope)
{
    if (scope == 0)
        return;
    const std::lock_guard<std::mutex> guard (editMutex);
    auto& track = (*tracks)[scope][lane];
    if (hasCornerLane (lane, scope))
        track.snapshot.store (track.settings, true, false);
}

void MotionSequencer::bakeSegments (Lane& lane) noexcept
{
    if (lane.nodeCount < 2 || lane.nodeCount > maxNodes)
    {
        lane.nodeCount = 0;
        return;
    }
    const auto count = lane.nodeCount;
    for (size_t i = 0; i < count; ++i)
    {
        auto& node = lane.nodes[i];
        node.level = bounded (node.level, 0.0f, 1.0f, 0.5f);
        node.bend = bounded (node.bend, -1.0f, 1.0f, 0.0f);
        if (! std::isfinite (node.time)
            || (i > 0 && node.time - lane.nodes[i - 1].time < 0.5f / static_cast<float> (intervals)))
        {
            lane.nodeCount = 0;
            return;
        }
    }
    if (lane.nodes[0].time != 0.0f || lane.nodes[count - 1].time != 1.0f)
    {
        lane.nodeCount = 0;
        return;
    }
    if (! lane.recorded)
        lane.nodes[count - 1].level = lane.nodes[0].level;
    size_t segment = 0;
    for (size_t sample = 0; sample <= intervals; ++sample)
    {
        const auto phase = static_cast<float> (sample) / static_cast<float> (intervals);
        while (segment + 2 < count && phase > lane.nodes[segment + 1].time)
            ++segment;
        const auto& left = lane.nodes[segment];
        const auto& right = lane.nodes[segment + 1];
        const auto t = (phase - left.time) / (right.time - left.time);
        lane.curve[sample] = anks::lerp (left.level, right.level, t + left.bend * t * (t - 1.0f));
    }
}

juce::String MotionSequencer::getSourceName (size_t lane, size_t scope) const
{
    const std::lock_guard<std::mutex> guard (editMutex);
    return (*tracks)[hasCornerLane (lane, scope) ? scope : 0][lane].source;
}

void MotionSequencer::setSourceName (size_t lane, const juce::String& name, size_t scope)
{
    const std::lock_guard<std::mutex> guard (editMutex);
    (*tracks)[scope][lane].source = name;
}

unsigned MotionSequencer::setLane (size_t lane, Lane settings, bool restart, size_t scope)
{
    bakeSegments (settings);
    settings.seconds = bounded (settings.seconds, minimumSeconds, maximumSeconds, 3.0f);
    settings.beatDivision = std::clamp (settings.beatDivision, 0, static_cast<int> (beatLengths.size()));
    for (auto& point : settings.curve)
        point = bounded (point, 0.0f, 1.0f, 0.5f);
    if (! settings.recorded)
        settings.curve.back() = settings.curve.front();

    FieldMask seen;
    for (auto& route : settings.routes)
    {
        if (! juce::isPositiveAndBelow (route.field, static_cast<int> (fieldCount))
            || (seen & fieldBit (static_cast<size_t> (route.field))))
        {
            route.field = -1;
        }
        else
        {
            seen |= fieldBit (static_cast<size_t> (route.field));
        }
        route.depth = bounded (route.depth, -1.0f, 1.0f, 0.0f);
    }

    const std::lock_guard<std::mutex> guard (editMutex);
    auto& track = (*tracks)[scope][lane];
    restart = restart || (settings.playing && (! track.settings.playing
                                               || (scope != 0 && ! hasCornerLane (lane, scope))));
    track.settings = settings;
    track.snapshot.store (settings, restart, true);
    return getRevision (lane, scope);
}

juce::ValueTree MotionSequencer::save() const
{
    const std::lock_guard<std::mutex> guard (editMutex);
    juce::ValueTree state { "MotionSequencer" };
    state.setProperty ("tempo", getTempo(), nullptr);
    state.setProperty ("hostSync", followsHost(), nullptr);
    for (size_t scope = 0; scope < scopeCount; ++scope)
        for (size_t i = 0; i < laneCount; ++i)
            if (scope == 0 || hasCornerLane (i, scope))
            {
                auto child = saveLane ((*tracks)[scope][i].settings, i, scope);
                if ((*tracks)[scope][i].source.isNotEmpty())
                    child.setProperty ("source", (*tracks)[scope][i].source, nullptr);
                state.addChild (child, -1, nullptr);
            }
    return state;
}

juce::ValueTree MotionSequencer::saveLane (const Lane& lane, size_t index, size_t scope) const
{
    juce::ValueTree child { scope == 0 ? "Lane" : "CornerLane" };
    child.setProperty ("index", static_cast<int> (index), nullptr);
    if (scope != 0)
        child.setProperty ("scope", static_cast<int> (scope), nullptr);
    child.setProperty ("seconds", lane.seconds, nullptr);
    child.setProperty ("beatDivision", lane.beatDivision, nullptr);
    child.setProperty ("playing", lane.playing, nullptr);
    child.setProperty ("recorded", lane.recorded, nullptr);
    std::array<unsigned char, 2 * (intervals + 1)> samples;
    for (size_t j = 0; j < lane.curve.size(); ++j)
    {
        const auto code = static_cast<unsigned> (std::lround (lane.curve[j] * 65535.0f));
        samples[2 * j] = static_cast<unsigned char> (code & 255u);
        samples[2 * j + 1] = static_cast<unsigned char> (code >> 8u);
    }
    child.setProperty ("curve", juce::Base64::toBase64 (samples.data(), samples.size()), nullptr);
    for (const auto& route : lane.routes)
    {
        juce::ValueTree destination { "Route" };
        if (route.field >= 0)
            destination.setProperty ("target", ids[static_cast<size_t> (route.field)], nullptr);
        destination.setProperty ("depth", route.depth, nullptr);
        child.addChild (destination, -1, nullptr);
    }
    if (lane.nodeCount > 0)
    {
        juce::ValueTree segments { "Segments" };
        for (size_t j = 0; j < lane.nodeCount; ++j)
        {
            const auto& node = lane.nodes[j];
            juce::ValueTree point { "Node" };
            point.setProperty ("time", node.time, nullptr);
            point.setProperty ("level", node.level, nullptr);
            point.setProperty ("bend", node.bend, nullptr);
            segments.addChild (point, -1, nullptr);
        }
        child.addChild (segments, -1, nullptr);
    }
    return child;
}

void MotionSequencer::restore (const juce::ValueTree& state)
{
    setTempo (static_cast<float> (state.getProperty ("tempo", 120.0f)),
              static_cast<bool> (state.getProperty ("hostSync", false)));
    auto restored = defaultLanes();
    std::array<std::array<std::optional<Lane>, laneCount>, scopeCount - 1> corners;
    std::array<std::array<juce::String, laneCount>, scopeCount> sources;
    for (const auto& child : state)
    {
        const int index = static_cast<int> (child.getProperty ("index", -1));
        if (! juce::isPositiveAndBelow (index, static_cast<int> (laneCount)))
            continue;
        const auto i = static_cast<size_t> (index);
        if (child.hasType ("Lane"))
        {
            restoreLane (child, restored[i]);
            sources[0][i] = child["source"].toString().substring (0, 40);
        }
        else if (child.hasType ("CornerLane"))
        {
            const int scope = static_cast<int> (child.getProperty ("scope", 0));
            Lane lane;
            if (scope > 0 && scope < static_cast<int> (scopeCount) && restoreLane (child, lane))
            {
                corners[static_cast<size_t> (scope - 1)][i] = lane;
                sources[static_cast<size_t> (scope)][i] = child["source"].toString().substring (0, 40);
            }
        }
    }

    for (size_t i = 0; i < laneCount; ++i)
    {
        setLane (i, restored[i], true);
        for (size_t scope = 0; scope < scopeCount; ++scope)
            setSourceName (i, sources[scope][i], scope);
        for (size_t scope = 1; scope < scopeCount; ++scope)
        {
            const auto& corner = corners[scope - 1][i];
            if (corner.has_value())
                setLane (i, *corner, true, scope);
            else
                useSharedLane (i, scope);
        }
    }
}

bool MotionSequencer::restoreLane (const juce::ValueTree& child, Lane& lane) const
{
    const auto encoded = child["curve"].toString();
    juce::MemoryOutputStream data;
    constexpr auto bytes = 2 * (intervals + 1);
    if (encoded.length() > static_cast<int> (4 * ((bytes + 2) / 3))
        || ! juce::Base64::convertFromBase64 (data, encoded)
        || data.getDataSize() != bytes)
        return false;

    lane.seconds = static_cast<float> (child.getProperty ("seconds", 3.0f));
    lane.beatDivision = static_cast<int> (child.getProperty ("beatDivision", 0));
    lane.playing = static_cast<bool> (child["playing"]);
    lane.recorded = static_cast<bool> (child["recorded"]);
    const auto* samples = static_cast<const unsigned char*> (data.getData());
    for (size_t j = 0; j < lane.curve.size(); ++j)
        lane.curve[j] = static_cast<float> (samples[2 * j] + 256 * samples[2 * j + 1]) / 65535.0f;
    lane.routes = {};
    for (size_t j = 0; j < routeCount && j < static_cast<size_t> (child.getNumChildren()); ++j)
    {
        const auto route = child.getChild (static_cast<int> (j));
        lane.routes[j] = { findField (route["target"].toString()),
                           static_cast<float> (route.getProperty ("depth", 0.5f)) };
    }
    const auto segments = child.getChildWithName ("Segments");
    lane.nodeCount = 0;
    if (segments.getNumChildren() <= static_cast<int> (maxNodes))
        for (const auto& point : segments)
            if (point.hasType ("Node"))
                lane.nodes[lane.nodeCount++] = {
                    static_cast<float> (point.getProperty ("time", -1.0f)),
                    static_cast<float> (point.getProperty ("level", 0.5f)),
                    static_cast<float> (point.getProperty ("bend", 0.0f))
                };
    return true;
}

void MotionSequencer::prepare (double newSampleRate) noexcept
{
    playbackSampleRate = std::max (newSampleRate, 1.0);
    updateInterval = std::max (1, juce::roundToInt (playbackSampleRate * 0.001));
    destinations = blockDestinations = {};
    for (auto& scope : *tracks)
        for (auto& track : scope)
        {
            track.playback = {};
            track.displayedPhase.store (0.0f, std::memory_order_relaxed);
        }
    storePlayed ({});
}

void MotionSequencer::setTempo (float bpm, bool followHost) noexcept
{
    tempo.store (bounded (bpm, 30.0f, 300.0f, 120.0f), std::memory_order_relaxed);
    hostSync.store (followHost, std::memory_order_relaxed);
}

bool MotionSequencer::beginBlock (const HostClock& host, std::optional<std::array<float, 4>> weights) noexcept
{
    const bool hostAvailable = followsHost() && std::isfinite (host.bpm) && host.bpm > 0.0;
    const auto bpm = hostAvailable ? std::clamp (host.bpm, 1.0, 999.0) : static_cast<double> (getTempo());
    const bool transport = (hostAvailable || host.internal) && host.ppq.has_value() && std::isfinite (*host.ppq);
    morphing = weights.has_value();
    const auto scopeLimit = morphing ? scopeCount : size_t { 1 };
    destinations = {};
    for (size_t i = 0; i < laneCount; ++i)
    {
        auto& laneWeights = blockWeights[i];
        laneWeights.fill (0.0f);
        if (! morphing)
            laneWeights[0] = 1.0f;

        for (size_t scope = 0; scope < scopeLimit; ++scope)
        {
            auto& track = (*tracks)[scope][i];
            auto& lane = track.playback;
            const auto previousReset = lane.reset;
            if (track.snapshot.tryLoad (lane.settings, lane.revision, lane.reset, lane.defined)
                && (lane.reset != previousReset || ! lane.settings.playing || ! lane.defined))
            {
                lane.phase = 0.0;
                track.displayedPhase.store (0.0f, std::memory_order_relaxed);
            }
            if (scope != 0)
                laneWeights[lane.defined ? scope : 0] += (*weights)[scope - 1];

            if (! lane.defined || ! lane.settings.playing)
                continue;
            if (lane.settings.beatDivision == 0)
            {
                lane.phaseStep = 1.0 / (lane.settings.seconds * playbackSampleRate);
            }
            else
            {
                const auto beats = beatLengths[static_cast<size_t> (lane.settings.beatDivision - 1)];
                lane.phaseStep = bpm / (60.0 * beats * playbackSampleRate);
                if (transport)
                {
                    lane.phase = wrapPhase (*host.ppq / beats);
                    if (! host.playing)
                        lane.phaseStep = 0.0;
                }
            }
        }

        for (size_t scope = 0; scope < scopeLimit; ++scope)
        {
            const auto& lane = (*tracks)[scope][i].playback;
            if (laneWeights[scope] <= 0.0f || ! lane.settings.playing)
                continue;
            for (const auto& route : lane.settings.routes)
                if (route.field >= 0 && route.depth != 0.0f)
                    destinations |= fieldBit (static_cast<size_t> (route.field));
        }
    }
    blockDestinations = destinations;
    monitoredField = monitorField.load (std::memory_order_acquire);
    const int touched = touchField.load (std::memory_order_acquire);
    if (touched >= 0 && (destinations & fieldBit (static_cast<size_t> (touched))))
    {
        monitoredField = touched;
        monitoredPosition = touchPosition.load (std::memory_order_relaxed);
    }
    else if (monitoredField >= 0)
    {
        monitoredPosition = monitorPosition.load (std::memory_order_relaxed);
    }
    if (monitoredField >= 0)
        blockDestinations |= fieldBit (static_cast<size_t> (monitoredField));
    return static_cast<bool> (blockDestinations);
}

void MotionSequencer::apply (anks::Patch& patch, const KnobRanges& ranges, int sample) const noexcept
{
    std::array<float, fieldCount> offsets {}, strengths {}, gestures {};
    const auto scopeLimit = morphing ? scopeCount : size_t { 1 };
    for (size_t i = 0; i < laneCount; ++i)
    {
        std::array<float, fieldCount> laneStrengths {}, laneGestures {}, laneCoverage {};
        std::array<size_t, scopeCount * routeCount> recordedFields {};
        size_t recordedCount = 0;
        FieldMask recorded;
        for (size_t scope = 0; scope < scopeLimit; ++scope)
        {
            const auto& lane = (*tracks)[scope][i].playback;
            const auto weight = blockWeights[i][scope];
            if (weight <= 0.0f || ! lane.settings.playing)
                continue;
            const auto phase = wrapPhase (lane.phase + sample * lane.phaseStep);
            const auto value = evaluate (lane.settings.curve, phase);
            for (const auto& route : lane.settings.routes)
            {
                if (route.field < 0 || route.depth == 0.0f)
                    continue;
                const auto field = static_cast<size_t> (route.field);
                if (lane.settings.recorded)
                {
                    if (! (recorded & fieldBit (field)))
                        recordedFields[recordedCount++] = field;
                    recorded |= fieldBit (field);
                    const auto depth = weight * std::abs (route.depth);
                    laneCoverage[field] += weight;
                    laneStrengths[field] += depth;
                    laneGestures[field] += depth * (route.depth > 0.0f ? value : 1.0f - value);
                }
                else
                {
                    offsets[field] += weight * (value - 0.5f) * route.depth;
                }
            }
        }
        // Between tracks, the last recorded gesture takes priority, proportionally to
        // its corner coverage. A fully present gesture keeps the legacy precedence.
        for (size_t j = 0; j < recordedCount; ++j)
        {
            const auto field = recordedFields[j];
            const auto remainder = 1.0f - std::min (laneCoverage[field], 1.0f);
            gestures[field] = laneGestures[field] + remainder * gestures[field];
            strengths[field] = laneStrengths[field] + remainder * strengths[field];
        }
    }

    for (size_t i = 0; i < fieldCount; ++i)
    {
        if (! (blockDestinations & fieldBit (i)))
            continue;
        auto& value = patch.*anks::patchFields[i];
        if (static_cast<int> (i) == monitoredField)
        {
            value = static_cast<float> (ranges[i].convertFrom0to1 (monitoredPosition));
        }
        else
        {
            const auto base = static_cast<float> (ranges[i].convertTo0to1 (value));
            const auto position = (1.0f - strengths[i]) * base + gestures[i] + offsets[i];
            value = static_cast<float> (ranges[i].convertFrom0to1 (std::clamp (position, 0.0f, 1.0f)));
        }
    }
}

void MotionSequencer::endBlock (int samples, const anks::Patch& patch) noexcept
{
    const auto scopeLimit = morphing ? scopeCount : size_t { 1 };
    for (size_t scope = 0; scope < scopeLimit; ++scope)
        for (auto& track : (*tracks)[scope])
        {
            auto& lane = track.playback;
            if (lane.defined && lane.settings.playing)
            {
                lane.phase = wrapPhase (lane.phase + samples * lane.phaseStep);
                track.displayedPhase.store (static_cast<float> (lane.phase), std::memory_order_relaxed);
            }
        }
    if (blockDestinations)
        for (size_t i = 0; i < fieldCount; ++i)
            if ((blockDestinations & fieldBit (i)))
                playedValues[i].store (patch.*anks::patchFields[i], std::memory_order_relaxed);
    storePlayed (blockDestinations);
}

MotionSequencer::FieldMask MotionSequencer::readPlayback (anks::Patch& patch) const noexcept
{
    const FieldMask mask { playedLow.load (std::memory_order_acquire), playedHigh.load (std::memory_order_acquire) };
    if (mask)
        for (size_t i = 0; i < fieldCount; ++i)
            if ((mask & fieldBit (i)))
                patch.*anks::patchFields[i] = playedValues[i].load (std::memory_order_relaxed);
    return mask;
}

float MotionSequencer::getPhase (size_t lane, size_t scope) const noexcept
{
    return (*tracks)[hasCornerLane (lane, scope) ? scope : 0][lane].displayedPhase.load (std::memory_order_relaxed);
}

void MotionSequencer::monitorKnob (int field, float position) noexcept
{
    monitorPosition.store (position, std::memory_order_relaxed);
    monitorField.store (field, std::memory_order_release);
}


void MotionSequencer::touchKnob (int field, float position) noexcept
{
    touchPosition.store (position, std::memory_order_relaxed);
    touchField.store (field, std::memory_order_release);
}
