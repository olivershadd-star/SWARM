#include "PresetLibrary.h"

namespace presets
{
const std::vector<Entry>& catalogue()
{
    static const std::vector<Entry> entries {
        { "Init", "Basses", 0 },
        { "Fondation", "Basses", dark },
        { "Halo", "Nappes", slow },
        { "Prisme", "Plucks", 0 },
        { "Train de scies", "Leads", dirty },
        { "Rebond", "Mouvements", 0 },
        { "Quintes en dérive", "Accords", dark },
        { "Basse filament", "Basses", dark | dirty },
        { "Sous pression", "Basses", dark | dirty },
        { "Pulsation mono", "Basses", dark },
        { "Éclat", "Leads", 0 },
        { "Fanfare de scies", "Leads", 0 },
        { "Rayon fin", "Leads", 0 },
        { "Gouttes", "Plucks", 0 },
        { "Verre frappé", "Plucks", 0 },
        { "Corde de cuivre", "Plucks", dark },
        { "Voile", "Nappes", slow | dark },
        { "Lentilles", "Nappes", slow },
        { "Ligne de brume", "Nappes", slow | dark },
        { "Octaves ouvertes", "Accords", 0 },
        { "Nuage suspendu", "Accords", slow },
        { "Essaim majeur", "Accords", 0 },
        { "Balancier", "Mouvements", dark },
        { "Pas obliques", "Mouvements", dark | dirty },
        { "Marée courte", "Mouvements", 0 },
        { "Tôle battue", "Métal", dark | dirty },
        { "Cloche rouillée", "Métal", dark },
        { "Enclume", "Métal", dark | dirty },
        { "Scie à ruban", "Métal", dirty },
        { "Chaîne", "Métal", dark | dirty },
        { "Barre à mine", "Métal", dark | dirty },
        { "Rail", "Métal", dark | slow },
        { "Grille", "Métal", dirty },
        { "Frottement", "Textures", dark | slow },
        { "Souffle de cave", "Textures", dark | slow },
        { "Courroie", "Textures", dark | dirty },
        { "Nerf à vif", "Textures", dirty },
        { "Poussière", "Textures", dark | slow },
        { "Essieu", "Textures", dark | dirty | slow },
        { "Fourmilière", "Textures", dirty },
        { "Charnière", "Textures", dark | slow }
    };
    return entries;
}

juce::StringArray families()
{
    juce::StringArray names;
    for (const auto* name : { "Basses", "Leads", "Plucks", "Nappes", "Accords", "Mouvements", "Métal", "Textures" })
        names.add (juce::String::fromUTF8 (name));
    return names;
}

namespace
{
using Patch = anks::Patch;

// The four gestures of one material, one in each corner of the pad.
void placeGestures (Sound& sound)
{
    const auto& patch = sound.patch;
    auto& impact = sound.corners[0];
    impact = patch;
    impact.attack = 0.005f; impact.decay = 0.16f; impact.sustain = 0.08f; impact.release = 0.22f;
    impact.filterEnv = std::min (1.0f, patch.filterEnv + 0.35f); impact.filterDecay = 0.09f;
    impact.metalDecay = std::min (patch.metalDecay, 0.35f);

    auto& friction = sound.corners[1];
    friction = patch;
    friction.attack = 0.28f; friction.sustain = 1.0f; friction.motionB = 0.95f; friction.lifeB = 1.0f;
    friction.drive = std::min (1.0f, patch.drive + 0.25f); friction.driveBite = std::min (1.0f, patch.driveBite + 0.45f);
    friction.filterMode = 0.34f; friction.metalDecay = 8.0f; friction.metalMix = std::min (0.85f, patch.metalMix + 0.25f);
    friction.detuneB = std::min (60.0f, patch.detuneB + 20.0f);

    auto& resonance = sound.corners[2];
    resonance = patch;
    resonance.attack = 0.02f; resonance.sustain = 0.75f; resonance.release = std::max (0.8f, patch.release);
    resonance.resonance = std::min (0.92f, patch.resonance + 0.35f); resonance.plateMix = std::min (0.9f, patch.plateMix + 0.35f);
    resonance.plateDecay = std::min (8.0f, patch.plateDecay * 2.2f); resonance.drive = patch.drive * 0.5f;

    auto& letGo = sound.corners[3];
    letGo = patch;
    letGo.attack = 0.09f; letGo.sustain = 0.55f; letGo.decay = 1.4f; letGo.release = 4.2f; letGo.lifeB = 1.0f;
    letGo.cutoff = std::max (140.0f, patch.cutoff * 0.45f); letGo.reverbMix = std::min (0.7f, patch.reverbMix + 0.28f);
    letGo.reverbDecay = 6.0f; letGo.panMotionB = 0.7f;
    sound.cornerNames = { "IMPACT", "FROTTEMENT", juce::String::fromUTF8 ("RÉSONANCE"), juce::String::fromUTF8 ("RELÂCHEMENT") };
    sound.morphing = true;
}

// Swarm A holds the note and never moves. Swarm B lives.
Patch material (float cutoff, float character)
{
    Patch p;
    p.voiceFilter = 1.0f; p.cutoff = cutoff; p.filterCharacter = character; p.keyTrack = 0.35f;
    p.densityA = 3.0f; p.detuneA = 6.0f; p.widthA = 0.15f; p.motionA = 0.0f; p.centerA = 0.75f; p.lifeA = 0.0f;
    p.detuneB = 34.0f; p.widthB = 0.92f; p.motionB = 0.55f; p.lifeB = 0.75f;
    p.bassSplit = 120.0f; p.decay = 0.5f; p.sustain = 0.7f; p.release = 0.6f;
    return p;
}

void balance (Sound&, int index);
}

int auditionNote (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (catalogue().size())))
        return 45;
    const juce::String family (juce::String::fromUTF8 (catalogue()[static_cast<size_t> (index)].family));
    if (family == "Basses" || family == "Mouvements")
        return index == 0 ? 48 : 36;
    return family == "Leads" || family == "Plucks" ? 57 : (family == "Nappes" || family == "Accords" ? 50 : 40);
}

Sound build (int index)
{
    Sound sound;
    auto& patch = sound.patch;
    auto& layout = sound.layout;
    auto& cycleSeconds = sound.cycleSeconds;
    switch (index)
    {
        case 1:
            patch.centerA = 0.9f; patch.densityA = 3.0f; patch.tuneB = -12.0f;
            patch.mix = 0.24f; patch.widthB = 0.0f; patch.cutoff = 820.0f;
            patch.voiceFilter = 1.0f; patch.filterEnv = 0.45f;
            break;
        case 2:
            patch.attack = 0.44f; patch.release = 2.4f; patch.detuneA = 36.0f; patch.detuneB = 54.0f;
            patch.spreadB = 0.7f; patch.panMotionA = 0.55f; patch.ampMotionB = 0.33f;
            patch.voiceFilter = 1.0f; patch.cutoff = 2600.0f; patch.keyTrack = 0.5f; patch.delayMix = 0.18f;
            break;
        case 3:
            patch.attack = 0.005f; patch.decay = 0.075f; patch.sustain = 0.13f; patch.release = 0.13f;
            patch.voiceFilter = 1.0f; patch.cutoff = 440.0f; patch.filterEnv = 0.83f; patch.filterDecay = 0.085f;
            patch.resonance = 0.12f; patch.delayMix = 0.14f; patch.routeDepth2 = 0.57f;
            break;
        case 4:
            patch.centerA = 0.22f; patch.centerB = 0.37f; patch.tuneB = 12.0f; patch.mix = 0.31f;
            patch.shapeA = 0.26f; patch.drive = 0.34f; patch.routeDepth2 = 0.28f;
            break;
        case 5:
            patch.cutoff = 1750.0f; patch.resonance = 0.27f; patch.shapeB = 0.8f; patch.pulseB = 0.38f;
            patch.sustain = 0.73f; patch.voiceFilter = 1.0f; patch.filterEnv = 0.16f; patch.keyTrack = 0.28f;
            cycleSeconds = 2.4f;
            break;
        case 6:
            patch.tuneB = 7.0f; patch.mix = 0.41f; patch.spreadA = -0.75f; patch.spreadB = 0.65f;
            patch.shapeB = 0.67f; patch.pulseB = 0.26f; patch.ampMotionA = 0.45f; patch.panMotionB = 0.7f;
            patch.voiceFilter = 1.0f; patch.filterMode = 0.35f; patch.cutoff = 3200.0f;
            patch.keyTrack = 0.55f; patch.routeDepth2 = 0.44f; patch.delayMix = 0.10f;
            break;
        case 7:
            patch.densityA = 1.0f; patch.densityB = 3.0f; patch.tuneB = -12.0f;
            patch.shapeA = 0.8f; patch.pulseA = 0.26f; patch.mix = 0.41f;
            patch.cutoff = 770.0f; patch.resonance = 0.28f; patch.drive = 0.32f;
            patch.voiceFilter = 1.0f; patch.filterEnv = 0.62f; patch.filterDecay = 0.12f;
            break;
        case 8:
            patch.tuneB = -12.0f; patch.widthA = 0.23f; patch.widthB = 0.16f;
            patch.shapeA = 0.43f; patch.shapeB = 0.67f; patch.pulseB = 0.63f;
            patch.mix = 0.65f; patch.cutoff = 510.0f; patch.drive = 0.53f;
            patch.sustain = 0.81f; patch.decay = 0.21f; patch.release = 0.18f;
            break;
        case 9:
            patch.densityA = 3.0f; patch.densityB = 1.0f; patch.centerA = 0.86f;
            patch.widthA = 0.12f; patch.widthB = 0.0f; patch.motionB = 0.0f; patch.tuneB = -12.0f;
            patch.mix = 0.35f; patch.shapeA = 0.95f; patch.cutoff = 940.0f; patch.drive = 0.22f;
            patch.voiceFilter = 1.0f; patch.filterEnv = 0.33f; patch.routeDepth2 = 0.31f;
            break;
        case 10:
            patch.centerA = 0.49f; patch.tuneB = 12.0f; patch.mix = 0.21f; patch.detuneA = 42.0f;
            patch.cutoff = 7200.0f; patch.drive = 0.21f; patch.attack = 0.012f;
            patch.release = 0.25f; patch.delayMix = 0.19f; patch.delayTime = 0.23f;
            break;
        case 11:
            patch.tuneB = 7.0f; patch.cutoff = 3800.0f; patch.widthA = 0.91f; patch.widthB = 0.94f;
            patch.attack = 0.021f; patch.sustain = 0.76f; patch.voiceFilter = 1.0f; patch.filterEnv = 0.42f;
            patch.filterDecay = 0.17f; patch.resonance = 0.24f; patch.delayMix = 0.17f;
            break;
        case 12:
            patch.densityA = 1.0f; patch.densityB = 3.0f; patch.mix = 0.20f; patch.shapeA = 0.92f;
            patch.pulseA = 0.14f; patch.cutoff = 4750.0f; patch.keyTrack = 0.66f; patch.voiceFilter = 1.0f;
            patch.release = 0.27f; patch.delayMix = 0.24f; patch.delayTime = 0.41f;
            break;
        case 13:
            patch.cutoff = 420.0f; patch.filterEnv = 0.92f; patch.filterDecay = 0.045f;
            patch.voiceFilter = 1.0f; patch.attack = 0.006f; patch.decay = 0.065f;
            patch.sustain = 0.07f; patch.release = 0.18f; patch.delayMix = 0.31f; patch.delayTime = 0.24f;
            break;
        case 14:
            patch.tuneB = 12.0f; patch.shapeB = 0.91f; patch.pulseB = 0.18f; patch.cutoff = 2050.0f;
            patch.voiceFilter = 1.0f; patch.filterMode = 0.47f; patch.resonance = 0.35f;
            patch.attack = 0.005f; patch.sustain = 0.06f; patch.decay = 0.16f; patch.release = 0.35f;
            break;
        case 15:
            patch.centerA = 0.7f; patch.shapeA = 0.51f; patch.tuneB = -12.0f; patch.cutoff = 680.0f;
            patch.voiceFilter = 1.0f; patch.filterEnv = 0.77f; patch.filterDecay = 0.16f;
            patch.attack = 0.008f; patch.sustain = 0.23f; patch.decay = 0.26f; patch.release = 0.48f;
            patch.routeDepth2 = 0.6f;
            break;
        case 16:
            patch.attack = 1.2f; patch.release = 2.8f; patch.cutoff = 2250.0f; patch.detuneA = 49.0f;
            patch.mix = 0.29f; patch.panMotionA = 0.67f; patch.panMotionB = 0.65f;
            patch.delayMix = 0.26f; patch.delayTime = 0.61f;
            break;
        case 17:
            patch.attack = 0.63f; patch.release = 3.0f; patch.densityA = 5.0f; patch.tuneB = 12.0f;
            patch.shapeA = 0.42f; patch.mix = 0.23f; patch.cutoff = 3800.0f; patch.filterMode = 0.29f;
            patch.voiceFilter = 1.0f; patch.keyTrack = 0.55f; patch.delayMix = 0.19f;
            layout[0][1] = { -12.0f, -0.65f, 0.31f };
            layout[0][5] = { 7.0f, 0.55f, 0.29f };
            break;
        case 18:
            patch.attack = 0.78f; patch.release = 2.3f; patch.voiceFilter = 1.0f; patch.filterMode = 0.33f;
            patch.cutoff = 1060.0f; patch.keyTrack = 0.82f; patch.resonance = 0.29f;
            patch.lfoRate = 0.26f; patch.lfoMix = 0.36f; patch.lfoPoly = 0.64f; patch.delayMix = 0.21f;
            break;
        case 19:
            patch.tuneB = 12.0f; patch.mix = 0.48f; patch.centerA = 0.79f; patch.centerB = 0.68f;
            patch.cutoff = 4900.0f; patch.attack = 0.12f; patch.release = 1.3f;
            layout[0][0] = { -12.0f, -0.4f, 0.48f };
            layout[0][6] = { 12.0f, 0.64f, 0.52f };
            break;
        case 20:
            patch.centerA = 0.77f; patch.tuneB = 7.0f; patch.detuneB = 24.0f; patch.cutoff = 2700.0f;
            patch.filterEnv = 0.21f; patch.voiceFilter = 1.0f; patch.attack = 0.26f; patch.release = 1.1f;
            layout[1][1] = { -7.0f, -0.6f, 0.55f };
            layout[1][5] = { 7.0f, 0.7f, 0.43f };
            break;
        case 21:
            patch.mix = 0.57f; patch.detuneA = 7.0f; patch.detuneB = 11.0f; patch.cutoff = 5750.0f;
            patch.attack = 0.07f; patch.release = 0.57f; patch.centerB = 0.21f; patch.widthB = 0.31f;
            layout[1] = { anks::OscillatorEdit { 0.0f, -0.5f, 0.86f }, { 4.0f, -0.3f, 0.45f },
                { 7.0f, 0.3f, 0.7f }, { 12.0f, 0.0f, 0.46f }, { 16.0f, 0.47f, 0.26f },
                { 19.0f, -0.35f, 0.29f }, { 24.0f, 0.66f, 0.14f } };
            break;
        case 22:
            patch.shapeA = 0.44f; patch.shapeB = 0.89f; patch.cutoff = 1320.0f; patch.tuneB = 12.0f;
            patch.voiceFilter = 1.0f; patch.keyTrack = 0.45f; patch.filterMode = 0.29f;
            patch.delayMix = 0.28f; patch.delayTime = 0.33f; cycleSeconds = 1.6f;
            break;
        case 23:
            patch.densityA = 3.0f; patch.centerA = 0.79f; patch.cutoff = 870.0f; patch.shapeB = 0.64f;
            patch.pulseB = 0.23f; patch.voiceFilter = 1.0f; patch.filterEnv = 0.31f; patch.drive = 0.39f;
            patch.attack = 0.009f; patch.release = 0.24f; cycleSeconds = 1.2f;
            break;
        case 24:
            patch.voiceFilter = 1.0f; patch.cutoff = 3250.0f; patch.shapeB = 0.68f; patch.pulseB = 0.76f;
            patch.lfoRate = 0.42f; patch.lfoMix = -0.32f; patch.lfoPoly = 0.57f;
            patch.attack = 0.12f; patch.release = 0.86f; patch.delayMix = 0.24f; cycleSeconds = 4.8f;
            break;
        case 25: // Tole battue
            patch = material (2400.0f, 1.0f);
            patch.tuneB = -12.0f; patch.mix = 0.45f; patch.shapeA = 0.7f; patch.metalMix = 0.45f; patch.metalRatio = 1.41f; patch.metalDecay = 0.5f;
            patch.plateMix = 0.55f; patch.plateSize = 0.35f; patch.plateDecay = 0.9f; patch.drive = 0.45f; patch.driveShape = 0.5f;
            patch.reverbMix = 0.12f;
            break;
        case 26: // Cloche rouillee
            patch = material (5200.0f, 0.5f);
            patch.mix = 0.35f; patch.shapeA = 0.15f; patch.metalMix = 0.8f; patch.metalMode = 1.0f; patch.metalRatio = 2.77f; patch.metalDecay = 1.8f;
            patch.sustain = 0.0f; patch.decay = 1.6f; patch.release = 1.8f; patch.plateMix = 0.35f; patch.plateSize = 0.2f; patch.plateDecay = 2.6f;
            patch.drive = 0.22f; patch.reverbMix = 0.22f; patch.reverbDecay = 3.4f;
            break;
        case 27: // Enclume
            patch = material (1700.0f, 1.0f);
            patch.tuneA = -12.0f; patch.tuneB = 7.0f; patch.mix = 0.52f; patch.metalMix = 0.6f; patch.metalRatio = 3.31f; patch.metalDecay = 0.16f;
            patch.sustain = 0.12f; patch.decay = 0.22f; patch.release = 0.4f; patch.filterEnv = 0.4f; patch.filterDecay = 0.07f;
            patch.plateMix = 0.48f; patch.plateSize = 0.12f; patch.plateDecay = 0.7f; patch.drive = 0.62f; patch.driveShape = 0.5f; patch.driveBite = 0.3f;
            break;
        case 28: // Scie a ruban
            patch = material (3800.0f, 1.0f);
            patch.tuneB = 12.0f; patch.mix = 0.55f; patch.metalMix = 0.38f; patch.metalRatio = 0.71f; patch.filterPush = 0.6f; patch.resonance = 0.35f;
            patch.drive = 0.7f; patch.driveShape = 1.0f; patch.driveBite = 0.5f; patch.driveTone = 7000.0f; patch.driveMix = 0.75f; patch.sustain = 1.0f;
            patch.plateMix = 0.15f; patch.plateSize = 0.3f;
            break;
        case 29: // Chaine
            patch = material (2100.0f, 0.75f);
            patch.tuneB = 5.0f; patch.shapeB = 0.85f; patch.pulseB = 0.17f; patch.mix = 0.5f; patch.metalMix = 0.55f; patch.metalRatio = 1.71f;
            patch.metalDecay = 0.3f; patch.plateMix = 0.42f; patch.plateSize = 0.22f; patch.plateDecay = 0.45f; patch.drive = 0.5f; patch.driveBite = 0.4f;
            patch.delayMix = 0.22f; patch.delayTime = 0.11f; patch.delayFeedback = 0.45f; cycleSeconds = 0.9f;
            break;
        case 30: // Barre a mine
            patch = material (900.0f, 1.0f);
            patch.tuneA = -12.0f; patch.tuneB = -12.0f; patch.shapeA = 0.9f; patch.mix = 0.42f; patch.metalMix = 0.3f; patch.metalRatio = 2.41f;
            patch.metalDecay = 0.22f; patch.filterPush = 0.7f; patch.resonance = 0.3f; patch.filterEnv = 0.38f; patch.filterDecay = 0.12f;
            patch.drive = 0.75f; patch.driveShape = 0.5f; patch.bassSplit = 95.0f; patch.bassLevel = 2.0f; patch.sustain = 0.45f; patch.decay = 0.3f; patch.release = 0.25f;
            break;
        case 31: // Rail
            patch = material (1500.0f, 0.5f);
            patch.tuneB = 7.0f; patch.mix = 0.48f; patch.attack = 0.35f; patch.release = 2.6f; patch.sustain = 0.9f; patch.resonance = 0.42f;
            patch.plateMix = 0.75f; patch.plateSize = 0.72f; patch.plateDecay = 5.0f; patch.metalMix = 0.2f; patch.metalRatio = 1.06f;
            patch.reverbMix = 0.28f; patch.reverbDecay = 5.2f;
            break;
        case 32: // Grille
            patch = material (6200.0f, 0.75f);
            patch.shapeA = 1.0f; patch.pulseA = 0.12f; patch.shapeB = 1.0f; patch.pulseB = 0.86f; patch.tuneB = 12.0f; patch.mix = 0.44f;
            patch.metalMix = 0.7f; patch.metalMode = 0.5f; patch.metalRatio = 5.13f; patch.metalDecay = 0.8f; patch.drive = 0.35f; patch.driveBite = 0.6f;
            patch.lfoRate = 7.3f; patch.lfoMix = 0.6f; patch.chorusMix = 0.2f; patch.release = 0.35f;
            break;
        case 33: // Frottement
            patch = material (1300.0f, 0.5f);
            patch.filterMode = 0.38f; patch.attack = 0.8f; patch.release = 2.4f; patch.sustain = 1.0f; patch.mix = 0.7f; patch.motionB = 0.9f; patch.lifeB = 1.0f;
            patch.metalMix = 0.4f; patch.metalRatio = 0.93f; patch.drive = 0.4f; patch.driveBite = 0.7f; patch.driveTone = 5200.0f;
            patch.reverbMix = 0.3f; patch.reverbDecay = 4.0f;
            break;
        case 34: // Souffle de cave
            patch = material (480.0f, 0.5f);
            patch.tuneA = -12.0f; patch.attack = 1.4f; patch.release = 4.0f; patch.sustain = 1.0f; patch.mix = 0.62f; patch.detuneB = 58.0f;
            patch.resonance = 0.35f; patch.filterPush = 0.35f; patch.lfoRate = 0.11f; patch.lfoDepth = 0.35f; patch.lfoWave = 1.0f;
            patch.plateMix = 0.3f; patch.plateSize = 0.9f; patch.plateDecay = 4.0f; patch.reverbMix = 0.42f; patch.reverbDecay = 7.0f; patch.reverbDamping = 0.75f;
            break;
        case 35: // Courroie
            patch = material (1100.0f, 1.0f);
            patch.mix = 0.5f; patch.shapeB = 0.6f; patch.drive = 0.6f; patch.driveShape = 0.75f; patch.filterPush = 0.5f; patch.resonance = 0.5f;
            patch.sustain = 0.9f; patch.metalMix = 0.22f; patch.metalRatio = 0.53f; patch.release = 0.4f; cycleSeconds = 0.62f;
            break;
        case 36: // Nerf a vif
            patch = material (3100.0f, 1.0f);
            patch.tuneB = 12.0f; patch.mix = 0.4f; patch.shapeA = 0.8f; patch.pulseA = 0.3f; patch.filterPush = 0.9f; patch.resonance = 0.72f;
            patch.filterEnv = 0.25f; patch.filterDecay = 0.5f; patch.drive = 0.55f; patch.driveShape = 0.5f; patch.driveBite = 0.35f; patch.sustain = 1.0f;
            patch.delayMix = 0.16f; patch.delayTime = 0.31f;
            break;
        case 37: // Poussiere
            patch = material (4200.0f, 0.25f);
            patch.filterMode = 0.72f; patch.attack = 1.1f; patch.release = 3.2f; patch.sustain = 1.0f; patch.mix = 0.8f; patch.detuneB = 60.0f; patch.lifeB = 1.0f;
            patch.metalMix = 0.5f; patch.metalRatio = 7.02f; patch.driveTone = 3800.0f; patch.drive = 0.3f; patch.chorusMix = 0.35f; patch.chorusRate = 0.17f;
            patch.reverbMix = 0.45f; patch.reverbDecay = 6.2f;
            break;
        case 38: // Essieu
            patch = material (620.0f, 0.75f);
            patch.tuneA = -12.0f; patch.tuneB = -5.0f; patch.mix = 0.5f; patch.attack = 0.5f; patch.release = 1.8f; patch.sustain = 1.0f;
            patch.metalMix = 0.35f; patch.metalRatio = 0.37f; patch.drive = 0.72f; patch.driveShape = 0.75f; patch.driveTone = 2600.0f; patch.filterPush = 0.5f;
            patch.plateMix = 0.25f; patch.plateSize = 0.8f; patch.lfoRate = 0.23f; patch.lfoMix = 0.7f;
            break;
        case 39: // Fourmiliere
            patch = material (5200.0f, 0.5f);
            patch.densityB = 7.0f; patch.tuneB = 12.0f; patch.mix = 0.72f; patch.motionB = 1.0f; patch.lifeB = 1.0f; patch.ampMotionB = 1.0f; patch.panMotionB = 1.0f;
            patch.metalMix = 0.62f; patch.metalMode = 0.35f; patch.metalRatio = 6.3f; patch.filterMode = 0.45f; patch.drive = 0.38f; patch.driveBite = 0.5f;
            patch.lfoRate = 9.5f; patch.lfoShape = 0.7f; patch.lfoPoly = 1.0f; patch.reverbMix = 0.15f;
            break;
        case 40: // Charniere
            patch = material (1500.0f, 1.0f);
            patch.densityB = 1.0f; patch.shapeB = 0.95f; patch.pulseB = 0.1f; patch.mix = 0.58f; patch.attack = 0.4f; patch.release = 1.4f; patch.sustain = 0.9f;
            patch.resonance = 0.82f; patch.filterPush = 0.4f; patch.filterMode = 0.25f; patch.plateMix = 0.3f; patch.plateSize = 0.5f;
            patch.reverbMix = 0.25f; patch.reverbDecay = 3.6f; cycleSeconds = 5.6f;
            break;
        default: break;
    }
    if (index == 2 || index == 16 || index == 17 || index == 18)
    {
        patch.chorusMix = 0.22f; patch.chorusRate = 0.38f;
        patch.reverbMix = 0.21f; patch.reverbDecay = 3.2f;
    }
    else if (index == 13 || index == 14 || index == 24)
    {
        patch.reverbMix = 0.17f; patch.reverbDecay = 1.8f;
    }

    const juce::String family (juce::String::fromUTF8 (catalogue()[static_cast<size_t> (index)].family));
    if (index > 0 && index < 25)
    {
        // 0.14: the first sounds receive the living swarms, the new filters and a low end kept clean.
        if (family == "Basses")
        {
            patch.lifeB = 0.12f; patch.bassSplit = 95.0f; patch.filterCharacter = index == 8 ? 1.0f : 0.5f; patch.filterPush = 0.25f;
            sound.voiceMode = index == 9 ? anks::VoiceMode::legato : anks::VoiceMode::poly;
            patch.glide = index == 9 ? 0.055f : 0.0f;
        }
        else if (family == "Leads")
        {
            patch.lifeA = patch.lifeB = 0.4f; patch.filterCharacter = index == 4 ? 1.0f : 0.25f; patch.filterPush = 0.3f;
            sound.voiceMode = index == 12 ? anks::VoiceMode::legato : anks::VoiceMode::poly;
            patch.glide = index == 12 ? 0.09f : 0.0f;
        }
        else if (family == "Plucks") { patch.lifeA = patch.lifeB = 0.22f; patch.filterCharacter = index == 14 ? 0.0f : 0.5f; }
        else if (family == "Nappes") { patch.lifeA = 0.55f; patch.lifeB = 0.8f; patch.filterCharacter = 0.35f; }
        else if (family == "Accords") { patch.lifeA = 0.4f; patch.lifeB = 0.55f; }
        else { patch.lifeB = 0.4f; patch.bassSplit = 90.0f; patch.filterCharacter = 0.5f; }
        if (index == 8) patch.driveShape = 0.35f;
        if (index == 23) { patch.driveShape = 0.5f; patch.filterCharacter = 1.0f; }
        sound.destinations[1] = index == 6 ? 5 : 2;
        sound.sources[1] = index == 6 ? 4 : (index == 4 ? 3 : 1);
    }
    if (index == 0)
        patch.voiceFilter = 1.0f;

    if (index >= 25)
    {
        placeGestures (sound);
        constexpr std::array<std::array<float, 2>, 16> places {{ { 0.12f, 0.35f }, { 0.1f, 0.5f }, { 0.05f, 0.2f }, { 0.75f, 0.2f },
            { 0.35f, 0.2f }, { 0.12f, 0.1f }, { 0.3f, 0.85f }, { 0.4f, 0.4f }, { 0.85f, 0.35f }, { 0.6f, 0.85f }, { 0.65f, 0.15f },
            { 0.5f, 0.35f }, { 0.75f, 0.7f }, { 0.7f, 0.45f }, { 0.8f, 0.25f }, { 0.45f, 0.75f } }};
        sound.morphX = places[static_cast<size_t> (index - 25)][0];
        sound.morphY = places[static_cast<size_t> (index - 25)][1];
    }
    else
    {
        auto corner = patch;
        sound.corners[0] = corner;
        corner.detuneA = std::clamp (patch.detuneA + 21.0f, 0.0f, 60.0f);
        corner.detuneB = std::clamp (patch.detuneB + 17.0f, 0.0f, 60.0f);
        corner.widthA = 1.0f; corner.widthB = 1.0f;
        sound.corners[1] = corner;
        corner = patch;
        corner.cutoff = std::max (100.0f, patch.cutoff * 0.35f);
        corner.centerA = 0.84f;
        sound.corners[2] = corner;
        corner.shapeB = 0.8f; corner.pulseB = 0.22f; corner.panMotionB = 0.65f;
        corner.cutoff = std::min (18000.0f, patch.cutoff * 1.7f);
        sound.corners[3] = corner;
        sound.cornerNames = { juce::String::fromUTF8 ("DÉPART"), "LARGE", "SOMBRE", "OUVERT" };
    }
    balance (sound, index);
    return sound;
}

namespace
{
// Decibels for the sound itself, then for its corners A to D. Set by loudness measurement,
// so that browsing the list or sweeping the pad never jumps in volume.
void balance (Sound& sound, int index)
{
    static constexpr std::array<std::array<float, 5>, 41> gains {{
        { 0.5f, 0.5f, -0.9f, -1.3f, -0.5f },
        { 3.0f, 3.0f, 1.7f, 3.1f, 3.0f },
        { 2.5f, 2.5f, 1.7f, 3.0f, 2.5f },
        { 11.4f, 11.4f, 10.8f, 11.7f, 9.5f },
        { -2.7f, -2.7f, -2.7f, -2.3f, -2.4f },
        { 1.7f, 1.7f, 0.3f, 2.2f, 3.9f },
        { 5.3f, 5.3f, 4.7f, 3.9f, 6.8f },
        { 4.5f, 4.5f, 4.4f, 3.8f, 4.7f },
        { 4.6f, 4.6f, 2.6f, 5.8f, 3.5f },
        { 3.5f, 3.5f, 2.4f, 3.6f, 4.5f },
        { 0.2f, 0.2f, -0.4f, 1.2f, 0.9f },
        { 2.4f, 2.4f, 2.4f, 3.4f, 3.6f },
        { 4.1f, 4.1f, 4.0f, 4.8f, 3.4f },
        { 14.7f, 14.7f, 14.4f, 16.0f, 13.6f },
        { 8.6f, 8.6f, 7.9f, 5.8f, 10.2f },
        { 6.5f, 6.5f, 5.8f, 6.5f, 5.1f },
        { 3.0f, 3.0f, 2.7f, 4.0f, 3.0f },
        { 9.3f, 9.3f, 9.5f, 7.0f, 8.2f },
        { 4.6f, 4.6f, 4.6f, 2.1f, 6.2f },
        { -3.4f, -3.4f, -3.2f, -3.4f, -3.0f },
        { -4.2f, -4.2f, -3.6f, -4.1f, -3.6f },
        { -1.0f, -1.0f, -1.0f, -1.3f, -0.8f },
        { 6.3f, 6.3f, 6.0f, 5.0f, 8.1f },
        { -1.4f, -1.4f, -1.4f, -0.9f, -1.3f },
        { 2.7f, 2.7f, 3.0f, 4.2f, 3.4f },
        { 8.8f, 11.8f, 4.3f, 11.0f, 10.5f },
        { 8.7f, 15.2f, 0.5f, 13.0f, 10.0f },
        { 3.4f, 4.6f, -1.4f, 8.1f, 7.7f },
        { -2.1f, 0.0f, 0.6f, 1.3f, 0.3f },
        { 8.2f, 11.7f, 1.3f, 10.1f, 11.2f },
        { 0.3f, 1.0f, -1.2f, 4.2f, 3.3f },
        { 7.4f, 14.7f, 0.9f, 1.7f, 12.8f },
        { 5.8f, 7.7f, -2.7f, 6.6f, 9.0f },
        { 5.0f, 12.1f, 3.3f, 2.9f, 6.1f },
        { 6.1f, 10.5f, 1.4f, 4.7f, 7.8f },
        { -1.8f, 0.5f, -2.6f, 3.0f, 2.2f },
        { -1.4f, 0.6f, -1.8f, 3.6f, 2.4f },
        { 18.5f, 24.0f, 5.5f, 17.9f, 9.3f },
        { -0.5f, 4.0f, 0.4f, 5.3f, 5.2f },
        { 0.6f, 9.2f, -3.0f, -2.5f, 0.3f },
        { 10.8f, 13.6f, 6.2f, 11.3f, 11.7f }
    }};
    const auto& gain = gains[static_cast<size_t> (index)];
    sound.patch.soundGain = gain[0];
    for (size_t i = 0; i < sound.corners.size(); ++i)
        sound.corners[i].soundGain = gain[i + 1];
}
}

juce::File userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ANKS Labs").getChildFile ("SWARM");
}

juce::Array<juce::File> userSounds()
{
    auto files = userFolder().findChildFiles (juce::File::findFiles, true, "*.swarm");
    files.sort();
    return files;
}

static juce::File favouritesFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("ANKS Labs")
        .getChildFile ("SWARM").getChildFile ("favoris.txt");
}

juce::StringArray loadFavourites()
{
    juce::StringArray names;
    favouritesFile().readLines (names);
    names.removeEmptyStrings();
    return names;
}

void saveFavourites (const juce::StringArray& names)
{
    const auto file = favouritesFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (names.joinIntoString ("\n"));
}
}
