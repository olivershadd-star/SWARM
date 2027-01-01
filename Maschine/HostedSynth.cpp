// Le synthe complet derriere les potards de la Maschine+ : voir HostedSynth.h.
#include "HostedSynth.h"

namespace board {
namespace {
juce::String number(float v, int decimals) {
    return decimals > 0 ? juce::String(v, decimals) : juce::String(juce::roundToInt(v));
}
juce::String sign(const juce::String& text, float v, float least) {
    return v > least ? "+" + text : text;
}
juce::String milliseconds(float ms) {
    return ms < 1000.f ? number(ms, ms < 10.f ? 1 : 0) + "ms" : number(ms / 1000.f, 2) + "s";
}
} // namespace

juce::String shown(Unit unit, float v) {
    switch (unit) {
        case Unit::Percent:
            return number(v * 100.f, 0) + "%";
        case Unit::Signed:
            return sign(number(v * 100.f, 0) + "%", v, .005f);
        case Unit::Hz:
            return v >= 1000.f ? number(v / 1000.f, 1) + "kHz" : number(v, v < 20.f ? 2 : 0) + "Hz";
        case Unit::Seconds:
            return milliseconds(v * 1000.f);
        case Unit::Ms:
            return milliseconds(v);
        case Unit::Semis:
            return sign(number(v, 1) + "dt", v, .05f);
        case Unit::Cents:
            return sign(number(v, 0) + "ct", v, .5f);
        case Unit::Db:
            return sign(number(v, 1) + "dB", v, .05f);
        case Unit::Ratio:
            return number(v, 2);
        case Unit::Count:
            return number(v, 0);
        case Unit::Octaves:
            return sign(number(v, 0) + "oct", v, .5f);
    }
    return number(v, 2);
}

void Catalogue::add(const juce::String& group, const juce::String& name) {
    const auto title = plain(group);
    auto found =
        std::find_if(families.begin(), families.end(), [&](const Family& f) { return f.name == title; });
    if (found == families.end())
        found = families.insert(families.end(), Family{title, {}});
    found->sounds.push_back(int(names.size()));
    names.push_back(plain(name));
}

HostedSynth::HostedSynth(juce::String pluginName, std::unique_ptr<juce::AudioProcessor> synth,
                         const Catalogue& sounds)
    : Processor(false, std::move(pluginName)), hosted(std::move(synth)), catalogue(sounds) {}

int HostedSynth::soundsInFamily() const {
    return int(catalogue.families[size_t(family.load())].sounds.size());
}

int HostedSynth::currentSound() const {
    const auto& sounds = catalogue.families[size_t(family.load())].sounds;
    return sounds[size_t(juce::jlimit(0, int(sounds.size()) - 1, sound.load()))];
}

void HostedSynth::startWith(int familyIndex, int place) {
    family = juce::jlimit(0, int(catalogue.families.size()) - 1, familyIndex);
    sound = juce::jlimit(0, soundsInFamily() - 1, place);
    applySound(currentSound());
    waiting = false;
}

void HostedSynth::prepareToPlay(double rate, int block) {
    hosted->setRateAndBufferSizeDetails(rate, block);
    hosted->prepareToPlay(rate, block);
    notes.ensureSize(8192);
}

bool HostedSynth::accepts(const juce::MidiMessage& m) const {
    return m.isNoteOnOrOff() || m.isPitchWheel() || m.isChannelPressure() || m.isAftertouch() ||
           m.isControllerOfType(1) || m.isAllNotesOff() || m.isAllSoundOff();
}

// Seuls les messages utiles passent : les autres controleurs piloteraient des reglages dans le dos des potards.
void HostedSynth::forward(const juce::MidiBuffer& midi) {
    notes.clear();
    for (const auto event : midi)
        if (event.numBytes <= 3 && accepts(event.getMessage()))
            notes.addEvent(event.data, event.numBytes, event.samplePosition);
}

void HostedSynth::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    const juce::ScopedNoDenormals noDenormals;
    sync();
    const int count = audio.getNumSamples();
    if (audio.getNumChannels() < 2 || count == 0) {
        audio.clear();
        return;
    }
    forward(midi);
    hosted->setPlayHead(getPlayHead());
    hosted->processBlock(audio, notes);
    if (rising)
        audio.applyGainRamp(0, count, 0.f, 1.f);
    rising = false;
    if (waiting.exchange(false)) {
        audio.applyGainRamp(0, count, 1.f, 0.f);
        applySound(currentSound());
        rising = true;
    }
}

void HostedSynth::addSoundKnobs() {
    Words groups;
    for (const auto& each : catalogue.families)
        groups.add(each.name);
    addList(
        "famille", "Famille", groups, [this] { return family.load(); },
        [this](int value) {
            family = value;
            sound = 0;
            waiting = true;
        });
    add({"son", "Son", 0, [this] { return place(sound, soundsInFamily()); },
         [this](float v) {
             const int value = choice(v, soundsInFamily());
             if (value != sound) {
                 sound = value;
                 waiting = true;
             }
         },
         [this](float v) {
             const auto& sounds = catalogue.families[size_t(family.load())].sounds;
             return catalogue.names[size_t(sounds[size_t(choice(v, int(sounds.size())))])];
         }});
}

void HostedSynth::addList(const char* id, const char* name, Words list, std::function<int()> get,
                          std::function<void(int)> set) {
    const int count = list.size();
    add({id, name, count, [get, count] { return place(get(), count); },
         [get, set, count](float v) {
             const int value = choice(v, count);
             if (value != get())
                 set(value);
         },
         [list, count](float v) {
             return list[choice(v, count)];
         }});
}

void HostedSynth::addParam(const char* id, const char* name, Param* param, Unit unit) {
    jassert(param != nullptr);
    const bool whole = param->getNormalisableRange().interval >= 1.f;
    const int steps = whole ? juce::roundToInt(param->getNormalisableRange().getRange().getLength()) + 1 : 0;
    add({id, name, steps, [param] { return param->getValue(); },
         [param](float v) { param->setValueNotifyingHost(v); },
         [param, unit](float v) {
             return shown(unit, param->convertFrom0to1(v));
         }});
}

void HostedSynth::addWords(const char* id, const char* name, Param* param, Words list) {
    jassert(param != nullptr);
    for (auto& word : list)
        word = plain(word).replace("  ", " ");
    addList(
        id, name, list, [param, count = list.size()] { return choice(param->getValue(), count); },
        [param, count = list.size()](int value) { param->setValueNotifyingHost(place(value, count)); });
}

void HostedSynth::addMoving(const char* id, const char* name, std::function<const Role&()> which) {
    add({id, name, 0,
         [which] {
             const auto* param = which().param;
             return param != nullptr ? param->getValue() : 0.f;
         },
         [which](float v) {
             if (auto* param = which().param)
                 param->setValueNotifyingHost(v);
         },
         [which](float v) {
             const auto& role = which();
             if (role.param == nullptr)
                 return juce::String("-");
             const float value = role.param->convertFrom0to1(v);
             const auto* list = dynamic_cast<const juce::AudioParameterChoice*>(role.param);
             const auto text = role.text         ? role.text(value)
                               : list != nullptr ? list->choices[juce::roundToInt(value)]
                                                 : shown(role.unit, value);
             return plain(role.label.isEmpty() ? text : role.label + " " + text).replace("  ", " ");
         }});
}

void HostedSynth::saveSound(juce::XmlElement& xml) const {
    xml.setAttribute("famille", catalogue.families[size_t(family.load())].name);
    xml.setAttribute("son", catalogue.names[size_t(currentSound())]);
}

void HostedSynth::restoreSound(const juce::XmlElement& xml) {
    for (size_t f = 0; f < catalogue.families.size(); ++f)
        for (size_t s = 0; s < catalogue.families[f].sounds.size(); ++s)
            if (catalogue.families[f].name == xml.getStringAttribute("famille") &&
                catalogue.names[size_t(catalogue.families[f].sounds[s])] == xml.getStringAttribute("son")) {
                family = int(f);
                sound = int(s);
            }
    waiting = false;
}

} // namespace board
