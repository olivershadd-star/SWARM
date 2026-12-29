#pragma once
#include <JuceHeader.h>
#include "DSP/SwarmEngine.h"
#include "Studio/BounceCapture.h"
#include "Studio/KinetaktCodec.h"
#include "Studio/LoopSync.h"
#include "Studio/MasterDynamics.h"
#include <array>
#include <atomic>
#include <memory>
#include <optional>

class SwarmProcessor;

// Everything around the synth: transport, Kinétakt sequencer, fifteen audio tracks,
// mixer, bounce and song. The audio thread never allocates, opens files or waits.
class Studio final : private juce::Timer
{
public:
    static constexpr int trackCount = 15, synthTrack = 15, previewLane = 15;
    static constexpr int stripCount = 17, masterStrip = 16; // strip 0 = SWARM, 1-15 = tracks
    static constexpr double maximumSeconds = 60.0;

    explicit Studio (SwarmProcessor&);
    ~Studio() override;

    juce::AudioProcessorValueTreeState parameters;
    lab::Engine sequence; // Editable copy of the sequencer, message thread only.
    static juce::String stripId (int strip, const char* field) { return "mix" + juce::String (strip) + "_" + field; }

    // ------------------------------------------------------------ transport
    void play (bool shouldPlay);
    bool isPlaying() const noexcept { return sounding.load (std::memory_order_relaxed); }
    void setArranging (bool song);
    bool isArranging() const { return project().arranging; }
    void seekSong (double steps);
    double getSongSteps() const noexcept { return shownSteps.load (std::memory_order_relaxed); }
    int getPlayingBlock() const noexcept { return shownBlock.load (std::memory_order_relaxed); }
    double getTempo() const noexcept { return shownTempo.load (std::memory_order_relaxed); }

    // ------------------------------------------------------------ loops
    struct Fit
    {
        double beats = 4.0, tempo = 0.0; // tempo 0: unknown
        bool oneShot = false, trimmed = false;
        juce::String source;             // how the tempo was found
    };
    // Reads the tempo in the name, then in the WAV, and otherwise guesses from the project tempo.
    static Fit analyse (const juce::String& name, const juce::StringPairArray& metadata, const anks::Sample&, double projectTempo);
    static double tempoInName (const juce::String& name, bool& certain);

    struct Loop
    {
        juce::String name;
        std::unique_ptr<anks::Sample> full, cut; // cut: without what follows the last whole bar
        juce::MemoryBlock encoded;
        Fit fit;
        double offset = 0.0;
        juce::ValueTree recipe;                  // the sound and steps a bounce was made from
        const anks::Sample* sample() const noexcept { return cut != nullptr ? cut.get() : full.get(); }
    };
    // Each returns an empty string, or a sentence saying what went wrong.
    juce::String loadLoop (int track, const juce::File&);
    juce::String placeLoop (int track, std::unique_ptr<Loop>);
    static std::unique_ptr<Loop> readLoop (const juce::File&, double projectTempo, juce::String& problem);
    void clearLoop (int track);
    int firstFreeTrack() const;
    bool hasLoop (int track) const { return loops[static_cast<size_t> (track)] != nullptr; }
    bool hasRecipe (int track) const { return hasLoop (track) && loops[static_cast<size_t> (track)]->recipe.isValid(); }
    const Loop* getLoop (int track) const { return loops[static_cast<size_t> (track)].get(); }
    juce::String getTrackName (int track) const;
    void setLoopBeats (int track, double beats, bool wholeFile);
    void setLoopFitted (int track, bool fitted);
    bool isLoopFitted (int track) const { return project().edits[static_cast<size_t> (track)].loopSync; }
    void setPlayMode (int track, int mode);
    int getPlayMode (int track) const { return project().playModes[static_cast<size_t> (track)]; }
    unsigned getLoopRevision() const noexcept { return loopRevision; }

    juce::String startPreview (const juce::File&);
    void stopPreview();
    bool isPreviewing() const { return preview != nullptr; }
    const Loop* getPreview() const { return preview.get(); }
    void setPreviewBeats (double beats);
    juce::String placePreview (int track);

    // ------------------------------------------------------------ bounce
    juce::String startBounce (int bars, int destination, bool replace);
    void cancelBounce();
    bool isBouncing() const { return capture.busy(); }
    juce::String getBounceMessage() const;
    std::atomic<bool> muteAfterBounce { true };
    juce::String recall (int track);
    void leaveRecall();
    int getRecalledTrack() const noexcept { return recalled; }
    void service(); // finishes what the audio thread prepared; also called by the timer

    // ------------------------------------------------------------ song
    using Block = anks::kinetakt::Block;
    const anks::kinetakt::Project& project() const { return sequence.modularProject(); }
    const anks::kinetakt::Arrangement& song() const { return project().arrangement; }
    juce::String patternLabel (int pattern) const;
    juce::String patternTitle (int pattern) const;
    void renamePattern (int pattern, const juce::String& text);
    int naturalBars (int pattern) const;
    bool patternUses (int pattern, int track) const;
    bool insertBlock (int pattern, int at, int bars);
    void removeBlock (int index);
    int moveBlock (int from, int before);
    void setBlockBars (int index, int bars);
    int repeatBlock (int index, bool asVariation);
    int makeIndependent (int index);
    void toggleCut (int index, int track);
    bool splitBlock (int index, int barsInFirst);
    void setLoopBlock (int index);
    int getLoopBlock() const { return project().loopBlock; }
    void setLongCurve (int curve, const anks::kinetakt::LongCurve&, bool remember);
    void rememberSong();
    void undoSong();
    bool canUndoSong() const { return ! songHistory.empty(); }
    unsigned getSongRevision() const noexcept { return songRevision; }

    void setKnobTarget (int knob, int target);
    juce::String targetName (int target) const;
    std::array<juce::String, anks::patchFields.size()> fieldNames;

    // Renders the whole song without waiting for real time.
    class Export;
    juce::String startExport (const juce::File&);
    bool isExporting() const;
    float getExportProgress() const;
    void cancelExport();
    juce::String takeExportMessage();

    // ------------------------------------------------------------ state
    juce::ValueTree save();
    bool restore (const juce::ValueTree&);
    void clear();
    bool isEmpty() const;

    // ------------------------------------------------------------ audio thread
    void prepare (double sampleRate);
    struct Clock { double tempo = 120.0; std::optional<double> beat; bool playing = false; };
    Clock beginBlock (int samples, anks::SwarmEngine&);
    const anks::kinetakt::Event* nextEvent (int sample) const noexcept
    {
        return eventRead < eventCount && events[eventRead].offset <= sample ? &events[eventRead] : nullptr;
    }
    bool applyEvent (anks::SwarmEngine&); // true when the sound must be recomputed
    bool drivesSound() const noexcept { return driving; }
    struct Pad { std::optional<float> x, y; };
    Pad readPad() const noexcept;
    template <typename Ranges> void shape (anks::Patch& patch, const Ranges& ranges) const noexcept
    {
        const auto put = [&] (int target, double value)
        {
            if (target >= 0 && target < static_cast<int> (anks::patchFields.size()))
            {
                const auto field = static_cast<size_t> (target);
                patch.*anks::patchFields[field] = static_cast<float> (ranges[field].convertFrom0to1 (juce::jlimit (0.0, 1.0, value)));
            }
        };
        if (songRunning)
            for (const auto& curve : live->arrangement.curves)
                if (curve.active && curve.count > 0)
                    put (curve.target, curve.at (loopPlayer.position() * 4.0));
        for (size_t i = 0; i < knobValues.size(); ++i)
            if (std::isfinite (knobValues[i]))
                put (live->knobTargets[i], knobValues[i]);
    }
    void mix (float& left, float& right) noexcept;
    void endBlock (int samples) noexcept;
    bool takesKeyboard() const noexcept { return keyboardTrack.load (std::memory_order_relaxed) != synthTrack || padMode.load (std::memory_order_relaxed); }
    bool playKeyboard (const juce::MidiMessage&) noexcept;
    void recordKeyboard (const juce::MidiMessage&, int sample) noexcept;

    // Written by the Kinétakt page while it is on screen.
    std::atomic<int> keyboardTrack { synthTrack };
    std::atomic<bool> padMode { false }, liveRecord { false }, recorded { false }, takesControllers { false };
    bool nextController (unsigned& packed) noexcept;

    // Meters, read and cleared by the mixer page.
    std::array<std::array<std::atomic<float>, 2>, stripCount> peaks {};
    std::atomic<float> compression { 0.0f }, limiting { 0.0f };

private:
    void timerCallback() override { service(); }
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
    anks::kinetakt::Project& edit() { return sequence.modularProject(); }
    void publish() { sequence.modularPublish(); }
    void command (int action, int track, double value);
    void feedback (lab::Snapshot&);
    void setParameter (const juce::String& id, float value);
    float value (const juce::String& id) const { return parameters.getRawParameterValue (id)->load(); }
    void songEdited();
    int newVariation (int pattern);
    juce::String finishBounce();
    static void encode (Loop&, bool sixteenBits);
    static std::unique_ptr<anks::Sample> decode (juce::AudioFormatReader&);
    static void trim (Loop&);
    void share (int track); // hands the loop to the audio thread
    void configureTrack (int track, int pattern, bool sharedOnly = false) noexcept;
    void configureTracks (int pattern) noexcept;
    void clearKnobs() noexcept;
    anks::performance::MasterSettings masterSettings() const noexcept;
    void push (const anks::kinetakt::Event&) noexcept;
    double curveLevel (int strip, double fallback) const noexcept;

    SwarmProcessor& owner;

    // Message thread.
    std::array<std::unique_ptr<Loop>, trackCount> loops;
    std::unique_ptr<Loop> preview;
    unsigned loopRevision = 0, songRevision = 0;
    std::vector<anks::kinetakt::Arrangement> songHistory;
    std::array<const anks::Sample*, trackCount> drawnWaves {};
    uint64_t usedRevision = ~uint64_t { 0 };
    std::array<bool, lab::Sequences> usedPatterns {};
    int recalled = -1;
    struct Stash { juce::MemoryBlock sound; std::unique_ptr<lab::TrigTrack> track; int pattern = 0; std::array<int16_t, anks::kinetakt::synthKnobs> knobs {}; bool synthMuted = false, trackMuted = false; } stash;
    juce::ValueTree captureRecipe;
    int captureTrack = -1, captureBars = 4;
    bool captureReplaces = false;
    juce::String bounceMessage;
    std::unique_ptr<Export> exporting;
    juce::String exportMessage;

    // Shared, changed under the callback lock.
    struct Lane { const anks::Sample* sample = nullptr; double beats = 4.0, offset = 0.0; bool oneShot = false; };
    std::array<Lane, trackCount + 1> lanes {};
    bool previewRequested = false;
    anks::performance::BounceCapture capture;

    // Audio thread.
    anks::kinetakt::Exchange exchange;
    const anks::kinetakt::Project* live = nullptr;
    anks::kinetakt::Player player;
    anks::performance::Loops loopPlayer;
    anks::performance::ChannelTone synthTone, masterTone;
    anks::performance::MasterDynamics master;
    std::vector<anks::kinetakt::Event> events = std::vector<anks::kinetakt::Event> (4096);
    int eventCount = 0, eventRead = 0;
    std::array<double, anks::kinetakt::synthKnobs> knobValues {};
    std::array<int, 128> noteOwner {};
    double rate = 48000.0, synthGain = 1.0, synthTarget = 1.0, synthPan = 0.0, synthPanTarget = 0.0, slew = 0.01;
    anks::Stereo synthPeak, masterPeak;
    bool playing = false, driving = false, songRunning = false, synthSilent = false;
    int activePattern = 0;
    unsigned activeCuts = 0;
    double blockBeat = 0.0, blockTempo = 120.0;

    struct Strip
    {
        const std::atomic<float> *level = nullptr, *pan = nullptr, *mute = nullptr, *solo = nullptr, *trim = nullptr,
                                 *bass = nullptr, *mid = nullptr, *high = nullptr, *run = nullptr;
    };
    std::array<Strip, stripCount> strips {};
    struct MasterValues { const std::atomic<float> *comp, *limit, *threshold, *ratio, *attack, *release, *makeup, *mix, *sidechain, *push, *ceiling, *recovery; } masterValues {};

    std::atomic<bool> wantsPlay { false }, sounding { false }, finished { false };
    std::atomic<double> shownSteps { 0.0 }, shownTempo { 120.0 };
    std::atomic<int> shownBlock { -1 }, shownPattern { 0 };
    std::atomic<uint64_t> seenSelection { 0 };
    std::array<std::atomic<int>, 16> heads {};

    // One producer and one consumer each, never blocking.
    template <typename Item, unsigned size> struct Queue
    {
        std::array<Item, size> items {};
        std::atomic<unsigned> written { 0 }, read { 0 };
        bool put (const Item& item) noexcept
        {
            const auto at = written.load (std::memory_order_relaxed);
            if (at - read.load (std::memory_order_acquire) >= size)
                return false;
            items[at % size] = item;
            written.store (at + 1, std::memory_order_release);
            return true;
        }
        bool take (Item& item) noexcept
        {
            const auto at = read.load (std::memory_order_relaxed);
            if (at == written.load (std::memory_order_acquire))
                return false;
            item = items[at % size];
            read.store (at + 1, std::memory_order_release);
            return true;
        }
    };
    Queue<anks::kinetakt::Event, 128> liveNotes;
    struct Hit { int pattern = 0, track = 0, step = 0, note = -1, velocity = 100; };
    Queue<Hit, 128> hits;
    Queue<unsigned, 256> controllers;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Studio)
};
