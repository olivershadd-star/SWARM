#pragma once
#include "KinetaktSequence.h"
#include <cstring>
#include <memory>
#include <type_traits>
#include <vector>
namespace anks::kinetakt {
template <class A> void fields(A& a, lab::TrigLock& v) { a(v.param, v.value); }
template <class A> void fields(A& a, lab::TrigSceneLock& v) { a(v.track, v.param, v.value); }
template <class A> void fields(A& a, lab::TrigLfo& v) {
    a(v.wave, v.speed, v.mode, v.destination, v.depth);
}
template <class A> void fields(A& a, lab::TrigStep& v) {
    a(v.trig, v.note, v.velocity, v.length, v.probability, v.condition, v.micro, v.retrig,
      v.slide, v.lockCount, v.locks);
}
template <class A> void fields(A& a, lab::TrigTrack& v) {
    a(v.lfo, v.sendReverb, v.sendDelay, v.extra, v.arpMode, v.arpSpeed, v.arpOctaves, v.arpGate,
      v.type, v.length, v.speed, v.midiChannel, v.defaultNote, v.defaultVelocity, v.defaultLength,
      v.ccNumber, v.ccValue, v.steps);
}
template <class A> void fields(A& a, lab::TrigScene& v) { a(v.count, v.locks); }
template <class A> void fields(A& a, lab::TrigPattern& v) {
    a(v.sceneA, v.sceneB, v.scenes, v.masterLength, v.swing, v.tracks);
}
template <class A> void fields(A& a, lab::PadEdit& v) {
    a(v.start, v.end, v.gain, v.semitones, v.fadeMs, v.pan, v.mute, v.attack, v.decay,
      v.sustain, v.release, v.loopSync, v.sourceBpm, v.samplePlay);
}
template <class A> void fields(A& a, lab::SongStep& v) { a(v.sequence, v.repeats); }
template <class A> void fields(A& a, SynthRecall& v) {
    a(v.enabled, v.fill, v.sceneA, v.sceneB, v.swing, v.crossfader, v.scenes);
}
template <class A> void fields(A& a, Block& v) { a(v.pattern, v.bars, v.cuts); }
template <class A> void fields(A& a, CurvePoint& v) { a(v.at, v.value); }
template <class A> void fields(A& a, LongCurve& v) { a(v.target, v.active, v.count, v.points); }
template <class A> void fields(A& a, Arrangement& v) { a(v.count, v.blocks, v.curves); }
template <class A> void fields(A& a, PatternName& v) { a(v.text, v.parent); }
// Everything except the patterns, which are written only when they hold something.
template <class A> void projectFields(A& a, Project& v) {
    a(v.edits, v.sequence, v.crossfader, v.names, v.knobTargets, v.playModes, v.arrangement, v.arranging, v.startAt);
}
template <class T, size_t N, class A> void fields(A& a, std::array<T, N>& v) {
    for (auto& x : v)
        a(x);
}
class Writer {
    std::vector<uint8_t> bytes{'K', 'I', 'N', 1};
    template <class T> void scalar(T& value) {
        uint64_t bits = 0;
        if constexpr (std::is_floating_point_v<T>)
            std::memcpy(&bits, &value, sizeof(T));
        else
            bits = uint64_t(value);
        for (size_t n = 0; n < sizeof(T); ++n)
            bytes.push_back(uint8_t(bits >> (8 * n)));
    }
public:
    template <class T> void one(T& value) {
        if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>)
            scalar(value);
        else
            fields(*this, value);
    }
    template <class... T> void operator()(T&... v) { (one(v), ...); }
    std::vector<uint8_t> take() { return std::move(bytes); }
};
class Reader {
    const uint8_t* bytes;
    size_t size, offset = 4;
    template <class T> void scalar(T& value) {
        if (offset > size || sizeof(T) > size - offset) {
            valid = false;
            return;
        }
        uint64_t bits = 0;
        for (size_t n = 0; n < sizeof(T); ++n)
            bits |= uint64_t(bytes[offset++]) << (8 * n);
        if constexpr (std::is_floating_point_v<T>) {
            std::memcpy(&value, &bits, sizeof(T));
            valid &= std::isfinite(value);
        } else
            value = T(bits);
    }
public:
    bool valid;
    Reader(const void* data, size_t count) : bytes(static_cast<const uint8_t*>(data)), size(count),
        valid(count >= 4 && count < 4000000 && data != nullptr) {
        if (valid)
            valid = bytes[0] == 'K' && bytes[1] == 'I' && bytes[2] == 'N' && bytes[3] == 1;
    }
    template <class T> void one(T& value) {
        if (!valid)
            return;
        if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>)
            scalar(value);
        else
            fields(*this, value);
    }
    template <class... T> void operator()(T&... v) { (one(v), ...); }
    bool finished() const { return valid && offset == size; }
};
inline bool validateTrack(lab::TrigTrack& t, int index) {
    if (t.length < 1 || t.length > 64 || t.speed >= lab::TrigSpeeds || t.defaultNote > 127
        || t.defaultVelocity < 1 || t.defaultVelocity > 127 || t.defaultLength < 1
        || t.defaultLength > 64 || t.arpMode >= lab::ArpModes || t.arpSpeed >= lab::ArpSpeeds
        || t.arpOctaves < 1 || t.arpOctaves > 4 || t.arpGate < 5 || t.arpGate > 100)
        return false;
    if (t.lfo.wave >= lab::LfoWaves || t.lfo.speed >= lab::TrigLfoSpeeds || t.lfo.mode >= lab::LfoModes
        || (t.lfo.destination != lab::TrigLfoNone && t.lfo.destination >= lab::TrigParamCount))
        return false;
    t.type = index == synthTrack ? lab::TrigTrackType::Midi : lab::TrigTrackType::Audio;
    for (const auto& st : t.steps) {
        if (st.lockCount > 8 || st.micro < -23 || st.micro > 23 || st.retrig < 1 || st.retrig > 8
            || st.length < 1 || st.length > 64 || st.probability > 100 || st.velocity > 127
            || st.note < -1 || st.condition >= lab::trigConditionCount())
            return false;
        for (int i = 0; i < st.lockCount; ++i)
            if (st.locks[size_t(i)].param >= lab::TrigParamCount
                || st.locks[size_t(i)].value < 0 || st.locks[size_t(i)].value > 1000)
                return false;
    }
    return true;
}
inline bool validateSong(const Arrangement& song) {
    if (song.count < 0 || song.count > maxBlocks)
        return false;
    for (const auto& block : song.blocks)
        if (block.pattern < 0 || block.pattern >= lab::Sequences || block.bars < 1 || block.bars > 256)
            return false;
    for (const auto& curve : song.curves) {
        if (curve.count > curvePoints)
            return false;
        for (int i = 0; i < curve.count; ++i)
            if (curve.points[size_t(i)].at < 0 || curve.points[size_t(i)].value < 0 || curve.points[size_t(i)].value > 1
                || (i > 0 && curve.points[size_t(i)].at < curve.points[size_t(i - 1)].at))
                return false;
    }
    return true;
}
inline bool validate(Project& p) {
    if (p.sequence < 0 || p.sequence >= lab::Sequences || p.crossfader < 0 || p.crossfader > 1
        || p.startAt < 0 || !validateSong(p.arrangement))
        return false;
    for (auto mode : p.playModes)
        if (mode > 3)
            return false;
    for (auto& name : p.names) {
        name.text.back() = 0;
        if (name.parent < -1 || name.parent >= lab::Sequences)
            return false;
    }
    for (auto& pattern : p.patterns) {
        if (pattern.masterLength < 0 || pattern.masterLength > 1024 || pattern.swing < 50
            || pattern.swing > 80 || pattern.sceneA < 0 || pattern.sceneA >= 16
            || pattern.sceneB < 0 || pattern.sceneB >= 16)
            return false;
        for (int t = 0; t < 16; ++t)
            if (!validateTrack(pattern.tracks[size_t(t)], t))
                return false;
        for (const auto& scene : pattern.scenes) {
            if (scene.count > 64)
                return false;
            for (int i = 0; i < scene.count; ++i) {
                const auto& lock = scene.locks[size_t(i)];
                if (lock.track >= 16 || lock.param >= lab::TrigParamCount
                    || lock.value < 0 || lock.value > 1000)
                    return false;
            }
        }
    }
    return true;
}
inline std::vector<uint8_t> bytesOf(lab::TrigPattern& pattern) {
    Writer writer;
    writer.one(pattern);
    return writer.take();
}
inline std::vector<uint8_t> encode(Project& project) {
    auto blank = std::make_unique<Project>();
    const auto empty = bytesOf(blank->patterns[0]);
    Writer writer;
    projectFields(writer, project);
    for (auto& pattern : project.patterns) {
        bool used = bytesOf(pattern) != empty;
        writer.one(used);
        if (used)
            writer.one(pattern);
    }
    return writer.take();
}
inline bool decode(const void* bytes, size_t size, Project& project) {
    auto candidate = std::make_unique<Project>();
    Reader reader(bytes, size);
    projectFields(reader, *candidate);
    for (auto& pattern : candidate->patterns) {
        bool used = false;
        reader.one(used);
        if (used)
            reader.one(pattern);
    }
    if (!reader.finished() || !validate(*candidate))
        return false;
    project = *candidate;
    project.enabled = true;
    return true;
}
inline std::vector<uint8_t> encodeTrack(lab::TrigTrack& track) {
    Writer writer;
    writer.one(track);
    return writer.take();
}
inline bool decodeTrack(const void* bytes, size_t size, lab::TrigTrack& track) {
    auto candidate = std::make_unique<lab::TrigTrack>();
    Reader reader(bytes, size);
    reader.one(*candidate);
    if (!reader.finished() || !validateTrack(*candidate, synthTrack))
        return false;
    track = *candidate;
    return true;
}
} // namespace anks::kinetakt
