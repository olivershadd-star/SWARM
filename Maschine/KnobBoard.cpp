// Potards pour la Maschine+ : voir KnobBoard.h.
#include "KnobBoard.h"

namespace board {

Processor::Processor(bool effect, juce::String pluginName)
    : AudioProcessor(effect ? BusesProperties()
                                  .withInput("Input", juce::AudioChannelSet::stereo(), true)
                                  .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                            : BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      isEffect(effect), title(std::move(pluginName)) {}

bool Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto stereo = juce::AudioChannelSet::stereo();
    if (isEffect && layouts.getMainInputChannelSet() != stereo)
        return false;
    return layouts.getMainOutputChannelSet() == stereo;
}

void Processor::add(const Line& line) {
    auto* made = new Knob(line);
    knobs.push_back(made);
    addParameter(made);
}

Knob* Processor::knob(const juce::String& id) const {
    for (auto* each : knobs)
        if (id == each->line.id)
            return each;
    return nullptr;
}

// Les potards sont lus dans l'ordre : le choix de la brique ou du son passe avant ses reglages.
void Processor::sync() {
    for (auto* each : knobs) {
        const float now = each->getValue();
        each->moved = now != each->seen;
        each->seen = now;
        if (each->moved)
            each->line.set(now);
    }
    settled();
    for (auto* each : knobs) {
        const float model = each->line.get();
        const bool changed = std::abs(model - each->shown) > 1e-6f;
        each->shown = model;
        if (each->moved || !changed || each->seen == model)
            continue;
        each->seen = model;
        each->setValueNotifyingHost(model);
    }
}

// La valeur d'abord, puis la trace : si le son tourne deja, il relit au pire la meme valeur.
void Processor::reload() {
    settled();
    for (auto* each : knobs) {
        const float model = each->line.get();
        each->setValueNotifyingHost(model);
        each->seen = model;
        each->shown = model;
    }
}

Processor::Clock Processor::clock() const {
    Clock now;
    if (auto* head = getPlayHead())
        if (const auto at = head->getPosition()) {
            now.tempo = juce::jlimit(20., 400., at->getBpm().orFallback(120.));
            now.quarters = at->getPpqPosition().orFallback(0.);
            now.playing = at->getIsPlaying();
        }
    return now;
}

juce::String plain(const juce::String& accented) {
    static const auto from = juce::String::fromUTF8("éèêëàâäîïôöûüùçÉÈÊÀÂÎÔÛÙÇ’");
    static const juce::String to("eeeeaaaiioouuucEEEAAIOUUC'");
    return accented.replaceCharacters(from, to);
}

} // namespace board
