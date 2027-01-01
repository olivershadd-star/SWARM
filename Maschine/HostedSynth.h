#pragma once
// Un synthe ANKS Labs complet, joue par la Maschine+. La Maschine n'ouvre jamais la fenetre d'un plugin : cette
// enveloppe garde le synthe entier a l'interieur et montre ses reglages sur les potards, huit par page.
// Le changement de son se fait dans le fil audio, a partir de sons prepares d'avance, avec un court fondu.
#include "KnobBoard.h"
#include <memory>

namespace board {

enum class Unit {
    Percent,
    Signed,
    Hz,
    Seconds,
    Ms,
    Semis,
    Cents,
    Db,
    Ratio,
    Count,
    Octaves
};
juce::String shown(Unit, float value);

struct Catalogue {
    struct Family {
        juce::String name;
        std::vector<int> sounds;
    };
    std::vector<juce::String> names;
    std::vector<Family> families;
    void add(const juce::String& family, const juce::String& name);
};

class HostedSynth : public Processor {
public:
    HostedSynth(juce::String pluginName, std::unique_ptr<juce::AudioProcessor>, const Catalogue&);
    void prepareToPlay(double rate, int block) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    int currentSound() const;
    void startWith(int familyIndex, int place); // hors du fil audio

protected:
    using Param = juce::RangedAudioParameter;
    using Words = juce::StringArray;
    virtual void applySound(int index) = 0; // fil audio : ni memoire, ni fichier
    virtual bool accepts(const juce::MidiMessage&) const;

    void addSoundKnobs(); // Famille, puis Son
    void addList(const char* id, const char* name, Words, std::function<int()> get,
                 std::function<void(int)> set);
    void addParam(const char* id, const char* name, Param*, Unit = Unit::Percent);
    void addWords(const char* id, const char* name, Param*, Words);
    // Un potard dont le reglage change selon un autre potard. Sans reglage, il montre un tiret.
    struct Role {
        Param* param = nullptr;
        juce::String label; // vide : le nom du potard suffit
        Unit unit = Unit::Percent;
        std::function<juce::String(float value)> text = {}; // sinon : le choix, ou la valeur dans son unite
    };
    void addMoving(const char* id, const char* name, std::function<const Role&()> which);

    void saveSound(juce::XmlElement&) const;
    void restoreSound(const juce::XmlElement&);

private:
    void forward(const juce::MidiBuffer&);
    int soundsInFamily() const;

    const std::unique_ptr<juce::AudioProcessor> hosted;
    const Catalogue& catalogue;
    juce::MidiBuffer notes;
    std::atomic<int> family{0}, sound{0};
    std::atomic<bool> waiting{false};
    bool rising = false;
};

} // namespace board
