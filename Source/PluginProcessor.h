#pragma once
#include <JuceHeader.h>
#include "DSP/SwarmEngine.h"
#include "MotionSequencer.h"
#include "Mutator.h"
#include "Studio.h"
#include <array>
#include <atomic>
#include <mutex>

class SwarmProcessor final : public juce::AudioProcessor, private juce::MidiKeyboardState::Listener
{
public:
    SwarmProcessor();
    ~SwarmProcessor() override;

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ANKS SWARM 01"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 32.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "User Patch"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    // The sound alone, without the sequencer, the tracks and the mixer.
    void getSoundState (juce::MemoryBlock&);
    void setSoundState (const void*, int);
    // The whole project: sound, steps, loops, mixer and song in one file.
    bool saveProject (const juce::File&);
    bool loadProject (const juce::File&);
    static juce::File projectFolder();

    static constexpr std::array<const char*, anks::patchFields.size()> patchParameterIds {
        "detuneA", "widthA", "motionA", "detuneB", "widthB", "motionB",
        "mix", "cutoff", "resonance", "drive", "attack", "release", "output",
        "tuneA", "densityA", "shapeA", "tuneB", "densityB", "shapeB",
        "lfoRate", "lfoDepth", "delayMix", "delayTime", "delayFeedback",
        "lfoMix", "lfoShape", "lfoDetune", "lfoWave", "lfoPoly", "velocityShape", "wheelCutoff",
        "centerA", "pulseA", "centerB", "pulseB",
        "decay", "sustain", "voiceFilter", "filterDecay", "filterEnv", "filterMode", "keyTrack",
        "spreadA", "panMotionA", "ampMotionA", "spreadB", "panMotionB", "ampMotionB", "routeDepth1", "routeDepth2",
        "chorusMix", "chorusRate", "chorusDepth", "reverbMix", "reverbDecay", "reverbDamping",
        "lifeA", "lifeB", "filterCharacter", "filterPush",
        "bassSplit", "bassLevel", "driveShape", "driveBite", "driveMix", "driveTone",
        "metalMix", "metalMode", "metalRatio", "metalDecay", "plateMix", "plateSize", "plateDecay",
        "glide", "unison", "unisonDetune", "unisonWidth", "bendRange", "velocityLevel", "soundGain"
    };
    static juce::StringArray voiceBudgetChoices();
    int getVoiceBudget() const noexcept;
    int getActiveVoiceCount() const noexcept { return activeVoiceCount.load (std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState parameters;
    MotionSequencer motion { patchParameterIds };
    const juce::NormalisableRange<double>& getKnobRange (size_t field) const noexcept { return knobRanges[field]; }
    static juce::StringArray factoryPresetNames();
    static size_t fieldIndex (const char* id) noexcept;
    bool loadSound (const juce::File&);
    bool saveSound (const juce::File&);
    juce::String getSoundName() const { return soundName; }
    int getFactoryIndex() const noexcept { return factoryIndex; }
    juce::String getCornerName (int corner) const;

    // Steps back over the last sounds loaded, mutated or recalled.
    void rememberSound();
    void undoSound();
    bool canUndoSound() const noexcept { return ! history.empty(); }
    void restoreSound (const juce::MemoryBlock&);
    void replaceSound (const anks::Patch& live, const std::array<anks::Patch, 4>& corners);
    void scaleVolume (float factor);
    anks::Patch getLivePatch() const noexcept { return readLivePatch(); }
    anks::VoiceRoutes getVoiceRoutes() const noexcept { return readVoiceRoutes(); }
    void auditionSound (int note) noexcept { previewNote.store (note, std::memory_order_relaxed); }
    Mutator mutator { *this };
    void loadFactoryPreset (int index);
    anks::OscillatorLayout getOscillatorLayout() const noexcept;
    void setOscillator (size_t bank, size_t slot, anks::OscillatorEdit) noexcept;
    void captureScene (int sceneIndex);
    void recallScene (int sceneIndex);
    void setSceneParameter (int sceneIndex, const juce::String& id, float value);
    void setMorphParameter (size_t field, float value) noexcept;
    void clearMorphTrims() noexcept;
    anks::Patch getScene (int sceneIndex) const;
    anks::Patch getEffectivePatch() const noexcept;
    juce::MidiKeyboardState auditionKeyboard;
    void setAuditionChord (bool playing) noexcept;
    float getFilterCutoff() const noexcept { return appliedCutoff.load (std::memory_order_relaxed); }
    // Where the morph pad really is, steps and long curves included.
    juce::Point<float> getPlayedPad() const noexcept { return { playedPadX.load (std::memory_order_relaxed), playedPadY.load (std::memory_order_relaxed) }; }
    bool isPadDriven() const noexcept { return padDriven.load (std::memory_order_relaxed); }
    float getOutputPeak() const noexcept { return outputPeak.load (std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeParameterLayout();
    void applyLivePatch (const anks::Patch&, bool leaveMorph = true);
    void setChoice (const char* id, float value);
    juce::String soundName { "Init" };
    int factoryIndex = 0;
    std::array<juce::String, 4> cornerNames;
    std::vector<juce::MemoryBlock> history;
    std::atomic<int> previewNote { -1 };
    int soundingPreview = -1, previewRemaining = 0;
    anks::VoiceRoutes readVoiceRoutes() const noexcept;
    void replaceOscillators (const anks::OscillatorLayout&) noexcept;
    struct AtomicOscillator
    {
        std::atomic<float> semitones { 0.0f }, pan { 0.0f }, gain { 1.0f };
    };
    std::array<std::array<AtomicOscillator, anks::oscillatorsPerSwarm>, 2> oscillatorLayout {};
    anks::Patch readLivePatch() const noexcept;
    anks::Patch readBlendedScenes() const noexcept;
    void applyMorphTrims (anks::Patch&) const noexcept;
    static constexpr auto patchFieldCount = anks::patchFields.size();
    std::array<const std::atomic<float>*, patchFieldCount> liveValues {};
    MotionSequencer::KnobRanges knobRanges;
    std::array<std::atomic<float>, patchFieldCount> morphTrims {};
    const std::atomic<float>* morphEnabled = nullptr;
    const std::atomic<float>* morphX = nullptr;
    const std::atomic<float>* morphY = nullptr;
    const std::atomic<float>* voiceBudget = nullptr;
    std::array<const std::atomic<float>*, 2> routeSources {}, routeDestinations {};
    const std::atomic<float>* oscillatorQuality = nullptr;
    const std::atomic<float>* voiceMode = nullptr;
    struct AtomicScene
    {
        std::array<std::atomic<float>, patchFieldCount> data {};
        std::atomic<unsigned> generation { 0 };
        void store (const anks::Patch& p) noexcept;
        anks::Patch load() const noexcept;
        bool tryLoad (anks::Patch& destination, unsigned* knownGeneration = nullptr) const noexcept;
    };
    std::array<AtomicScene, 4> scenes {};
    mutable std::mutex sceneWriteMutex;
    std::array<anks::Patch, 4> audioScenes {};
    std::array<unsigned, 4> audioGenerations {};
    anks::Patch cachedMorph;
    float lastMorphX = -1.0f, lastMorphY = -1.0f;
    std::atomic<int> activeVoiceCount { 0 };
    std::atomic<bool> auditionChord { false };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<float> appliedCutoff { 9500.0f };
    double samplesPerMeterDecaySecond = 48000.0;
    bool chordPlaying = false;
    static constexpr int firstKey = 48;
    static constexpr int lastKey = 83;
    std::array<std::atomic<float>, lastKey - firstKey + 1> keyboardVelocity {};
    std::array<bool, lastKey - firstKey + 1> keyboardPlaying {};
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float velocity) override;
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override;
    anks::Patch blendAudioScenes (float x, float y) noexcept;
    std::atomic<float> playedPadX { 0.5f }, playedPadY { 0.5f };
    std::atomic<bool> padDriven { false };
    anks::SwarmEngine engine;

public:
    // Held on the heap: a host or a test may place the instrument itself on a small stack.
    std::unique_ptr<Studio> studioStorage = std::make_unique<Studio> (*this);
    Studio& studio = *studioStorage;

private:

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwarmProcessor)
};
