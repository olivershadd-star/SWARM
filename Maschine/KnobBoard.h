#pragma once
// Potards pour la Maschine+, repris de MODULAR 1.17.6 (ANKS Labs, AGPL-3.0). La Maschine retient le nom des
// potards une fois pour toutes. Un potard peut pourtant changer de role (autre brique, autre couche, autre
// effet) : son vrai nom s'affiche alors devant sa valeur.
#include <atomic>
#include <functional>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>

namespace board {

// Un potard : lire et ecrire son reglage (0 a 1), et l'afficher. steps = nombre de crans, 0 = continu.
struct Line {
    const char* id;
    const char* name;
    int steps;
    std::function<float()> get;
    std::function<void(float)> set;
    std::function<juce::String(float)> text;
};

class Knob final : public juce::HostedAudioProcessorParameter {
public:
    explicit Knob(const Line& l)
        : line(l), seen(l.get()), shown(seen.load()), start(seen.load()), value(start) {}
    juce::String getParameterID() const override { return line.id; }
    float getValue() const override { return value.load(); }
    void setValue(float v) override { value.store(juce::jlimit(0.f, 1.f, v)); }
    float getDefaultValue() const override { return start; }
    juce::String getName(int length) const override { return juce::String(line.name).substring(0, length); }
    juce::String getLabel() const override { return {}; }
    juce::String getText(float v, int length) const override {
        const auto text = line.text(juce::jlimit(0.f, 1.f, v));
        return length > 0 ? text.substring(0, length) : text;
    }
    float getValueForText(const juce::String& text) const override { return text.getFloatValue(); }
    bool isDiscrete() const override { return line.steps > 1; }
    int getNumSteps() const override {
        return line.steps > 1 ? line.steps : juce::AudioProcessor::getDefaultNumParameterSteps();
    }
    const Line line;
    // Derniere valeur lue, dernier reglage montre : un ecart dit qui a bouge, le potard ou le reglage.
    std::atomic<float> seen, shown;
    bool moved = false;

private:
    const float start;
    std::atomic<float> value;
};

class Processor : public juce::AudioProcessor {
public:
    Processor(bool effect, juce::String pluginName);
    const juce::String getName() const override { return title; }
    bool acceptsMidi() const override { return !isEffect; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Depart"; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void releaseResources() override {}
    Knob* knob(const juce::String& id) const;

protected:
    struct Clock {
        double tempo = 120, quarters = 0;
        bool playing = true;
    };
    void add(const Line&);
    void sync();              // debut de bloc : potards tournes -> reglages, puis reglages changes -> potards
    void reload();            // apres le rechargement d'un projet
    virtual void settled() {} // les potards tournes sont appliques, on va relire les reglages
    Clock clock() const;

private:
    const bool isEffect;
    const juce::String title;
    std::vector<Knob*> knobs;
};

// Affichage court : la case d'un potard est etroite sur l'ecran de la Maschine.
juce::String plain(const juce::String& accented);
inline float place(int index, int count) {
    return count > 1 ? float(juce::jlimit(0, count - 1, index)) / float(count - 1) : 0.f;
}
inline int choice(float v, int count) {
    return count > 1 ? juce::jlimit(0, count - 1, juce::roundToInt(v * float(count - 1))) : 0;
}

} // namespace board
