#pragma once
#include "PluginProcessor.h"
#include "AnksLook.h"
#include <functional>

// The three pages around the synth: sequencer, mixer and song.
class StudioPage : public juce::Component
{
public:
    enum class Place { synth, sequencer, mixer, loops, song };
    virtual void refresh() = 0;             // called thirty times a second while visible
    virtual void opened() {}
    virtual void closed() {}
    virtual bool canUndo() const { return false; }
    virtual void undo() {}
    std::function<void (Place)> go;         // opens another page
};

std::unique_ptr<StudioPage> createSequencerPage (SwarmProcessor&);
std::unique_ptr<StudioPage> createMixerPage (SwarmProcessor&);
std::unique_ptr<StudioPage> createSongPage (SwarmProcessor&);

// Lists everything a sequencer knob or a long curve can move.
void addTargets (juce::PopupMenu&, const Studio&, int current, bool withVolumes);

void openLoopList (StudioPage& mixer);
void openWave (StudioPage& sequencer, int track);
void onWave (StudioPage& mixer, std::function<void (int)> open);
