#pragma once
// KINETAKT sequencer data and timing; SWARM remains the only audio renderer.
#include "../../third_party/kinetakt/engine.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace anks::kinetakt {
constexpr int audioTracks = 15, synthTrack = 15;
// Synth-only recall context; audio tracks retain their current scenes and swing.
struct SynthRecall {
    bool enabled = false, fill = false;
    int sceneA = 0, sceneB = 1, swing = 50;
    double crossfader = 0;
    std::array<lab::TrigScene, lab::TrigScenes> scenes{};
};
// --------------------------------------------------------------- arranger
// The song is a list of blocks. A block plays one pattern for a number of bars and can
// silence some tracks. Long curves run over the whole song. Fixed sizes: the audio
// thread reads this structure without allocating.
constexpr int maxBlocks = 256, longCurves = 8, curvePoints = 64, synthKnobs = 8;
constexpr double barSteps = 16;
struct Block {
    int16_t pattern = 0;
    uint16_t bars = 4;
    uint16_t cuts = 0; // one bit per track
};
struct CurvePoint {
    float at = 0, value = .5f; // sixteenths from the start of the song, 0..1
};
struct LongCurve {
    int16_t target = -1;
    bool active = true;
    uint8_t count = 0;
    std::array<CurvePoint, curvePoints> points{};
    double at(double position) const {
        if (count == 0)
            return 0;
        if (position <= points[0].at)
            return points[0].value;
        for (size_t i = 1; i < count; ++i)
            if (position < points[i].at) {
                const auto &a = points[i - 1], &b = points[i];
                return a.value + (b.value - a.value) * (position - a.at) / std::max(1e-6, double(b.at - a.at));
            }
        return points[count - size_t(1)].value;
    }
};
struct Arrangement {
    std::array<Block, maxBlocks> blocks{};
    int count = 0;
    std::array<LongCurve, longCurves> curves{};
    double start(int index) const {
        double at = 0;
        for (int i = 0; i < std::min(index, count); ++i)
            at += blocks[size_t(i)].bars * barSteps;
        return at;
    }
    double length() const { return start(count); }
    int blockAt(double position, double& blockStart) const {
        blockStart = 0;
        for (int i = 0; i < count; ++i) {
            const double next = blockStart + blocks[size_t(i)].bars * barSteps;
            if (position < next - 1e-6)
                return i;
            blockStart = next;
        }
        return -1;
    }
};
struct PatternName {
    std::array<char, 24> text{};
    int8_t parent = -1; // for a variation: the pattern it was copied from
};
// What a synth knob, a long curve can drive: 0.. = field of the SWARM patch, or one of these.
constexpr int targetPadX = 1000, targetPadY = 1001, targetLevel = 2000, targetMaster = 2016;

struct Project {
    Arrangement arrangement;
    bool arranging = false;
    double startAt = 0; // sixteenths, where playback of the song begins
    int loopBlock = -1;
    uint64_t seek = 0;
    std::array<PatternName, lab::Sequences> names{};
    std::array<int16_t, synthKnobs> knobTargets{};
    // How each audio track plays: 0 automatic, 1 always running, 2 restarted by the steps, 3 held by the steps.
    std::array<uint8_t, audioTracks> playModes{};
    SynthRecall synthRecall;
    std::array<lab::TrigPattern, lab::Sequences> patterns{};
    std::array<lab::PadEdit, lab::TrigTracks> edits{};
    std::array<bool, lab::TrigTracks> mute{}, solo{};
    std::array<lab::SongStep, lab::MaxSongSteps> song{};
    int sequence = 0, queued = -1, songLength = 0;
    bool songPlaying = false, fill = false, enabled = false;
    double crossfader = 0;
    uint64_t selection = 0, revision = 0;
    Project() {
        for (auto& pattern : patterns)
            pattern.tracks[synthTrack].type = lab::TrigTrackType::Midi;
        for (auto& pattern : patterns)
            pattern.tracks[synthTrack].defaultNote = 48;
        knobTargets.fill(-1);
    }
};
// One message-thread producer, one audio-thread consumer. No shared mutable slot.
class Exchange {
    // On the heap: three projects weigh several megabytes, more than a Windows stack holds.
    std::unique_ptr<std::array<Project, 3>> storage = std::make_unique<std::array<Project, 3>>();
    std::array<Project, 3>& slots = *storage;
    std::atomic<int> middle{1};
    int back = 2, front = 0;
public:
    void publish(const Project& project) {
        slots[size_t(back)] = project;
        back = middle.exchange(back | 4, std::memory_order_acq_rel) & 3;
    }
    const Project& read() {
        if (middle.load(std::memory_order_acquire) & 4)
            front = middle.exchange(front, std::memory_order_acq_rel) & 3;
        return slots[size_t(front)];
    }
};
enum class Kind { Stop, Off, Parameter, On };
struct Event {
    int offset = 0, track = 0, note = 60, velocity = 0, origin = 0, parameter = -1;
    double value = 0, beat = 0; // beat: shared clock when a pattern starts
    uint64_t serial = 0;
    Kind kind = Kind::Off;
};
class Player {
    struct Pending {
        double at = 0;
        uint64_t order = 0;
        Event event;
    };
    struct Later {
        bool operator()(const Pending& a, const Pending& b) const {
            if (a.at != b.at)
                return a.at > b.at;
            if (a.event.kind != b.event.kind)
                return a.event.kind > b.event.kind;
            return a.order > b.order;
        }
    };
    struct Slide {
        double from = 0, to = 0, begin = 0, end = 0;
        bool active = false;
    };
    struct TrackState {
        std::array<double, lab::TrigParamCount> values{};
        std::array<bool, lab::TrigParamCount> locked{};
        std::array<Slide, lab::TrigParamCount> slides{};
        double lfoStart = 0;
        int step = -1;
        bool previousCondition = false;
    };
    std::vector<Pending> pending = std::vector<Pending>(8192);
    std::array<TrackState, lab::TrigTracks> tracks{};
    size_t pendingCount = 0;
    uint64_t order = 0, observedSelection = 0, observedRevision = 0;
    double position = 0, origin = 0, boundary = 16, controlsAt = 0;
    int sequence = 0, consumedQueue = -1, token = 0, songPosition = -1, songRepeat = 0;
    uint32_t randomState = 0x7f4a7c15u;
    bool running = false, wasSong = false, arranging = false;
    int blockIndex = -1;
    double songBase = 0; // song position minus transport position
    uint64_t observedSeek = 0;
    uint16_t cuts(const Project& p) const {
        return arranging && blockIndex >= 0 && blockIndex < p.arrangement.count
                   ? p.arrangement.blocks[size_t(blockIndex)].cuts : uint16_t(0);
    }
    double random() {
        randomState ^= randomState << 13;
        randomState ^= randomState >> 17;
        randomState ^= randomState << 5;
        return randomState / 4294967296.;
    }
    void push(double at, Event event) {
        if (pendingCount == pending.size()) {
            overflow = true;
            return;
        }
        event.serial = ++order;
        pending[pendingCount++] = {at, order, event};
        std::push_heap(pending.begin(), pending.begin() + pendingCount, Later{});
    }
    bool condition(const lab::TrigStep& st, int track, int loop, bool fill) {
        const bool pre = tracks[size_t(track)].previousCondition;
        const bool nei = tracks[size_t((track + 15) % 16)].previousCondition;
        int a = 0, b = 0;
        switch (st.condition) {
        case lab::TrigCondFill: return fill;
        case lab::TrigCondNotFill: return !fill;
        case lab::TrigCondPre: return pre;
        case lab::TrigCondNotPre: return !pre;
        case lab::TrigCondNei: return nei;
        case lab::TrigCondNotNei: return !nei;
        case lab::TrigCondFirst: return loop == 0;
        case lab::TrigCondNotFirst: return loop != 0;
        default: break;
        }
        return !lab::trigConditionCycle(st.condition, a, b) || loop % b == a - 1;
    }
    void locks(const lab::TrigTrack& tr, const lab::TrigStep& st, int t, int index, double at) {
        auto& state = tracks[size_t(t)];
        for (auto& slide : state.slides)
            slide.active = false;
        for (int i = 0; i < std::min(int(st.lockCount), lab::TrigLocksPerStep); ++i) {
            const int param = st.locks[size_t(i)].param;
            if (param >= lab::TrigParamCount)
                continue;
            state.values[size_t(param)] = st.locks[size_t(i)].value / 1000.;
            state.locked[size_t(param)] = true;
            if (st.slide && (t == synthTrack
                || (param != lab::TrigPitch && param != lab::TrigStart && param != lab::TrigEnd)))
                beginSlide(tr, t, index, param, at);
        }
        if (tr.lfo.mode != lab::LfoFree && st.trig)
            state.lfoStart = at;
    }
    void beginSlide(const lab::TrigTrack& tr, int t, int index, int param, double at) {
        const int length = std::clamp(int(tr.length), 1, 64);
        for (int n = 1; n <= length; ++n) {
            const auto& next = tr.steps[size_t((index + n) % length)];
            const int found = next.findLock(param);
            if (found < 0)
                continue;
            auto& state = tracks[size_t(t)];
            state.slides[size_t(param)] = {state.values[size_t(param)],
                                          next.locks[size_t(found)].value / 1000.,
                                          at, at + n / lab::trigSpeedFactor(tr.speed), true};
            break;
        }
    }
    double value(const Project& p, int t, int param, double at) {
        const auto& pat = p.patterns[size_t(sequence)];
        const auto& tr = pat.tracks[size_t(t)];
        auto& state = tracks[size_t(t)];
        double v = state.locked[size_t(param)] ? state.values[size_t(param)]
                                              : lab::trigTrackBase(p.edits[size_t(t)], tr, param);
        const auto& slide = state.slides[size_t(param)];
        if (slide.active)
            v = slide.from + (slide.to - slide.from) * std::clamp((at - slide.begin)
                                                               / (slide.end - slide.begin), 0., 1.);
        v = sceneValue(p, t, param, v);
        if (tr.lfo.destination == param)
            v += lfoValue(tr, state, at) * tr.lfo.depth / 100.;
        return std::clamp(v, 0., 1.);
    }
    double sceneValue(const Project& p, int t, int param, double base) const {
        const auto& pat = p.patterns[size_t(sequence)];
        const bool recalled = t == synthTrack && p.synthRecall.enabled;
        const auto& scenes = recalled ? p.synthRecall.scenes : pat.scenes;
        const int sa = recalled ? p.synthRecall.sceneA : pat.sceneA;
        const int sb = recalled ? p.synthRecall.sceneB : pat.sceneB;
        const auto& a = scenes[size_t(std::clamp(sa, 0, 15))];
        const auto& b = scenes[size_t(std::clamp(sb, 0, 15))];
        int ia = a.find(t, param), ib = b.find(t, param);
        double va = ia < 0 ? base : a.locks[size_t(ia)].value / 1000.;
        double vb = ib < 0 ? base : b.locks[size_t(ib)].value / 1000.;
        return va + (vb - va) * std::clamp(recalled ? p.synthRecall.crossfader : p.crossfader, 0., 1.);
    }
    static double lfoValue(const lab::TrigTrack& tr, const TrackState& state, double at) {
        const double cycles = (at - state.lfoStart) * lab::trigSpeedFactor(tr.speed)
                              / lab::trigLfoCycleSteps(tr.lfo.speed);
        if (tr.lfo.mode == lab::LfoOneShot && cycles >= 1)
            return 0;
        const double phase = cycles - std::floor(cycles);
        switch (tr.lfo.wave) {
        case lab::LfoTriangle: return 1 - 4 * std::abs(phase - .5);
        case lab::LfoSawUp: return phase * 2 - 1;
        case lab::LfoSawDown: return 1 - phase * 2;
        case lab::LfoSquare: return phase < .5 ? 1 : -1;
        case lab::LfoRandom: return std::sin(std::floor(cycles) * 127.1 + 311.7) * .97;
        default: return std::sin(phase * 6.283185307179586);
        }
    }
    void parameters(const Project& p, int t, double at) {
        static constexpr int audio[] = {lab::TrigPitch, lab::TrigStart, lab::TrigEnd, lab::TrigAttack,
            lab::TrigDecay, lab::TrigSustain, lab::TrigRelease, lab::TrigLevel, lab::TrigPan};
        if (t == synthTrack) {
            for (int i = 0; i < 8; ++i)
                if (p.patterns[size_t(sequence)].tracks[size_t(t)].ccValue[size_t(i)] >= 0
                    || tracks[size_t(t)].locked[size_t(lab::TrigCcFirst + i)]
                    || p.patterns[size_t(sequence)].tracks[size_t(t)].lfo.destination == lab::TrigCcFirst + i
                    || hasScene(p, t, lab::TrigCcFirst + i))
                    parameter(p, t, lab::TrigCcFirst + i, at);
        } else
            for (int param : audio)
                parameter(p, t, param, at);
    }
    bool hasScene(const Project& p, int t, int param) const {
        const auto& pat = p.patterns[size_t(sequence)];
        const bool recalled = t == synthTrack && p.synthRecall.enabled;
        const auto& scenes = recalled ? p.synthRecall.scenes : pat.scenes;
        const int a = recalled ? p.synthRecall.sceneA : pat.sceneA;
        const int b = recalled ? p.synthRecall.sceneB : pat.sceneB;
        return scenes[size_t(std::clamp(a, 0, 15))].find(t, param) >= 0
               || scenes[size_t(std::clamp(b, 0, 15))].find(t, param) >= 0;
    }
    void parameter(const Project& p, int t, int param, double at) {
        Event e;
        e.kind = Kind::Parameter;
        e.track = t;
        e.parameter = param;
        e.value = value(p, t, param, at);
        push(at, e);
    }
    void notes(const Project& p, int t, const lab::TrigStep& st, double at, double sr, double bpm, int root) {
        const auto& tr = p.patterns[size_t(sequence)].tracks[size_t(t)];
        const double step = 1 / lab::trigSpeedFactor(tr.speed);
        const int note = st.note < 0 ? (t == synthTrack && root >= 0 ? root : tr.defaultNote) : st.note;
        std::array<int, 16> chord{{note}};
        int count = 1;
        if (t == synthTrack)
            for (int n = 0; n < 3; ++n) {
                bool on = false;
                const int offset = lab::trigChordOffset(value(p, t, lab::TrigNote2 + n, at), on);
                if (on)
                    chord[size_t(count++)] = std::clamp(note + offset, 0, 127);
            }
        if (tr.arpMode && t == synthTrack)
            arpeggio(tr, st, chord, count, t, at, step);
        else
            for (int r = 0; r < std::clamp(int(st.retrig), 1, 8); ++r)
                for (int n = 0; n < count; ++n) {
                    const double sub = step / std::clamp(int(st.retrig), 1, 8);
                    const double gate = st.retrig > 1 ? sub * .75
                        : std::max(1. / sr * bpm / 15., st.length * step - 64. / sr * bpm / 15.);
                    notePair(t, chord[size_t(n)], st.velocity, at + r * sub, gate);
                }
    }
    void arpeggio(const lab::TrigTrack& tr, const lab::TrigStep& st, std::array<int, 16> chord,
                  int count, int t, double at, double step) {
        const int base = count;
        for (int octave = 1; octave < std::clamp(int(tr.arpOctaves), 1, 4); ++octave)
            for (int i = 0; i < base; ++i)
                chord[size_t(count++)] = std::clamp(chord[size_t(i)] + octave * 12, 0, 127);
        if (tr.arpMode != 5)
            std::sort(chord.begin(), chord.begin() + count);
        const double delta = lab::arpSpeedSteps(tr.arpSpeed) * step;
        for (int n = 0; n * delta < st.length * step && n < 1024; ++n) {
            int index = n % count;
            if (tr.arpMode == 2)
                index = count - 1 - index;
            if (tr.arpMode == 3 && count > 1) {
                index = n % (count * 2 - 2);
                index = index < count ? index : count * 2 - 2 - index;
            }
            if (tr.arpMode == 4)
                index = std::min(count - 1, int(random() * count));
            notePair(t, chord[size_t(index)], st.velocity, at + n * delta,
                     delta * std::clamp(int(tr.arpGate), 5, 100) / 100.);
        }
    }
    void notePair(int t, int note, int velocity, double at, double gate) {
        if (pendingCount + 2 > pending.size()) {
            overflow = true;
            return;
        }
        token = token >= 1000000000 ? 1 : token + 1;
        Event on;
        on.kind = Kind::On;
        on.track = t;
        on.note = std::clamp(note, 0, 127);
        on.velocity = std::clamp(velocity, 1, 127);
        on.origin = token;
        push(at, on);
        on.kind = Kind::Off;
        push(at + gate, on);
    }
    struct Trigger {
        double at;
        int track, index, loop;
    };
    void schedule(const Project& p, double from, double to, double sr, double bpm, int root) {
        std::array<Trigger, 512> triggers{};
        size_t count = 0;
        const auto& pat = p.patterns[size_t(sequence)];
        bool solo = false;
        for (bool b : p.solo)
            solo |= b;
        for (int t = 0; t < 16; ++t)
            collect(pat, t, from, to, triggers, count,
                    t == synthTrack && p.synthRecall.enabled ? p.synthRecall.swing : pat.swing);
        std::sort(triggers.begin(), triggers.begin() + count, [](const auto& a, const auto& b) {
            return a.at == b.at ? a.track < b.track : a.at < b.at;
        });
        for (size_t i = 0; i < count; ++i) {
            const auto& hit = triggers[i];
            scheduleControls(p, from, hit.at, bpm / (15 * sr));
            fire(p, hit.track, pat.tracks[size_t(hit.track)].steps[size_t(hit.index)], hit.index,
                 hit.loop, hit.at, sr, bpm, root,
                 (hit.track == synthTrack && p.synthRecall.enabled)
                     || (!p.mute[size_t(hit.track)] && (!solo || p.solo[size_t(hit.track)])
                         && !(cuts(p) >> hit.track & 1)));
        }
        scheduleControls(p, from, to, bpm / (15 * sr));
    }
    void collect(const lab::TrigPattern& pat, int t, double from, double to,
                 std::array<Trigger, 512>& list, size_t& count, int swing) {
        const auto& tr = pat.tracks[size_t(t)];
        const double speed = lab::trigSpeedFactor(tr.speed);
        const int length = std::clamp(int(tr.length), 1, 64);
        const double a = (from - origin) * speed, b = (to - origin) * speed;
        for (int64_t k = std::max(int64_t(0), int64_t(std::floor(a)) - 1);
             k <= int64_t(std::ceil(b)) + 1; ++k) {
            const auto& st = tr.steps[size_t(k % length)];
            const double local = double(k) + std::clamp(int(st.micro), -23, 23) / 24.
                + (k % 2 ? (std::clamp(swing, 50, 80) - 50) / 50. : 0);
            if (local < a - 1e-9 || local >= b - 1e-9 || local < 0 || st.empty())
                continue;
            if (count < list.size())
                list[count++] = {origin + local / speed, t, int(k % length), int(k / length)};
            else
                overflow = true;
        }
    }
    void fire(const Project& p, int t, const lab::TrigStep& st, int index, int loop, double at,
              double sr, double bpm, int root, bool audible) {
        auto& state = tracks[size_t(t)];
        state.step = index;
        if (st.trig) {
            const bool fill = t == synthTrack && p.synthRecall.enabled ? p.synthRecall.fill : p.fill;
            const bool pass = condition(st, t, loop, fill)
                && random() * 100 < std::clamp(int(st.probability), 0, 100);
            if (st.condition != lab::TrigCondNone || st.probability < 100)
                state.previousCondition = pass;
            if (!pass || !audible)
                return;
        }
        locks(p.patterns[size_t(sequence)].tracks[size_t(t)], st, t, index, at);
        parameters(p, t, at);
        if (st.trig)
            notes(p, t, st, at, sr, bpm, root);
    }
    // Enters a block of the song, possibly in its middle.
    void enterBlock(const Project& p, int index, double at, double offset) {
        blockIndex = index;
        const auto& block = p.arrangement.blocks[size_t(index)];
        songBase = p.arrangement.start(index) + offset - at;
        changePattern(p, block.pattern, at, offset);
        boundary = at - offset + block.bars * barSteps;
    }
    bool enterSong(const Project& p, double at, double songPosition) {
        double start = 0;
        const int index = p.arrangement.blockAt(std::max(0., songPosition), start);
        if (index < 0) {
            songFinished = true;
            return false;
        }
        enterBlock(p, index, at, std::max(0., songPosition) - start);
        return true;
    }
    void changePattern(const Project& p, int next, double at, double offset = 0) {
        sequence = std::clamp(next, 0, lab::Sequences - 1);
        Event reset;
        reset.kind = Kind::Parameter;
        reset.track = synthTrack;
        reset.note = sequence;
        reset.velocity = cuts(p);
        reset.beat = (at + songBase) * .25;
        push(at, reset);
        origin = at - offset;
        tracks = {};
        for (auto& state : tracks)
            state.step = -1;
        boundary = at + std::max(1, p.patterns[size_t(sequence)].masterLength);
        if (p.patterns[size_t(sequence)].masterLength == 0)
            boundary = at + 16;
        for (int t = 0; t < 16; ++t)
            parameters(p, t, at);
    }
    void nextBoundary(const Project& p) {
        if (arranging) {
            const int next = p.loopBlock == blockIndex && !following ? blockIndex : blockIndex + 1;
            if (next >= p.arrangement.count)
                songFinished = true;
            else
                enterBlock(p, next, boundary, 0);
            return;
        }
        int next = sequence;
        if (p.songPlaying && p.songLength > 0) {
            if (++songRepeat >= std::max(1, p.song[size_t(songPosition)].repeats)) {
                songRepeat = 0;
                ++songPosition;
            }
            if (songPosition >= p.songLength) {
                songFinished = true;
                return;
            }
            next = p.song[size_t(songPosition)].sequence;
        } else if (p.queued != consumedQueue && p.queued >= 0) {
            next = consumedQueue = p.queued;
        }
        if (next != sequence || p.songPlaying || p.patterns[size_t(sequence)].masterLength > 0)
            changePattern(p, next, boundary);
        else
            boundary += 16;
    }
    template <class Sink> void drain(double from, double to, double delta, int base, Sink& sink) {
        while (pendingCount && pending[0].at < to - 1e-9) {
            std::pop_heap(pending.begin(), pending.begin() + pendingCount, Later{});
            auto item = pending[--pendingCount];
            item.event.offset = base + std::max(0, int(std::ceil((item.at - from) / delta - 1e-7)));
            sink(item.event);
        }
    }
public:
    bool overflow = false, songFinished = false;
    double playPosition() const { return position * .25; }
    bool isArranging() const { return arranging; }
    int currentBlock() const { return arranging ? blockIndex : -1; }
    uint16_t currentCuts(const Project& p) const { return running ? cuts(p) : uint16_t(0); }
    double songSteps() const { return position + songBase; }
    // Beat shared by the free loops, the curves and the bounce.
    double beat() const { return (arranging ? songSteps() : position) * .25; }
    int currentSequence() const { return sequence; }
    int currentSongPosition() const { return songPosition; }
    int currentStep(int t) const { return tracks[size_t(t)].step; }
    int playhead(const Project& p, int t) const {
        if (!running)
            return -1;
        const auto& tr = p.patterns[size_t(sequence)].tracks[size_t(t)];
        const double local = std::max(0., (position - origin) * lab::trigSpeedFactor(tr.speed));
        return int(std::floor(local + 1e-8)) % std::clamp(int(tr.length), 1, 64);
    }
    int recordStep(const Project& p, int t, double beat) const {
        const auto& tr = p.patterns[size_t(sequence)].tracks[size_t(t)];
        const double local = std::max(0., (beat * 4 - origin) * lab::trigSpeedFactor(tr.speed));
        return int(std::lround(local)) % std::clamp(int(tr.length), 1, 64);
    }
    void reset() {
        pendingCount = 0;
        position = origin = controlsAt = 0;
        boundary = 16;
        tracks = {};
        running = wasSong = overflow = songFinished = arranging = false;
        blockIndex = -1;
        songBase = 0;
    }
    template <class Sink> void stop(Sink& sink) {
        Event e;
        e.kind = Kind::Stop;
        sink(e);
        reset();
    }
    template <class Sink>
    // host: position of the host in sixteenths at the start of the block, when SWARM follows it.
    void process(const Project& p, int samples, double sr, double bpm, bool play, int root, Sink&& sink,
                 const double* host = nullptr) {
        if (samples <= 0)
            return;
        if (!p.enabled || !play) {
            if (running)
                stop(sink);
            songFinished = false;
            return;
        }
        if (songFinished && host != nullptr && p.arranging && *host < p.arrangement.length() - 1) {
            songFinished = running = false; // the host went back inside the song
            pendingCount = 0;
        }
        if (songFinished)
            return;
        double delta = std::clamp(bpm, 20., 400.) / (15 * std::max(8000., sr));
        following = host != nullptr;
        const bool song = p.arranging && p.arrangement.count > 0;
        const bool jump = running && host != nullptr && std::abs(*host - (arranging ? songSteps() : position)) > .25;
        if (running && (jump || song != arranging || (song ? p.seek != observedSeek : p.selection != observedSelection))) {
            Event e;
            e.kind = Kind::Stop;
            sink(e);
            if (jump || song != arranging) {
                running = false;
                pendingCount = 0;
            }
        }
        arranging = song;
        start(p, host);
        if (songFinished) {
            Event e;
            e.kind = Kind::Stop;
            sink(e);
            return;
        }
        if (host != nullptr) // absorbs the rounding of the host position
            delta = std::max(0., *host - (arranging ? songSteps() : position) + samples * delta) / samples;
        if (delta <= 0)
            return;
        if (p.revision != observedRevision) {
            observedRevision = p.revision;
            if (arranging) { // the song was edited while it plays
                if (blockIndex >= p.arrangement.count) {
                    songFinished = true;
                    Event e;
                    e.kind = Kind::Stop;
                    sink(e);
                    return;
                }
                const auto& block = p.arrangement.blocks[size_t(blockIndex)];
                songBase = p.arrangement.start(blockIndex) - origin;
                if (block.pattern != sequence)
                    changePattern(p, block.pattern, position, position - origin);
                boundary = std::max(position + .001, origin + block.bars * barSteps);
            }
            for (int t = 0; t < 16; ++t)
                parameters(p, t, position);
        }
        advance(p, samples, sr, bpm, root, delta, sink);
    }
    template <class Sink>
    void advance(const Project& p, int samples, double sr, double bpm, int root, double delta, Sink& sink) {
        const double end = position + samples * delta;
        double at = position;
        while (at < end - 1e-9) {
            const double to = std::min(end, boundary);
            schedule(p, at, to, sr, bpm, root);
            drain(at, to, delta, std::max(0, int(std::lround((at - position) / delta))), sink);
            at = to;
            if (at >= boundary - 1e-9) {
                nextBoundary(p);
                if (songFinished) {
                    Event e;
                    e.kind = Kind::Stop;
                    e.offset = std::clamp(int(std::lround((at - position) / delta)), 0, samples - 1);
                    sink(e);
                    pendingCount = 0;
                    break;
                }
            }
        }
        position = end;
        if (overflow) {
            Event e;
            e.kind = Kind::Stop;
            e.offset = samples - 1;
            sink(e);
            pendingCount = 0;
            songFinished = true;
        }
    }
    bool following = false;
    void start(const Project& p, const double* host) {
        if (arranging) {
            if (!running || p.seek != observedSeek) {
                observedSeek = p.seek;
                observedSelection = p.selection;
                pendingCount = 0;
                if (!running)
                    position = host != nullptr ? *host : 0;
                controlsAt = position;
                songFinished = false;
                if (enterSong(p, position, host != nullptr ? *host : p.startAt))
                    running = true;
            }
            wasSong = false;
            return;
        }
        blockIndex = -1;
        songBase = 0;
        if (!running && host != nullptr) {
            observedSelection = p.selection;
            pendingCount = 0;
            const int length = p.patterns[size_t(std::clamp(p.sequence, 0, lab::Sequences - 1))].masterLength;
            const double cycle = length > 0 ? length : 16;
            position = controlsAt = std::max(0., *host);
            changePattern(p, p.sequence, position, length > 0 ? std::fmod(position, cycle) : position);
            boundary = (std::floor(position / cycle + 1e-9) + 1) * cycle;
            running = true;
            songFinished = false;
        }
        if (!running || p.selection != observedSelection) {
            observedSelection = p.selection;
            pendingCount = 0;
            changePattern(p, p.sequence, running ? position : 0);
            if (!running)
                position = controlsAt = 0;
            running = true;
            songFinished = false;
        }
        if (p.songPlaying && !wasSong) {
            songPosition = songRepeat = 0;
            changePattern(p, p.song[0].sequence, position);
        }
        wasSong = p.songPlaying;
        if (p.queued < 0)
            consumedQueue = -1;
    }
    void scheduleControls(const Project& p, double from, double to, double delta) {
        controlsAt = std::max(controlsAt, from);
        while (controlsAt < to - 1e-9) {
            for (int t = 0; t < 16; ++t) {
                const auto& tr = p.patterns[size_t(sequence)].tracks[size_t(t)];
                bool active = tr.lfo.destination != lab::TrigLfoNone && tr.lfo.depth != 0;
                for (const auto& slide : tracks[size_t(t)].slides)
                    active |= slide.active;
                if (active)
                    parameters(p, t, controlsAt);
            }
            controlsAt += 64 * delta;
        }
    }
};
} // namespace anks::kinetakt
