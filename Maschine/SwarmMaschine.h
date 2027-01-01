#pragma once
// SWARM pour la Maschine+ (0.15.1) : le synthe complet, ses 41 sons, son pad et ses reglages sur les potards.
// Kinetakt, le bounce, le mixage et l'arrangement restent sous Windows : la Maschine fait deja ce travail.
#include "HostedSynth.h"
#include "PluginProcessor.h"
#include <array>
#include <optional>

namespace swarm {

// Un son d'usine, prepare d'avance : le charger ne fait que recopier des valeurs.
struct Sound {
    anks::Patch live;
    std::array<anks::Patch, 4> corners;
    anks::OscillatorLayout layout{};
    std::vector<float> choices; // dans l'ordre de choiceIds
    // Courbes : la commune, puis celles des coins du pad quand elles existent.
    std::array<std::array<std::optional<MotionSequencer::Lane>, MotionSequencer::laneCount>,
               MotionSequencer::scopeCount>
        lanes;
};

struct Bank {
    board::Catalogue catalogue;
    std::vector<Sound> sounds;
    static const Bank& shared();
};

class Processor final : public board::HostedSynth {
public:
    explicit Processor(std::unique_ptr<SwarmProcessor> = std::make_unique<SwarmProcessor>());
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    SwarmProcessor& inside() { return synth; }

private:
    using Unit = board::Unit;
    void applySound(int index) override;
    bool accepts(const juce::MidiMessage&) const override;
    void settled() override;
    Param* find(const char* id) const;
    bool padOn() const { return morph->load() >= .5f; }
    // Un reglage du son : il suit le pad quand le pad est actif.
    void dial(const char* id, const char* name, Unit unit = Unit::Percent);
    void list(const char* id, const char* name, juce::StringArray words);
    void addPadKnob(const char* id, const char* name);
    void addSoundPage();
    void addSwarmPages();
    void addFilterPages();
    void addDirtPages();
    void addPlayPages();

    SwarmProcessor& synth;
    std::atomic<float>* morph = nullptr;
    anks::Patch heard; // le son tel que le pad le donne, relu une fois par bloc
};

} // namespace swarm
