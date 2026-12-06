#pragma once

// ANKS Labs SWARM / 01 -- JUCE-independent real-time DSP core.
// Copyright (c) 2026 ANKS Labs. Private development prototype.
// No heap allocation or locks in the audio rendering path.

#include "BandLimited.h"
#include "SpaceEffects.h"
#include <algorithm>
#include <array>
#include <vector>
#include <cmath>
#include <cstdint>

namespace anks
{
constexpr int maxPolyphony = 16;
constexpr int defaultPolyphony = 8;
inline constexpr std::array<int, 6> voiceBudgets { 1, 2, 4, 8, 12, 16 };
constexpr int oscillatorsPerSwarm = 7;

inline float clamp01 (float x) noexcept { return std::clamp (x, 0.0f, 1.0f); }
inline float lerp (float a, float b, float x) noexcept { return a + (b - a) * x; }

struct Patch
{
    float detuneA = 15.0f;   // cents, 0..60
    float widthA = 0.65f;    // stereo width, 0..1
    float motionA = 0.17f;   // 0..1
    float detuneB = 29.0f;
    float widthB = 0.83f;
    float motionB = 0.30f;
    float mix = 0.42f;       // B proportion: 0..1
    float cutoff = 9500.0f;  // Hz, 100..18000
    float resonance = 0.12f; // 0..1
    float drive = 0.10f;     // 0..1
    float attack = 0.015f;   // s, 0.005..3
    float release = 0.70f;   // s, 0.03..8
    float output = 0.78f;    // 0..1
    float tuneA = 0.0f;
    float densityA = 7.0f;
    float shapeA = 0.0f;
    float tuneB = 0.0f;
    float densityB = 7.0f;
    float shapeB = 0.0f;
    float lfoRate = 0.4f;
    float lfoDepth = 0.0f;
    float delayMix = 0.0f;
    float delayTime = 0.28f;
    float delayFeedback = 0.32f;
    float lfoMix = 0.0f;
    float lfoShape = 0.0f;
    float lfoDetune = 0.0f;
    float lfoWave = 0.0f;
    float lfoPoly = 0.0f;
    float velocityShape = 0.0f;
    float wheelCutoff = 0.0f;
    float centerA = 0.5f, pulseA = 0.5f;
    float centerB = 0.5f, pulseB = 0.5f;
    float decay = 0.30f, sustain = 1.0f;
    float voiceFilter = 0.0f, filterDecay = 0.24f, filterEnv = 0.0f;
    float filterMode = 0.0f, keyTrack = 0.0f;
    float spreadA = 0.0f, panMotionA = 0.0f, ampMotionA = 0.0f;
    float spreadB = 0.0f, panMotionB = 0.0f, ampMotionB = 0.0f;
    float routeDepth1 = 0.0f, routeDepth2 = 0.0f;
    float chorusMix = 0.0f, chorusRate = 0.62f, chorusDepth = 0.48f;
    float reverbMix = 0.0f, reverbDecay = 1.7f, reverbDamping = 0.54f;
};

// Append fields to preserve the indexes in existing scenes.
inline constexpr std::array<float Patch::*, 56> patchFields {
    &Patch::detuneA, &Patch::widthA, &Patch::motionA,
    &Patch::detuneB, &Patch::widthB, &Patch::motionB,
    &Patch::mix, &Patch::cutoff, &Patch::resonance, &Patch::drive, &Patch::attack, &Patch::release, &Patch::output,
    &Patch::tuneA, &Patch::densityA, &Patch::shapeA, &Patch::tuneB, &Patch::densityB, &Patch::shapeB,
    &Patch::lfoRate, &Patch::lfoDepth, &Patch::delayMix, &Patch::delayTime, &Patch::delayFeedback,
    &Patch::lfoMix, &Patch::lfoShape, &Patch::lfoDetune, &Patch::lfoWave, &Patch::lfoPoly,
    &Patch::velocityShape, &Patch::wheelCutoff,
    &Patch::centerA, &Patch::pulseA, &Patch::centerB, &Patch::pulseB,
    &Patch::decay, &Patch::sustain, &Patch::voiceFilter, &Patch::filterDecay, &Patch::filterEnv,
    &Patch::filterMode, &Patch::keyTrack, &Patch::spreadA, &Patch::panMotionA, &Patch::ampMotionA,
    &Patch::spreadB, &Patch::panMotionB, &Patch::ampMotionB, &Patch::routeDepth1, &Patch::routeDepth2,
    &Patch::chorusMix, &Patch::chorusRate, &Patch::chorusDepth, &Patch::reverbMix, &Patch::reverbDecay, &Patch::reverbDamping
};

inline float swarmCenterGain (float center) noexcept { return 0.02f + 1.96f * center; }

// Four-corner interpolation. Filter frequency is interpolated logarithmically,
// all other parameters linearly. Snapshots are not audio buffers.
inline Patch interpolateScenes (const std::array<Patch, 4>& s, float x, float y) noexcept
{
    x = clamp01 (x);
    y = clamp01 (y);
    const float wA = (1.0f - x) * (1.0f - y);
    const float wB = x * (1.0f - y);
    const float wC = (1.0f - x) * y;
    const float wD = x * y;
    Patch p;
    for (const auto field : patchFields)
        p.*field = wA * s[0].*field + wB * s[1].*field + wC * s[2].*field + wD * s[3].*field;
    p.cutoff = std::exp (wA * std::log (std::max (s[0].cutoff, 10.0f))
                       + wB * std::log (std::max (s[1].cutoff, 10.0f))
                       + wC * std::log (std::max (s[2].cutoff, 10.0f))
                       + wD * std::log (std::max (s[3].cutoff, 10.0f)));
    return p;
}

struct VoiceRoute
{
    enum Source { envelope, velocity, lfo, wheel, variation };
    enum Destination { cutoff, shapeA, shapeB, mix, detune, pulse };
    Source source = envelope;
    Destination destination = cutoff;
};
using VoiceRoutes = std::array<VoiceRoute, 2>;

struct OscillatorEdit
{
    float semitones = 0.0f;
    float pan = 0.0f;
    float gain = 1.0f;
};
using OscillatorBank = std::array<OscillatorEdit, oscillatorsPerSwarm>;
using OscillatorLayout = std::array<OscillatorBank, 2>;

class SwarmEngine
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = static_cast<float> (std::max (newSampleRate, 8000.0));
        tables = &BandLimitedTables::shared();
        smoothingLength = static_cast<int> (sampleRate * 0.18f);
        stealFade = -std::expm1 (-1.0f / (sampleRate * 0.0015f));
        previousDriveInput.fill (0.0f);
        wheelCurrent = wheelTarget = 0.0f;
        smoothedQuality = qualityMixTarget;
        cutoffForHeadroom = -1.0f;
        for (size_t bank = 0; bank < motionSteps.size(); ++bank)
            for (size_t i = 0; i < motionSteps[bank].size(); ++i)
                motionSteps[bank][i] = (0.08f + static_cast<float> (i + 1) * 0.037f
                                         + (bank == 1 ? 0.023f : 0.0f)) / sampleRate;
        smoothingAlpha = 1.0f - std::exp (-1.0f / (0.012f * static_cast<float> (sampleRate)));
        levelSmoothingAlpha = -std::expm1 (-1.0f / (0.004f * static_cast<float> (sampleRate)));
        allNotesOff();
        ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0f;
        filterUpdateCountdown = 0;
        cachedAttack = cachedRelease = cachedDecay = cachedFilterDecay = cachedDrive = -1.0f;
        cachedResonance = -1.0f;
        lfoPhase = 0.0f;
        delayWrite = 0;
        const auto capacity = static_cast<size_t> (sampleRate * 0.8) + 4;
        delayLeft.assign (capacity, 0.0f);
        delayRight.assign (capacity, 0.0f);
        space.prepare (sampleRate);
        current = target;
        oscillatorCurrent = oscillatorTargets;
        oscillatorRamp = 0;
        smoothingRemaining = 0;
        pitchFactor.fill (1.0f);
    }

    void setPatch (const Patch& patch) noexcept
    {
        for (const auto field : patchFields)
        {
            if (target.*field != patch.*field)
            {
                target = patch;
                smoothingRemaining = smoothingLength;
                return;
            }
        }
    }

    void setOscillatorLayout (const OscillatorLayout& layout) noexcept
    {
        for (size_t bank = 0; bank < layout.size(); ++bank)
            for (size_t slot = 0; slot < layout[bank].size(); ++slot)
            {
                const auto& edit = layout[bank][slot];
                auto& dest = oscillatorTargets[bank][slot];
                const auto& previous = oscillatorEdits[bank][slot];
                if (edit.semitones != previous.semitones || edit.pan != previous.pan || edit.gain != previous.gain)
                {
                    dest = edit;
                    dest.semitones = std::exp2 (edit.semitones / 12.0f);
                    oscillatorEdits[bank][slot] = edit;
                    oscillatorRamp = smoothingLength;
                }
            }
    }

    void setVoiceRoutes (VoiceRoutes routes) noexcept { voiceRoutes = routes; }

    void setQuality (Quality quality) noexcept
    {
        qualityMixTarget = quality == Quality::precise ? 1.0f : 0.0f;
    }

    float getFilterCutoff() const noexcept { return filterCutoff; }

    void setVoiceLimit (int voices) noexcept
    {
        voiceLimit = std::clamp (voices, 1, maxPolyphony);
        while (activeCount > voiceLimit)
        {
            const int position = selectVoiceToSteal();
            retireVoice (voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (position)])]);
            removeActiveVoice (position);
        }
    }

    int getActiveVoiceCount() const noexcept { return activeCount; }

    void noteOn (int midiNote, float velocity, int midiChannel = 1) noexcept
    {
        midiNote = std::clamp (midiNote, 0, 127);
        const int channel = std::clamp (midiChannel, 1, 16) - 1;
        velocity = clamp01 (velocity);
        if (velocity <= 0.0f) { noteOff (midiNote, midiChannel); return; }

        int selected = 0;
        if (activeCount < voiceLimit)
        {
            while (voicePool[static_cast<size_t> (selected)].active)
                ++selected;
            // Keep accumulation order independent of voice removal and slot reuse.
            auto end = activeVoices.begin() + activeCount;
            const auto insert = std::lower_bound (activeVoices.begin(), end, selected);
            std::move_backward (insert, end, end + 1);
            *insert = selected;
            ++activeCount;
        }
        else
        {
            selected = activeVoices[static_cast<size_t> (selectVoiceToSteal())];
            retireVoice (voicePool[static_cast<size_t> (selected)]);
        }

        auto& v = voicePool[static_cast<size_t> (selected)];
        v = Voice {};
        v.active = true;
        v.held = true;
        v.note = midiNote;
        v.channel = channel;
        v.serial = ++noteSerial;
        v.variation = 2.0f * static_cast<float> ((v.serial * 73u) % 257u) / 256.0f - 1.0f;
        v.baseFrequency = 440.0f * std::exp2 ((static_cast<float> (midiNote) - 69.0f) / 12.0f);
        v.velocity = velocity;
        v.lfoPhase = static_cast<float> ((midiNote * 31 + selected * 19) % 127) / 127.0f;
        // Deterministic phase offsets preserve a repeatable stereo image.
        for (int b = 0; b < 2; ++b)
            for (int o = 0; o < oscillatorsPerSwarm; ++o)
            {
                auto& osc = v.osc[b][o];
                const float seed = static_cast<float> ((midiNote * 17 + selected * 29 + b * 37 + o * 71) % 997) / 997.0f;
                osc.phase = seed;
                osc.motionPhase = seed * 0.73f + static_cast<float> (o) / static_cast<float> (oscillatorsPerSwarm);
                osc.motionPhase -= std::floor (osc.motionPhase);
            }
    }

    void noteOff (int midiNote, int midiChannel = 1) noexcept
    {
        const int channel = std::clamp (midiChannel, 1, 16) - 1;
        Voice* oldest = nullptr;
        for (int i = 0; i < activeCount; ++i)
        {
            auto& v = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])];
            if (v.held && v.note == midiNote && v.channel == channel
                && (oldest == nullptr || v.serial < oldest->serial))
                oldest = &v;
        }
        if (oldest != nullptr)
        {
            oldest->held = false;
            oldest->sustained = sustainPedal[static_cast<size_t> (channel)];
        }
    }

    void setSustainPedal (bool down, int midiChannel = 1) noexcept
    {
        const int channel = std::clamp (midiChannel, 1, 16) - 1;
        sustainPedal[static_cast<size_t> (channel)] = down;
        if (! down)
            for (int i = 0; i < activeCount; ++i)
            {
                auto& v = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])];
                if (v.channel == channel)
                    v.sustained = false;
            }
    }

    void setPitchBend (int value, int midiChannel = 1) noexcept
    {
        const auto channel = static_cast<size_t> (std::clamp (midiChannel, 1, 16) - 1);
        pitchFactor[channel] = std::exp2 (((std::clamp (value, 0, 16383) - 8192) / 8192.0f) * (2.0f / 12.0f));
    }

    void setModWheel (int value) noexcept
    {
        wheelTarget = static_cast<float> (std::clamp (value, 0, 127)) / 127.0f;
    }

    void allNotesOff (int midiChannel = 0) noexcept
    {
        if (midiChannel == 0)
        {
            activeCount = 0;
            for (auto& v : voicePool) v.active = false;
            sustainPedal.fill (false);
            retiredL = retiredR = 0.0f;
            return;
        }
        const int channel = std::clamp (midiChannel, 1, 16) - 1;
        sustainPedal[static_cast<size_t> (channel)] = false;
        for (int i = activeCount - 1; i >= 0; --i)
            if (voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])].channel == channel)
                removeActiveVoice (i);
    }

    void renderSample (float& outputLeft, float& outputRight) noexcept
    {
        if (tables == nullptr)
        {
            outputLeft = outputRight = 0.0f;
            return;
        }
        if (oscillatorRamp > 0)
        {
            for (size_t bank = 0; bank < oscillatorCurrent.size(); ++bank)
                for (size_t slot = 0; slot < oscillatorCurrent[bank].size(); ++slot)
                {
                    auto& value = oscillatorCurrent[bank][slot];
                    const auto& dest = oscillatorTargets[bank][slot];
                    value.semitones = lerp (value.semitones, dest.semitones, smoothingAlpha);
                    value.pan = lerp (value.pan, dest.pan, smoothingAlpha);
                    value.gain = lerp (value.gain, dest.gain, smoothingAlpha);
                }
            if (--oscillatorRamp == 0)
                oscillatorCurrent = oscillatorTargets;
        }
        if (smoothingRemaining > 0)
        {
            smoothPatch();
            if (--smoothingRemaining == 0)
                current = target;
        }
        if (smoothedQuality != qualityMixTarget)
        {
            smoothedQuality += (qualityMixTarget - smoothedQuality) * levelSmoothingAlpha;
            if (std::abs (qualityMixTarget - smoothedQuality) < 0.00002f)
                smoothedQuality = qualityMixTarget;
        }

        if (wheelCurrent != wheelTarget)
        {
            wheelCurrent += (wheelTarget - wheelCurrent) * levelSmoothingAlpha;
            if (std::abs (wheelTarget - wheelCurrent) < 0.00002f)
                wheelCurrent = wheelTarget;
        }
        const float lfoStep = current.lfoRate / sampleRate;
        advancePhase (lfoPhase, lfoStep);
        if (--filterUpdateCountdown <= 0) { updateFilter(); filterUpdateCountdown = 16; }

        float outL = retiredL, outR = retiredR;
        float noteOutL = retiredL, noteOutR = retiredR;
        retiredL *= 1.0f - stealFade;
        retiredR *= 1.0f - stealFade;
        if (std::abs (retiredL) < 1.0e-8f) retiredL = 0.0f;
        if (std::abs (retiredR) < 1.0e-8f) retiredR = 0.0f;
        if (current.attack != cachedAttack)
        {
            cachedAttack = current.attack;
            attackCoef = 1.0f - std::exp (-1.0f / (std::max (0.005f, current.attack) * sampleRate));
        }
        if (current.release != cachedRelease)
        {
            cachedRelease = current.release;
            releaseCoef = 1.0f - std::exp (-1.0f / (std::max (0.03f, current.release) * sampleRate));
        }

        if (current.decay != cachedDecay)
        {
            cachedDecay = current.decay;
            decayCoef = -std::expm1 (-1.0f / (std::max (0.008f, current.decay) * sampleRate));
        }
        if (current.filterDecay != cachedFilterDecay)
        {
            cachedFilterDecay = current.filterDecay;
            filterDecayCoef = -std::expm1 (-1.0f / (std::max (0.008f, current.filterDecay) * sampleRate));
        }
        const bool filterVoices = current.voiceFilter > 0.0001f;
        const std::array<float, 2> routeDepth { current.routeDepth1, current.routeDepth2 };
        const bool useRoutes = std::abs (routeDepth[0]) + std::abs (routeDepth[1]) > 0.0001f;
        const bool toneActive = filterVoices || useRoutes;
        const bool oscillatorModulation = activeCount != 0
            && (current.lfoMix != 0.0f || current.lfoShape != 0.0f || current.lfoDetune != 0.0f);
        const float commonLfo = oscillatorModulation ? lfo (lfoPhase) : 0.0f;

        for (int vi = 0; vi < activeCount;)
        {
            const auto index = static_cast<size_t> (activeVoices[static_cast<size_t> (vi)]);
            auto& v = voicePool[index];
            const bool isHeld = v.held || v.sustained;
            if (isHeld)
            {
                const bool legacy = current.sustain >= 0.99999f;
                const auto level = legacy || v.attacking ? 1.0f : current.sustain;
                v.envelope += (level - v.envelope) * (legacy || v.attacking ? attackCoef : decayCoef);
                if (v.envelope >= 0.95f)
                    v.attacking = false;
            }
            else
            {
                v.envelope -= v.envelope * releaseCoef;
            }
            const auto tone = toneActive ? v.toneEnvelope : 0.0f;
            v.toneEnvelope -= v.toneEnvelope * filterDecayCoef;
            if (! isHeld && v.envelope < 0.00008f)
            {
                removeActiveVoice (vi);
                continue;
            }

            float mix = current.mix;
            float detuneA = current.detuneA, detuneB = current.detuneB;
            float shapeA = current.shapeA, shapeB = current.shapeB;
            float noteLfo = 0.0f, cutoffOffset = 0.0f, pulseOffset = 0.0f;
            if ((oscillatorModulation && current.lfoPoly > 0.0f) || useRoutes)
            {
                advancePhase (v.lfoPhase, lfoStep);
                noteLfo = lfo (v.lfoPhase);
            }
            if (oscillatorModulation)
            {
                float voiceLfo = commonLfo;
                if (current.lfoPoly > 0.0f)
                    voiceLfo = lerp (commonLfo, noteLfo, current.lfoPoly);
                mix = clamp01 (mix + voiceLfo * current.lfoMix * (2.0f * mix * (1.0f - mix)));
                const float detuneOffset = voiceLfo * current.lfoDetune * 36.0f;
                detuneA = std::clamp (detuneA + detuneOffset, 0.0f, 60.0f);
                detuneB = std::clamp (detuneB + detuneOffset, 0.0f, 60.0f);
                const float shapeOffset = voiceLfo * current.lfoShape;
                shapeA += shapeOffset;
                shapeB -= shapeOffset;
            }
            if (current.velocityShape != 0.0f)
            {
                const float shapeOffset = (2.0f * v.velocity - 1.0f) * current.velocityShape;
                shapeA += shapeOffset;
                shapeB += shapeOffset;
            }

            if (useRoutes)
            {
                const std::array<float, 5> sources { tone, v.velocity, noteLfo, wheelCurrent, v.variation };
                for (size_t route = 0; route < voiceRoutes.size(); ++route)
                {
                    const auto& link = voiceRoutes[route];
                    const float value = routeDepth[route] * sources[static_cast<size_t> (link.source)];
                    switch (link.destination)
                    {
                        case VoiceRoute::cutoff: cutoffOffset += 3.0f * value; break;
                        case VoiceRoute::shapeA: shapeA += value; break;
                        case VoiceRoute::shapeB: shapeB += value; break;
                        case VoiceRoute::mix: mix = clamp01 (mix + value); break;
                        case VoiceRoute::detune: detuneA += 36.0f * value; detuneB += 36.0f * value; break;
                        case VoiceRoute::pulse: pulseOffset += 0.42f * value; break;
                    }
                }
            }

            const float frequency = v.baseFrequency * pitchFactor[static_cast<size_t> (v.channel)];
            float aL = 0.0f, aR = 0.0f, bL = 0.0f, bR = 0.0f;
            renderBank (v.osc[0], frequency * pitchA, detuneA, current.widthA, current.motionA,
                        current.densityA, clamp01 (shapeA), current.centerA, std::clamp (current.pulseA + pulseOffset, 0.08f, 0.92f),
                        current.spreadA, current.panMotionA, current.ampMotionA, aL, aR, 0, mix < 1.0f);
            renderBank (v.osc[1], frequency * pitchB, detuneB, current.widthB, current.motionB,
                        current.densityB, clamp01 (shapeB), current.centerB, std::clamp (current.pulseB + pulseOffset, 0.08f, 0.92f),
                        current.spreadB, current.panMotionB, current.ampMotionB, bL, bR, 1, mix > 0.0f);
            const float gain = v.envelope * (0.28f + 0.72f * v.velocity);
            v.lastL = (aL * (1.0f - mix) + bL * mix) * gain;
            v.lastR = (aR * (1.0f - mix) + bR * mix) * gain;
            outL += v.lastL;
            outR += v.lastR;
            if (filterVoices)
            {
                filterNote (v, tone, cutoffOffset);
                noteOutL += v.lastL;
                noteOutR += v.lastR;
            }
            else
            {
                v.filterCountdown = 0;
            }
            ++vi;
        }

        // Voice normalization keeps chords usable without drastic level jumps.
        outL *= 0.25f;
        outR *= 0.25f;
        if (filterVoices && current.voiceFilter >= 0.9999f)
        {
            outL = noteOutL * 0.25f;
            outR = noteOutR * 0.25f;
        }
        else
        {
            outL = lowpass (outL, 0);
            outR = lowpass (outR, 1);
            if (filterVoices)
            {
                outL = lerp (outL, noteOutL * 0.25f, current.voiceFilter);
                outR = lerp (outR, noteOutR * 0.25f, current.voiceFilter);
            }
        }

        if (current.drive != cachedDrive)
        {
            cachedDrive = current.drive;
            saturation = 1.0f + 11.0f * current.drive * current.drive;
            makeup = 1.0f / std::tanh (saturation);
        }
        const float driveAA = smoothedQuality * clamp01 ((current.drive - 0.25f) * 2.0f);
        outL = saturate (outL, previousDriveInput[0], driveAA);
        outR = saturate (outR, previousDriveInput[1], driveAA);
        space.processChorus (outL, outR, current.chorusMix, current.chorusRate, current.chorusDepth);
        applyDelay (outL, outR);
        space.processRoom (outL, outR, current.reverbMix, current.reverbDecay, current.reverbDamping);
        outputLeft = outL * current.output;
        outputRight = outR * current.output;
    }

private:
    const BandLimitedTables* tables = nullptr;
    float lfoPhase = 0.0f;
    float wheelCurrent = 0.0f, wheelTarget = 0.0f;
    float pitchA = 1.0f, pitchB = 1.0f;
    float qualityMixTarget = 0.0f, smoothedQuality = 0.0f;
    std::array<float, 2> previousDriveInput {};
    std::vector<float> delayLeft, delayRight;
    SpaceEffects space;
    size_t delayWrite = 0;

    static void advancePhase (float& phase, float step) noexcept
    {
        phase += step;
        if (phase >= 1.0f)
            phase -= step < 1.0f ? 1.0f : std::floor (phase);
    }

    float lfo (float phase) const noexcept
    {
        const float tri = triangle (phase);
        if (current.lfoWave <= 0.0f || tables == nullptr)
            return tri;
        const float shifted = phase < 0.25f ? phase + 0.75f : phase - 0.25f;
        return lerp (tri, tables->sine (shifted), current.lfoWave);
    }

    float saturate (float source, float& previous, float antialias) const noexcept
    {
        const float input = source * saturation;
        const float direct = input == 0.0f ? 0.0f : std::tanh (input);
        const auto earlier = previous;
        previous = input;
        if (antialias <= 0.0f || tables == nullptr || (input == 0.0f && earlier == 0.0f))
            return direct * makeup;
        return lerp (direct, tables->tanhAverage (input, earlier), antialias) * makeup;
    }

    void applyDelay (float& left, float& right) noexcept
    {
        const auto size = delayLeft.size();
        if (size == 0)
            return;
        if (current.delayMix <= 0.0f)
        {
            // Keep dry history for a smooth opening, with no silent feedback loop.
            delayLeft[delayWrite] = std::clamp (left, -1.0f, 1.0f);
            delayRight[delayWrite] = std::clamp (right, -1.0f, 1.0f);
            if (++delayWrite == size)
                delayWrite = 0;
            return;
        }
        const float offset = current.delayTime * static_cast<float> (sampleRate);
        const auto whole = static_cast<size_t> (offset);
        const auto index = delayWrite + (delayWrite >= whole ? 0u : size) - whole;
        const auto older = index == 0 ? size - 1 : index - 1;
        const float fraction = offset - static_cast<float> (whole);
        const float echoL = lerp (delayLeft[index], delayLeft[older], fraction);
        const float echoR = lerp (delayRight[index], delayRight[older], fraction);
        delayLeft[delayWrite] = std::clamp (left + echoR * current.delayFeedback, -1.0f, 1.0f);
        delayRight[delayWrite] = std::clamp (right + echoL * current.delayFeedback, -1.0f, 1.0f);
        if (++delayWrite == size)
            delayWrite = 0;
        left = lerp (left, echoR, current.delayMix);
        right = lerp (right, echoL, current.delayMix);
    }

    struct Oscillator { float phase = 0.0f; float motionPhase = 0.0f; };
    struct Voice
    {
        bool active = false, held = false, sustained = false, attacking = true;
        float toneEnvelope = 1.0f, variation = 0.0f;
        int filterCountdown = 0;
        float filterA1 = 1.0f, filterA2 = 0.0f, filterA3 = 0.0f, filterK = 1.0f;
        std::array<float, 2> filterIc1 {}, filterIc2 {};
        int note = -1, channel = 0;
        std::uint64_t serial = 0;
        float baseFrequency = 440.0f, velocity = 0.0f, envelope = 0.0f;
        float lfoPhase = 0.0f, lastL = 0.0f, lastR = 0.0f;
        Oscillator osc[2][oscillatorsPerSwarm] {};
    };

    void filterNote (Voice& voice, float envelope, float offset) noexcept
    {
        if (--voice.filterCountdown <= 0)
        {
            voice.filterCountdown = 16;
            const float octave = current.keyTrack * ((static_cast<float> (voice.note) - 60.0f) / 12.0f);
            const float cutoff = std::clamp (filterCutoff * std::exp2 (octave + 4.0f * current.filterEnv * envelope + offset),
                                              40.0f, sampleRate * 0.44f);
            const float g = std::tan (static_cast<float> (pi) * cutoff / sampleRate);
            voice.filterK = 1.0f / (0.55f + clamp01 (current.resonance) * 7.5f);
            voice.filterA1 = 1.0f / (1.0f + g * (g + voice.filterK));
            voice.filterA2 = g * voice.filterA1;
            voice.filterA3 = g * voice.filterA2;
        }
        for (size_t speaker = 0; speaker < 2; ++speaker)
        {
            float& signal = speaker == 0 ? voice.lastL : voice.lastR;
            auto& ic1 = voice.filterIc1[speaker];
            auto& ic2 = voice.filterIc2[speaker];
            const float v3 = signal - ic2;
            const float band = voice.filterA1 * ic1 + voice.filterA2 * v3;
            const float low = ic2 + voice.filterA2 * ic1 + voice.filterA3 * v3;
            ic1 = 2.0f * band - ic1;
            ic2 = 2.0f * low - ic2;
            const float high = signal - voice.filterK * band - low;
            const float filtered = current.filterMode < 0.5f
                ? lerp (low, band, current.filterMode * 2.0f)
                : lerp (band, high, current.filterMode * 2.0f - 1.0f);
            signal = filtered;
        }
    }

    int selectVoiceToSteal() const noexcept
    {
        int selected = 0;
        for (int i = 1; i < activeCount; ++i)
        {
            const auto& candidate = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])];
            const auto& currentVictim = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (selected)])];
            const auto rank = [] (const Voice& v) { return v.held ? 2 : (v.sustained ? 1 : 0); };
            const int a = rank (candidate), b = rank (currentVictim);
            if (a < b || (a == b && (candidate.envelope < currentVictim.envelope
                                     || (candidate.envelope == currentVictim.envelope && candidate.serial < currentVictim.serial))))
                selected = i;
        }
        return selected;
    }

    void retireVoice (const Voice& voice) noexcept
    {
        // Declick without rendering any oscillator beyond the voice budget.
        retiredL += voice.lastL;
        retiredR += voice.lastR;
    }

    void removeActiveVoice (int position) noexcept
    {
        auto slot = activeVoices.begin() + position;
        voicePool[static_cast<size_t> (*slot)].active = false;
        std::move (slot + 1, activeVoices.begin() + activeCount, slot);
        --activeCount;
    }

    static float triangle (float phase) noexcept
    {
        return 1.0f - 4.0f * std::abs (phase - 0.5f);
    }

    void renderBank (Oscillator (&bank)[oscillatorsPerSwarm], float rootFrequency,
                     float detune, float width, float motion, float density, float shape, float center, float pulse,
                     float spread, float panMotionDepth, float ampMotionDepth,
                     float& left, float& right, size_t bankIndex, bool audible) noexcept
    {
        const float panDepth = clamp01 (motion + panMotionDepth);
        const float ampDepth = clamp01 (motion + ampMotionDepth);
        const float centralGain = swarmCenterGain (center);
        const float outerGain = 2.0f - centralGain;
        const float normalizer = 1.0f / (centralGain + outerGain * (density - 1.0f));
        for (int i = 0; i < oscillatorsPerSwarm; ++i)
        {
            auto& o = bank[i];
            const float position = (2.0f * static_cast<float> (i) / static_cast<float> (oscillatorsPerSwarm - 1)) - 1.0f;
            const float movement = triangle (o.motionPhase);
            const float curved = position + spread * position * (1.0f - std::abs (position));
            const float cents = std::clamp (detune, 0.0f, 60.0f) * curved + 7.5f * motion * movement;
            // Second-order Taylor approx of 2^(cents/1200): avoids millions of exp2 calls.
            const float ratio = 1.0f + 0.00057762265f * cents + 0.000000166825f * cents * cents;
            const auto& edit = oscillatorCurrent[bankIndex][static_cast<size_t> (i)];
            const float delta = std::max (rootFrequency * ratio * edit.semitones / sampleRate, 0.0000001f);
            const float phase = o.phase;
            advancePhase (o.phase, delta);
            advancePhase (o.motionPhase, motionSteps[bankIndex][static_cast<size_t> (i)]);

            // Keep both phases running so reopening a bank or voice pair preserves its trajectory.
            const float pair = std::abs (static_cast<float> (i - oscillatorsPerSwarm / 2));
            const float weight = pair == 0.0f ? centralGain : outerGain * clamp01 ((density + 1.0f) * 0.5f - pair);
            if (! audible || weight <= 0.0f || edit.gain <= 0.0f)
                continue;

            const float waveform = sawPulse (phase, delta, shape, smoothedQuality, *tables, pulse);
            const float panMotion = triangle (o.motionPhase + (o.motionPhase > 0.63f ? -0.63f : 0.37f));
            const float pan = clamp01 (0.5f + (bankIndex == 1 ? -1.0f : 1.0f) * position * width * 0.45f
                                         + panMotion * panDepth * 0.12f + edit.pan * 0.5f);
            const float gain = waveform * weight * (1.0f + movement * ampDepth * 0.18f) * normalizer * edit.gain;
            left += gain * (1.0f - pan);
            right += gain * pan;
        }
    }

    void smoothPatch() noexcept
    {
        const auto sm = [this] (float& a, float b) { a += (b - a) * smoothingAlpha; };
        sm (current.detuneA, target.detuneA);
        sm (current.widthA, target.widthA);
        sm (current.motionA, target.motionA);
        sm (current.detuneB, target.detuneB);
        sm (current.widthB, target.widthB);
        sm (current.motionB, target.motionB);
        current.mix += (target.mix - current.mix) * levelSmoothingAlpha;
        // Smoothing logarithmically isn't necessary for small per-sample steps,
        // while the XY interpolation itself is already logarithmic.
        sm (current.cutoff, target.cutoff);
        sm (current.resonance, target.resonance);
        sm (current.drive, target.drive);
        sm (current.attack, target.attack);
        sm (current.release, target.release);
        current.output += (target.output - current.output) * levelSmoothingAlpha;
        sm (current.tuneA, target.tuneA);
        sm (current.densityA, target.densityA);
        sm (current.shapeA, target.shapeA);
        sm (current.tuneB, target.tuneB);
        sm (current.densityB, target.densityB);
        sm (current.shapeB, target.shapeB);
        sm (current.lfoRate, target.lfoRate);
        sm (current.lfoDepth, target.lfoDepth);
        sm (current.delayMix, target.delayMix);
        sm (current.delayTime, target.delayTime);
        sm (current.delayFeedback, target.delayFeedback);
        sm (current.lfoMix, target.lfoMix);
        sm (current.lfoShape, target.lfoShape);
        sm (current.lfoDetune, target.lfoDetune);
        sm (current.lfoWave, target.lfoWave);
        sm (current.lfoPoly, target.lfoPoly);
        sm (current.velocityShape, target.velocityShape);
        sm (current.wheelCutoff, target.wheelCutoff);
        sm (current.centerA, target.centerA);
        sm (current.pulseA, target.pulseA);
        sm (current.centerB, target.centerB);
        sm (current.pulseB, target.pulseB);
        for (size_t i = 35; i < patchFields.size(); ++i)
            sm (current.*patchFields[i], target.*patchFields[i]);
    }

    void updateFilter() noexcept
    {
        pitchA = std::exp2 (current.tuneA / 12.0f);
        pitchB = std::exp2 (current.tuneB / 12.0f);
        const float ceiling = std::min (18000.0f, sampleRate * 0.44f);
        const float base = std::clamp (current.cutoff, 100.0f, ceiling);
        float fc = base;
        const float wheel = wheelCurrent * current.wheelCutoff;
        if (current.lfoDepth > 0.0f || wheel != 0.0f)
        {
            if (base != cutoffForHeadroom)
            {
                cutoffForHeadroom = base;
                cutoffHeadroomUp = std::clamp (std::log2 (ceiling / base), 0.0f, 3.0f);
                cutoffHeadroomDown = std::clamp (std::log2 (base / 100.0f), 0.0f, 3.0f);
            }
            const float globalLfo = current.lfoDepth > 0.0f ? lfo (lfoPhase) * current.lfoDepth : 0.0f;
            const float modulation = std::clamp (globalLfo + wheel, -1.0f, 1.0f);
            const float room = modulation >= 0.0f ? cutoffHeadroomUp : cutoffHeadroomDown;
            fc = std::clamp (base * std::exp2 (modulation * room), 100.0f, ceiling);
        }
        if (fc == filterCutoff && current.resonance == cachedResonance)
            return;
        filterCutoff = fc;
        cachedResonance = current.resonance;
        const float g = std::tan (static_cast<float> (pi) * fc / static_cast<float> (sampleRate));
        const float q = 0.55f + clamp01 (current.resonance) * 7.5f;
        const float k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    float lowpass (float sample, int channel) noexcept
    {
        // Topology-preserving SVF, low-pass output. ic values are channel-local.
        const float v3 = sample - ic2[channel];
        const float v1 = a1 * ic1[channel] + a2 * v3;
        const float v2 = ic2[channel] + a2 * ic1[channel] + a3 * v3;
        ic1[channel] = 2.0f * v1 - ic1[channel];
        ic2[channel] = 2.0f * v2 - ic2[channel];
        if (std::abs (ic1[channel]) < 1.0e-20f) ic1[channel] = 0.0f;
        if (std::abs (ic2[channel]) < 1.0e-20f) ic2[channel] = 0.0f;
        return v2;
    }

    std::array<Voice, maxPolyphony> voicePool {};
    std::array<int, maxPolyphony> activeVoices {};
    std::array<std::array<float, oscillatorsPerSwarm>, 2> motionSteps {};
    std::uint64_t noteSerial = 0;
    int voiceLimit = defaultPolyphony, activeCount = 0;
    float sampleRate = 48000.0f;
    std::array<bool, 16> sustainPedal {};
    std::array<float, 16> pitchFactor {};
    float retiredL = 0.0f, retiredR = 0.0f, stealFade = 0.015f;
    int smoothingRemaining = 0, smoothingLength = 8640;
    Patch current {}, target {};
    float smoothingAlpha = 0.01f;
    float levelSmoothingAlpha = 0.03f;
    float filterCutoff = 9500.0f;
    float cutoffForHeadroom = -1.0f, cutoffHeadroomUp = 0.0f, cutoffHeadroomDown = 0.0f;
    float cachedResonance = -1.0f;
    float cachedAttack = -1.0f, cachedRelease = -1.0f, cachedDrive = -1.0f;
    float attackCoef = 0.0f, releaseCoef = 0.0f;
    float cachedDecay = -1.0f, cachedFilterDecay = -1.0f;
    float decayCoef = 0.0f, filterDecayCoef = 0.0f;
    VoiceRoutes voiceRoutes {};
    static OscillatorLayout neutralRatios() noexcept
    {
        OscillatorLayout result {};
        for (auto& bank : result)
            for (auto& item : bank)
                item.semitones = 1.0f;
        return result;
    }
    OscillatorLayout oscillatorEdits {};
    OscillatorLayout oscillatorTargets = neutralRatios(), oscillatorCurrent = neutralRatios();
    int oscillatorRamp = 0;
    float saturation = 1.0f, makeup = 1.0f;
    float ic1[2] {}, ic2[2] {};
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    int filterUpdateCountdown = 0;
};
} // namespace anks
