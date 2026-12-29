#pragma once

#include <JuceHeader.h>
#include "DSP/SwarmEngine.h"
#include <optional>

class SwarmProcessor;

// Finds sounds by accident: what is locked stays, the rest moves, and the ear decides.
class Mutator
{
public:
    enum Block { swarmA, swarmB, filter, dirt, metal, curves, envelopes, space, blockCount };
    static constexpr size_t historySize = 8, waveSize = 96;

    struct Trial
    {
        juce::MemoryBlock state;
        std::array<float, waveSize> wave {};
        int number = 0;
        bool kept = false;
    };

    explicit Mutator (SwarmProcessor&);
    void mutate (float force);
    void keep();
    void discard();
    void select (size_t trial);
    void forget() { trials.clear(); active = base = 0; nextNumber = 1; }

    const std::vector<Trial>& getTrials() const noexcept { return trials; }
    size_t getActive() const noexcept { return active; }
    static int blockOf (size_t field) noexcept;

    std::array<bool, blockCount> locked {};
    float force = 0.35f;

private:
    struct Listening { float level = 0.0f; std::array<float, waveSize> wave {}; };
    static Listening listen (const anks::Patch&, const anks::OscillatorLayout&, anks::VoiceRoutes);
    Listening listenToCurrent() const;
    juce::MemoryBlock currentState() const;
    void restore (const juce::MemoryBlock&);
    void changeSound();
    void changeCurves();
    float gaussian();

    SwarmProcessor& processor;
    juce::Random random;
    std::vector<Trial> trials;
    size_t active = 0, base = 0;
    int nextNumber = 1;
};

// Takes the movement of a recorded sound, never the sound itself.
namespace gesture
{
enum class Kind { volume, brightness };

struct Reading
{
    juce::String name;
    float seconds = 1.0f;
    std::vector<float> peaks;                    // For the display
    std::array<float, 2049> volume {}, brightness {};
};

std::optional<Reading> read (const juce::File&);
}
