#include "../Source/DSP/SwarmEngine.h"
#include <cmath>
#include <iostream>

int main()
{
    for (const int sampleRate : {8000, 44100, 48000, 96000})
    {
        for (const auto quality : {anks::Quality::eco, anks::Quality::precise})
        {
            anks::SwarmEngine synth;
            synth.setQuality (quality);
            synth.setVoiceLimit (anks::maxPolyphony);
            anks::Patch patch;
            patch.detuneA = patch.detuneB = 60.0f;
            patch.widthA = patch.widthB = patch.motionA = patch.motionB = 1.0f;
            patch.shapeA = 1.0f;
            patch.shapeB = 0.65f;
            patch.centerA = 1.0f;
            patch.centerB = 0.0f;
            patch.pulseA = 0.08f;
            patch.pulseB = 0.92f;
            patch.voiceFilter = 0.8f;
            patch.filterEnv = 0.65f;
            patch.keyTrack = 1.0f;
            patch.filterMode = 0.7f;
            patch.sustain = 0.38f;
            patch.chorusMix = 0.7f;
            patch.chorusRate = 4.0f;
            patch.chorusDepth = 1.0f;
            patch.reverbMix = 0.78f;
            patch.reverbDecay = 8.0f;
            patch.reverbDamping = 0.0f;
            patch.cutoff = 18000.0f;
            patch.resonance = patch.drive = patch.output = 1.0f;
            patch.lfoRate = 12.0f;
            patch.lfoDepth = patch.lfoPoly = patch.lfoWave = patch.lfoShape = 1.0f;
            patch.lfoMix = -0.75f;
            patch.delayMix = 0.45f;
            patch.delayFeedback = 0.78f;
            patch.attack = 0.005f;
            patch.release = 0.03f;
            synth.setPatch (patch);
            synth.prepare (sampleRate);
            for (int n = 0; n < anks::maxPolyphony; ++n)
                synth.noteOn (92 + n, 1.0f);
            synth.setPitchBend (16383);
            synth.setSustainPedal (true);

            float peak = 0.0f;
            for (int i = 0; i < sampleRate / 2; ++i)
            {
                if (i == sampleRate / 4)
                {
                    for (int n = 0; n < anks::maxPolyphony; ++n)
                        synth.noteOff (92 + n);
                    synth.setVoiceLimit (4);
                }
                float l, r;
                synth.renderSample (l, r);
                if (! std::isfinite (l) || ! std::isfinite (r))
                {
                    std::cerr << "DSP produced a non-finite sample at " << sampleRate << " Hz\n";
                    return 1;
                }
                peak = std::max ({peak, std::abs (l), std::abs (r)});
            }
            if (synth.getActiveVoiceCount() > 4 || !(peak > 0.0f && peak <= 1.0001f))
            {
                std::cerr << "DSP voice budget or peak out of bounds at " << sampleRate << " Hz\n";
                return 1;
            }
            std::cout << sampleRate << " Hz / " << (quality == anks::Quality::eco ? "Eco" : "Precise")
                      << " / 16 to 4 voices: peak " << peak << '\n';
        }
    }
}
