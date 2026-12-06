#pragma once

#include <JuceHeader.h>
#include "DSP/SwarmEngine.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

class MotionSequencer
{
public:
    static constexpr size_t laneCount = 3, routeCount = 3, intervals = 2048;
    static constexpr float minimumSeconds = 0.125f, maximumSeconds = 32.0f;
    static constexpr std::array<float, 8> beatLengths { 0.25f, 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 8.0f, 16.0f };
    static constexpr size_t scopeCount = 5; // Shared, then Morph corners A–D.
    static constexpr size_t fieldCount = anks::patchFields.size();
    using Curve = std::array<float, intervals + 1>;
    using ParameterIds = std::array<const char*, fieldCount>;
    using KnobRanges = std::array<juce::NormalisableRange<double>, fieldCount>;
    using FieldMask = std::uint64_t;

    struct Route
    {
        int field = -1;
        float depth = 0.5f;
    };

    struct Node { float time = 0.0f, level = 0.5f, bend = 0.0f; };
    static constexpr size_t maxNodes = 32;

    struct Lane
    {
        Curve curve {};
        std::array<Node, maxNodes> nodes {};
        size_t nodeCount = 0;
        std::array<Route, routeCount> routes {};
        float seconds = 3.0f;
        int beatDivision = 0;
        bool playing = false;
        bool recorded = false;
    };

    explicit MotionSequencer (const ParameterIds&);
    static Curve reboundCurve() noexcept;
    static void bakeSegments (Lane&) noexcept;
    static float evaluate (const Curve&, double phase) noexcept;
    static FieldMask fieldBit (size_t field) noexcept { return FieldMask { 1 } << field; }

    Lane getLane (size_t lane, unsigned& revision, size_t scope = 0) const;
    unsigned getRevision (size_t lane, size_t scope = 0) const noexcept;
    bool hasCornerLane (size_t lane, size_t scope) const noexcept;
    unsigned setLane (size_t lane, Lane, bool restart = false, size_t scope = 0);
    void useSharedLane (size_t lane, size_t scope);
    juce::ValueTree save() const;
    void restore (const juce::ValueTree&);

    void prepare (double sampleRate) noexcept;
    struct HostClock
    {
        double bpm = 0.0;
        std::optional<double> ppq;
        bool playing = true;
    };
    void setTempo (float bpm, bool followHost) noexcept;
    float getTempo() const noexcept { return tempo.load (std::memory_order_relaxed); }
    bool followsHost() const noexcept { return hostSync.load (std::memory_order_relaxed); }
    bool beginBlock (const HostClock&, std::optional<std::array<float, 4>> weights = {}) noexcept;
    bool beginBlock() noexcept { return beginBlock (HostClock {}); }
    int getUpdateInterval() const noexcept { return updateInterval; }
    void apply (anks::Patch&, const KnobRanges&, int sample) const noexcept;
    void endBlock (int samples, const anks::Patch&) noexcept;
    FieldMask readPlayback (anks::Patch&) const noexcept;
    float getPhase (size_t lane, size_t scope = 0) const noexcept;
    void monitorKnob (int field, float position = 0.0f) noexcept;
    void touchKnob (int field, float position = 0.0f) noexcept;

private:
    struct Snapshot
    {
        std::atomic<unsigned> revision { 0 }, reset { 0 };
        std::array<std::atomic<float>, intervals + 1> curve {};
        std::array<std::atomic<int>, routeCount> fields {};
        std::array<std::atomic<float>, routeCount> depths {};
        std::atomic<float> seconds { 3.0f };
        std::atomic<int> beatDivision { 0 };
        std::atomic<bool> playing { false }, recorded { false }, defined { false };

        void store (const Lane&, bool restart, bool isDefined) noexcept;
        bool tryLoad (Lane&, unsigned& lastRevision, unsigned& restart, bool& isDefined) const noexcept;
    };

    int findField (const juce::String&) const;
    std::array<Lane, laneCount> defaultLanes() const;
    const ParameterIds& ids;
    mutable std::mutex editMutex;

    struct PlaybackLane
    {
        Lane settings;
        unsigned revision = 0, reset = 0;
        double phase = 0.0, phaseStep = 0.0;
        bool defined = false;
    };

    struct Track
    {
        Lane settings;
        Snapshot snapshot;
        PlaybackLane playback;
        std::atomic<float> displayedPhase { 0.0f };
    };
    using Tracks = std::array<std::array<Track, laneCount>, scopeCount>;
    std::unique_ptr<Tracks> tracks;
    std::array<std::array<float, scopeCount>, laneCount> blockWeights {};
    bool morphing = false;
    juce::ValueTree saveLane (const Lane&, size_t index, size_t scope) const;
    bool restoreLane (const juce::ValueTree&, Lane&) const;
    std::array<std::atomic<float>, fieldCount> playedValues {};
    std::atomic<FieldMask> playedFields { 0 };
    std::atomic<int> monitorField { -1 };
    std::atomic<float> monitorPosition { 0.0f };
    std::atomic<int> touchField { -1 };
    std::atomic<float> touchPosition { 0.0f };
    FieldMask destinations = 0, blockDestinations = 0;
    int monitoredField = -1, updateInterval = 48;
    float monitoredPosition = 0.0f;
    double playbackSampleRate = 48000.0;
    std::atomic<float> tempo { 120.0f };
    std::atomic<bool> hostSync { false };
};
