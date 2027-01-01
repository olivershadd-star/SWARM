// SWARM pour la Maschine+ : voir SwarmMaschine.h.
#include "SwarmMaschine.h"
#include "PresetLibrary.h"

namespace swarm {
using Words = juce::StringArray;
namespace {
constexpr std::array choiceIds{"voiceSource1", "voiceTarget1", "voiceSource2", "voiceTarget2",
                               "voiceMode",    "morphX",       "morphY",       "morphOn"};

Sound photograph(SwarmProcessor& synth, int index) {
    Sound sound;
    synth.loadFactoryPreset(index);
    sound.live = synth.getLivePatch();
    for (int i = 0; i < 4; ++i)
        sound.corners[size_t(i)] = synth.getScene(i);
    sound.layout = synth.getOscillatorLayout();
    for (const char* id : choiceIds)
        sound.choices.push_back(synth.parameters.getParameter(id)->getValue());
    for (size_t scope = 0; scope < MotionSequencer::scopeCount; ++scope)
        for (size_t lane = 0; lane < MotionSequencer::laneCount; ++lane)
            if (unsigned revision = 0; scope == 0 || synth.motion.hasCornerLane(lane, scope))
                sound.lanes[scope][lane] = synth.motion.getLane(lane, revision, scope);
    return sound;
}
} // namespace

const Bank& Bank::shared() {
    static const Bank bank = [] {
        Bank made;
        const auto synth = std::make_unique<SwarmProcessor>();
        const auto& entries = presets::catalogue();
        for (int i = 0; i < int(entries.size()); ++i) {
            made.sounds.push_back(photograph(*synth, i));
            made.catalogue.add(juce::String::fromUTF8(entries[size_t(i)].family),
                               juce::String::fromUTF8(entries[size_t(i)].name));
        }
        return made;
    }();
    return bank;
}

Processor::Processor(std::unique_ptr<SwarmProcessor> owned)
    : HostedSynth("SWARM", std::unique_ptr<juce::AudioProcessor>(owned.get()), Bank::shared().catalogue),
      synth(*owned.release()) {
    morph = synth.parameters.getRawParameterValue("morphOn");
    synth.motion.setTempo(120.f, true); // les courbes suivent le tempo de la Maschine
    find("voiceBudget")->setValueNotifyingHost(board::place(2, int(anks::voiceBudgets.size()))); // 4 voix
    startWith(0, 1);
    settled();
    addSoundPage();
    addSwarmPages();
    addFilterPages();
    addDirtPages();
    addPlayPages();
}

Processor::Param* Processor::find(const char* id) const {
    auto* param = synth.parameters.getParameter(id);
    jassert(param != nullptr);
    return param;
}

void Processor::applySound(int index) {
    const auto& sound = Bank::shared().sounds[size_t(index)];
    synth.clearMorphTrims();
    for (size_t bank = 0; bank < sound.layout.size(); ++bank)
        for (size_t slot = 0; slot < sound.layout[bank].size(); ++slot)
            synth.setOscillator(bank, slot, sound.layout[bank][slot]);
    synth.replaceSound(sound.live, sound.corners);
    for (size_t i = 0; i < choiceIds.size(); ++i)
        find(choiceIds[i])->setValueNotifyingHost(sound.choices[i]);
    for (size_t scope = 0; scope < MotionSequencer::scopeCount; ++scope)
        for (size_t lane = 0; lane < MotionSequencer::laneCount; ++lane)
            if (const auto& curve = sound.lanes[scope][lane])
                synth.motion.setLane(lane, *curve, true, scope);
            else
                synth.motion.useSharedLane(lane, scope);
}

bool Processor::accepts(const juce::MidiMessage& m) const {
    return m.isControllerOfType(64) || HostedSynth::accepts(m);
}

void Processor::settled() {
    heard = synth.getEffectivePatch();
}

void Processor::dial(const char* id, const char* name, Unit unit) {
    auto* param = find(id);
    const size_t field = SwarmProcessor::fieldIndex(id);
    add({id, name, 0,
         [this, param, field] {
             return padOn() ? param->convertTo0to1(heard.*anks::patchFields[field]) : param->getValue();
         },
         [this, param, field](float v) {
             if (padOn())
                 synth.setMorphParameter(field, param->convertFrom0to1(v));
             else
                 param->setValueNotifyingHost(v);
         },
         [param, unit](float v) {
             return board::shown(unit, param->convertFrom0to1(v));
         }});
}

void Processor::list(const char* id, const char* name, Words words) {
    addWords(id, name, find(id), std::move(words));
}

void Processor::addPadKnob(const char* id, const char* name) {
    auto* param = find(id);
    add({id, name, 0, [param] { return param->getValue(); },
         [param](float v) { param->setValueNotifyingHost(v); },
         [this](float v) {
             return board::shown(Unit::Percent, v) + (padOn() ? "" : " (eteint)");
         }});
}

void Processor::addSoundPage() {
    addSoundKnobs();
    addPadKnob("morphX", "Pad G-D");
    addPadKnob("morphY", "Pad H-B");
    list("morphOn", "Pad actif", {"Non", "Oui"});
    dial("output", "Volume");
    list("voiceMode", "Jeu", {"Poly", "Mono", "Lie"});
    list("voiceBudget", "Voix max", SwarmProcessor::voiceBudgetChoices());
}

void Processor::addSwarmPages() {
    dial("detuneA", "A desacc.", Unit::Cents);
    dial("densityA", "A densite", Unit::Ratio);
    dial("shapeA", "A onde");
    dial("pulseA", "A impuls.");
    dial("widthA", "A largeur");
    dial("centerA", "A centre");
    dial("motionA", "A mouv.");
    dial("tuneA", "A accord", Unit::Semis);
    dial("detuneB", "B desacc.", Unit::Cents);
    dial("densityB", "B densite", Unit::Ratio);
    dial("shapeB", "B onde");
    dial("pulseB", "B impuls.");
    dial("widthB", "B largeur");
    dial("centerB", "B centre");
    dial("motionB", "B mouv.");
    dial("tuneB", "B accord", Unit::Semis);
    dial("lifeA", "A vie");
    dial("spreadA", "A courbe", Unit::Signed);
    dial("panMotionA", "A mvt pan", Unit::Signed);
    dial("ampMotionA", "A mvt vol", Unit::Signed);
    dial("lifeB", "B vie");
    dial("spreadB", "B courbe", Unit::Signed);
    dial("panMotionB", "B mvt pan", Unit::Signed);
    dial("ampMotionB", "B mvt vol", Unit::Signed);
}

void Processor::addFilterPages() {
    dial("mix", "Mix A/B");
    dial("cutoff", "Coupure", Unit::Hz);
    dial("resonance", "Resonance");
    dial("filterCharacter", "Caractere");
    dial("filterPush", "Pousser");
    dial("voiceFilter", "Par note");
    dial("filterMode", "Flt type");
    dial("keyTrack", "Clavier");
    dial("filterEnv", "Env dose", Unit::Signed);
    dial("filterDecay", "Env declin", Unit::Seconds);
    dial("lfoRate", "LFO vit.", Unit::Hz);
    dial("lfoDepth", "LFO > flt");
    dial("lfoWave", "LFO forme");
    dial("lfoPoly", "LFO / note");
    dial("lfoMix", "LFO > mix", Unit::Signed);
    dial("lfoShape", "LFO > onde", Unit::Signed);
    const Words sources{"Env", "Velocite", "LFO note", "Molette", "Hasard"};
    const Words targets{"Filtre", "Onde A", "Onde B", "Mix", "Desacc.", "Impuls."};
    list("voiceSource1", "Lien 1 de", sources);
    list("voiceTarget1", "Lien 1 vrs", targets);
    dial("routeDepth1", "Lien1 dose", Unit::Signed);
    dial("velocityShape", "Velo > ond", Unit::Signed);
    list("voiceSource2", "Lien 2 de", sources);
    list("voiceTarget2", "Lien 2 vrs", targets);
    dial("routeDepth2", "Lien2 dose", Unit::Signed);
    dial("wheelCutoff", "Mol. > flt", Unit::Signed);
}

void Processor::addDirtPages() {
    dial("drive", "Salete");
    dial("driveShape", "Sal. forme");
    dial("driveBite", "Mordant");
    dial("driveTone", "Lissage", Unit::Hz);
    dial("driveMix", "Sale/net");
    dial("bassSplit", "Grave sous", Unit::Hz);
    dial("bassLevel", "Grave niv.", Unit::Db);
    dial("soundGain", "Gain son", Unit::Db);
    dial("metalMix", "Metal");
    dial("metalMode", "Anneau-FM");
    dial("metalRatio", "Rapport", Unit::Ratio);
    dial("metalDecay", "Metal dur.", Unit::Seconds);
    dial("plateMix", "Tole");
    dial("plateSize", "Tole taill");
    dial("plateDecay", "Tole reso", Unit::Seconds);
    dial("lfoDetune", "LFO > des.", Unit::Signed);
}

void Processor::addPlayPages() {
    dial("attack", "Attaque", Unit::Seconds);
    dial("decay", "Declin", Unit::Seconds);
    dial("sustain", "Maintien");
    dial("release", "Relache", Unit::Seconds);
    dial("glide", "Glisse", Unit::Seconds);
    dial("unison", "Unisson", Unit::Count);
    dial("unisonDetune", "Uni ecart", Unit::Cents);
    dial("unisonWidth", "Uni large");
    dial("chorusMix", "Chorus");
    dial("chorusRate", "Chorus vit", Unit::Hz);
    dial("chorusDepth", "Chorus pro");
    dial("bendRange", "Molette", Unit::Semis);
    dial("delayMix", "Delai");
    dial("delayTime", "Delai tps", Unit::Seconds);
    dial("delayFeedback", "Delai ret.");
    dial("velocityLevel", "Velo > vol");
    dial("reverbMix", "Reverb");
    dial("reverbDecay", "Rev duree", Unit::Seconds);
    dial("reverbDamping", "Rev amorti");
    list("oscQuality", "Qualite", {"Eco", "Precise"});
}

void Processor::getStateInformation(juce::MemoryBlock& data) {
    juce::XmlElement xml("SWARMMASCHINE");
    saveSound(xml);
    juce::MemoryBlock inner;
    synth.getSoundState(inner);
    xml.setAttribute("synthe", inner.toBase64Encoding());
    copyXmlToBinary(xml, data);
}

void Processor::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName("SWARMMASCHINE"))
        return;
    restoreSound(*xml);
    juce::MemoryBlock inner;
    if (inner.fromBase64Encoding(xml->getStringAttribute("synthe")))
        synth.setSoundState(inner.getData(), int(inner.getSize()));
    synth.motion.setTempo(120.f, true);
    reload();
}

} // namespace swarm

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new swarm::Processor;
}
