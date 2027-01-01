#pragma once
// Tests communs aux synthes poses dans la Maschine+ : chaque son, chaque potard, la sauvegarde, la charge.
#include "HostedSynth.h"
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace trial {
constexpr int block = 128;
constexpr double rate = 44100;

inline void check(bool ok, const juce::String& what) {
    if (!ok)
        throw std::runtime_error(what.toStdString());
}

struct Heard {
    double peak = 0, step = 0; // crete, plus grand saut d'un echantillon au suivant
};

inline Heard play(juce::AudioProcessor& p, std::vector<int> chord, double seconds, double hold) {
    juce::AudioBuffer<float> audio(2, block);
    Heard heard;
    float last = 0;
    const int blocks = std::max(1, int(seconds * rate / block)), off = int(hold * rate / block);
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer midi;
        for (int note : chord) {
            if (b == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, note, .8f), 3);
            if (b == off)
                midi.addEvent(juce::MidiMessage::noteOff(1, note), 5);
        }
        p.processBlock(audio, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
                check(std::isfinite(audio.getSample(c, i)), "son fini");
        for (int i = 0; i < block; ++i) {
            heard.step = std::max(heard.step, double(std::abs(audio.getSample(0, i) - last)));
            last = audio.getSample(0, i);
        }
        heard.peak = std::max(heard.peak, double(audio.getMagnitude(0, block)));
    }
    return heard;
}

inline void turn(board::Processor& p, const juce::String& id, float value) {
    auto* k = p.knob(id);
    check(k != nullptr, "potard absent : " + id);
    k->setValueNotifyingHost(value);
    play(p, {}, .012, 0);
}

inline void checkKnobs(board::Processor& p, int wanted) {
    const auto& params = p.getParameters();
    std::cout << params.size() << " potards, " << (params.size() + 7) / 8 << " pages\n";
    juce::StringArray ids, names;
    for (auto* each : params) {
        const auto name = each->getName(64);
        check(name.length() <= 10, "nom court : " + name);
        check(names.addIfNotAlreadyThere(name), "nom unique : " + name);
        check(ids.addIfNotAlreadyThere(dynamic_cast<board::Knob*>(each)->getParameterID()),
              "identifiant : " + name);
        for (float v : {0.f, .33f, 1.f})
            check(each->getText(v, 64).isNotEmpty(), "texte : " + name);
    }
    for (int first = 0; first < params.size(); first += 8) {
        juce::StringArray page;
        for (int i = first; i < std::min(first + 8, params.size()); ++i)
            page.add(params[i]->getName(64) + "=" + params[i]->getCurrentValueAsText());
        std::cout << "  page " << first / 8 + 1 << " : " << page.joinIntoString(", ") << "\n";
    }
    check(params.size() == wanted, "nombre de potards");
}

// Chaque son, choisi par les deux potards de la page 1, doit sonner sans deborder.
inline void checkEverySound(board::HostedSynth& p, const board::Catalogue& bank,
                            std::function<void(int)> same) {
    for (int f = 0; f < int(bank.families.size()); ++f) {
        turn(p, "famille", board::place(f, int(bank.families.size())));
        const auto& sounds = bank.families[size_t(f)].sounds;
        std::cout << "  " << bank.families[size_t(f)].name << " : " << sounds.size() << "\n";
        for (int s = 0; s < int(sounds.size()); ++s) {
            turn(p, "son", board::place(s, int(sounds.size())));
            const auto& name = bank.names[size_t(sounds[size_t(s)])];
            check(p.knob("son")->getCurrentValueAsText() == name, "nom affiche : " + name);
            check(p.currentSound() == sounds[size_t(s)], "son choisi : " + name);
            same(sounds[size_t(s)]);
            const auto heard = play(p, {48}, 1.2, .9);
            if (heard.peak < .02 || heard.peak > 1.5)
                std::cout << "  a verifier : " << name << " crete " << heard.peak << "\n";
            check(heard.peak > .005 && heard.peak < 2, "niveau : " + name);
            play(p, {}, .3, 0);
        }
    }
}

inline void checkExtremes(board::Processor& p, int first) {
    for (int i = first; i < p.getParameters().size(); ++i) {
        auto* each = p.getParameters()[i];
        const float before = each->getValue();
        for (float v : {0.f, 1.f, before}) {
            each->setValueNotifyingHost(v);
            const double peak = play(p, {50}, .06, .03).peak;
            check(peak < 8, "niveau borne : " + each->getName(64) + " " + juce::String(peak));
        }
    }
}

inline void checkSame(juce::AudioProcessor& a, juce::AudioProcessor& b) {
    for (int i = 0; i < a.getParameters().size(); ++i) {
        const auto one = a.getParameters()[i]->getCurrentValueAsText(),
                   two = b.getParameters()[i]->getCurrentValueAsText();
        check(one == two, "retrouve : " + a.getParameters()[i]->getName(64) + " " + one + " / " + two);
    }
}

inline double load(juce::AudioProcessor& p, std::vector<int> chord) {
    juce::AudioBuffer<float> audio(2, block);
    const auto start = std::chrono::steady_clock::now();
    for (int b = 0; b < int(2 * rate / block); ++b) {
        juce::MidiBuffer midi;
        for (int note : chord)
            if (b == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, note, .8f), 0);
        p.processBlock(audio, midi);
    }
    return 50 * std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

inline int attempt(const char* name, const std::function<void()>& test) {
    try {
        test();
    } catch (const std::exception& error) {
        std::cout << "  ECHEC " << name << " : " << error.what() << "\n";
        return 1;
    }
    return 0;
}
} // namespace trial
