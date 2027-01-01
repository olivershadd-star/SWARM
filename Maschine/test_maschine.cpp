// SWARM pour la Maschine+ : les 41 sons identiques a ceux de Windows, le pad, les voix, la sauvegarde.
#include "MaschineTests.h"
#include "SwarmMaschine.h"

namespace {
using namespace trial;
std::unique_ptr<swarm::Processor> ready() {
    auto p = std::make_unique<swarm::Processor>();
    p->setRateAndBufferSizeDetails(rate, block);
    p->prepareToPlay(rate, block);
    return p;
}

void checkSamePatch(const anks::Patch& a, const anks::Patch& b) {
    for (size_t i = 0; i < anks::patchFields.size(); ++i) {
        const float one = a.*anks::patchFields[i], two = b.*anks::patchFields[i];
        check(std::abs(one - two) <= 1e-3f * std::max(1.f, std::abs(one)),
              juce::String("meme reglage : ") + SwarmProcessor::patchParameterIds[i]);
    }
}

// Le synthe interieur doit etre dans l'etat que SWARM charge lui-meme : reglages, coins du pad, courbes.
void checkSounds() {
    const auto p = ready();
    const auto& bank = swarm::Bank::shared();
    check(bank.sounds.size() == 41, "41 sons");
    const auto desktop = std::make_unique<SwarmProcessor>();
    checkEverySound(*p, bank.catalogue, [&](int sound) {
        desktop->loadFactoryPreset(sound);
        checkSamePatch(desktop->getEffectivePatch(), p->inside().getEffectivePatch());
        for (int i = 0; i < 4; ++i)
            checkSamePatch(desktop->getScene(i), p->inside().getScene(i));
        for (size_t scope = 0; scope < MotionSequencer::scopeCount; ++scope)
            for (size_t lane = 0; lane < MotionSequencer::laneCount; ++lane) {
                unsigned revision = 0;
                const auto one = desktop->motion.getLane(lane, revision, scope),
                           two = p->inside().motion.getLane(lane, revision, scope);
                check(desktop->motion.hasCornerLane(lane, scope) ==
                              p->inside().motion.hasCornerLane(lane, scope) &&
                          one.curve == two.curve && one.playing == two.playing &&
                          one.seconds == two.seconds && one.routes[0].field == two.routes[0].field,
                      "memes courbes");
            }
    });
}

void checkPad() {
    const auto p = ready();
    turn(*p, "famille", board::place(6, 8)); // Metal : les coins sont actifs
    check(p->knob("morphOn")->getCurrentValueAsText() == "Oui", "pad actif sur le metal");
    turn(*p, "morphX", 0);
    turn(*p, "morphY", 0);
    const auto attack = p->knob("attack")->getCurrentValueAsText();
    turn(*p, "morphX", 1);
    std::cout << "  attaque au coin impact " << attack << ", au coin frottement "
              << p->knob("attack")->getCurrentValueAsText() << "\n";
    check(attack != p->knob("attack")->getCurrentValueAsText(), "les potards suivent le pad");
    turn(*p, "cutoff", .3f);
    check(std::abs(p->knob("cutoff")->getValue() - .3f) < .01f, "retouche avec le pad");
    play(*p, {}, .1, 0);
    check(std::abs(p->knob("cutoff")->getValue() - .3f) < .01f, "retouche gardee");
    turn(*p, "morphOn", 0);
    turn(*p, "cutoff", .6f);
    check(std::abs(p->knob("cutoff")->getValue() - .6f) < .01f, "retouche sans le pad");
    check(p->knob("morphX")->getCurrentValueAsText().contains("eteint"), "pad eteint signale");
}

void checkVoices() {
    const auto p = ready();
    for (int i = 0; i < 6; ++i) {
        turn(*p, "voiceBudget", board::place(i, 6));
        turn(*p, "voiceMode", 0);
        play(*p, {36, 40, 43, 47, 50, 54, 57, 60, 64, 67, 71, 74, 76, 79, 81, 83}, .2, 9);
        check(p->inside().getActiveVoiceCount() <= anks::voiceBudgets[size_t(i)], "voix permises");
    }
}

void checkState() {
    const auto a = ready(), b = ready();
    a->startWith(6, 2);
    play(*a, {}, .02, 0);
    turn(*a, "morphX", .8f);
    turn(*a, "cutoff", .45f);
    turn(*a, "voiceBudget", board::place(4, 6));
    juce::MemoryBlock data;
    a->getStateInformation(data);
    b->setStateInformation(data.getData(), int(data.getSize()));
    play(*b, {}, .05, 0);
    checkSame(*a, *b);
    play(*b, {48}, .3, .2);
    checkSame(*a, *b);
}

void checkLoad() {
    double worst = 0;
    for (int f = 0; f < 8; ++f) {
        const auto p = ready();
        p->startWith(f, 1);
        worst = std::max(worst, load(*p, {48, 51, 55, 58}));
    }
    std::cout << "  4 notes, le son le plus lourd des 8 essayes : " << worst << " % d'un coeur\n";
}
} // namespace

int main() {
    juce::ScopedJuceInitialiser_GUI juceReady;
    int failures = 0;
    failures += attempt("potards", [] { checkKnobs(*ready(), 92); });
    failures += attempt("sons", checkSounds);
    failures += attempt("pad", checkPad);
    failures += attempt("voix", checkVoices);
    failures += attempt("sauvegarde", checkState);
    failures += attempt("extremes", [] { checkExtremes(*ready(), 2); });
    failures += attempt("charge", checkLoad);
    std::cout << (failures ? "SWARM Maschine+ : a corriger\n" : "SWARM Maschine+ : tout est bon\n");
    return failures;
}
