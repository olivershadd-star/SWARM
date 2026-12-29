#pragma once

#include <JuceHeader.h>
#include "DSP/SwarmEngine.h"

// Catalogue of the factory sounds: name, shelf and character. The sounds themselves are built in PresetLibrary.cpp.
namespace presets
{
enum Trait { dark = 1, dirty = 2, slow = 4 };

struct Entry
{
    const char* name;
    const char* family;
    int traits;
};

const std::vector<Entry>& catalogue();
juce::StringArray families();

struct Sound
{
    anks::Patch patch;
    std::array<anks::Patch, 4> corners;
    std::array<juce::String, 4> cornerNames;
    anks::OscillatorLayout layout {};
    anks::VoiceMode voiceMode = anks::VoiceMode::poly;
    std::array<int, 2> sources { 0, 1 }, destinations { 0, 2 };
    float cycleSeconds = 0.0f;     // First curve, 0 when it rests.
    bool morphing = false;
    float morphX = 0.5f, morphY = 0.5f;
};

Sound build (int index);
int auditionNote (int index);

juce::File userFolder();
juce::Array<juce::File> userSounds();
juce::StringArray loadFavourites();
void saveFavourites (const juce::StringArray&);
}
