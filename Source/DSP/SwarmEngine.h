#pragma once

// ANKS Labs SWARM / 01 -- JUCE-independent real-time DSP core.
// Copyright (c) 2026 ANKS Labs. AGPL-3.0-or-later, see LICENSE.
// No heap allocation or locks in the audio rendering path.

#include "BandLimited.h"
#include "SpaceEffects.h"
#include "Character.h"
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
constexpr float voiceScale = 0.5f;
constexpr float outputScale = 1.5f;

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

    // 0.14. The values below are neutral so that older projects open unchanged.
    float lifeA = 0.0f, lifeB = 0.0f;             // 0 stable, 1 alive
    float filterCharacter = 0.0f;                 // 0 clean, 0.5 creamy, 1 aggressive
    float filterPush = 0.0f;
    float bassSplit = 20.0f, bassLevel = 0.0f;    // Hz (20 = off), dB
    float driveShape = 0.0f, driveBite = 0.0f;    // 0 soft, 0.5 hard, 1 folded
    float driveMix = 1.0f, driveTone = 18000.0f;  // Hz (18000 = off)
    float metalMix = 0.0f, metalMode = 0.0f;      // 0 ring, 1 FM
    float metalRatio = 1.41f, metalDecay = 8.0f;  // seconds (8 = held)
    float plateMix = 0.0f, plateSize = 0.5f, plateDecay = 1.2f;
    float glide = 0.0f;                           // seconds
    float unison = 1.0f, unisonDetune = 9.0f, unisonWidth = 0.6f;
    float bendRange = 2.0f, velocityLevel = 0.72f;
    float soundGain = 0.0f;                       // dB, evens out one sound against another
};

enum class VoiceMode { poly, mono, legato };

// Append fields to preserve the indexes in existing scenes.
inline constexpr std::array<float Patch::*, 80> patchFields {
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
    &Patch::chorusMix, &Patch::chorusRate, &Patch::chorusDepth, &Patch::reverbMix, &Patch::reverbDecay, &Patch::reverbDamping,
    &Patch::lifeA, &Patch::lifeB, &Patch::filterCharacter, &Patch::filterPush,
    &Patch::bassSplit, &Patch::bassLevel, &Patch::driveShape, &Patch::driveBite, &Patch::driveMix, &Patch::driveTone,
    &Patch::metalMix, &Patch::metalMode, &Patch::metalRatio, &Patch::metalDecay,
    &Patch::plateMix, &Patch::plateSize, &Patch::plateDecay,
    &Patch::glide, &Patch::unison, &Patch::unisonDetune, &Patch::unisonWidth, &Patch::bendRange, &Patch::velocityLevel,
    &Patch::soundGain
};

inline float swarmCenterGain (float center) noexcept { return 0.02f + 1.96f * center; }

inline std::array<float, 4> sceneWeights (float x, float y) noexcept
{
    x = clamp01 (x);
    y = clamp01 (y);
    return { (1.0f - x) * (1.0f - y), x * (1.0f - y), (1.0f - x) * y, x * y };
}

// Filter frequency is interpolated logarithmically, other fields linearly.
inline Patch interpolateScenes (const std::array<Patch, 4>& s, float x, float y) noexcept
{
    const auto w = sceneWeights (x, y);
    Patch p;
    for (const auto field : patchFields)
        p.*field = w[0] * s[0].*field + w[1] * s[1].*field + w[2] * s[2].*field + w[3] * s[3].*field;
    for (const auto field : { &Patch::bassSplit, &Patch::driveTone })
        p.*field = std::exp (w[0] * std::log (std::max (s[0].*field, 10.0f)) + w[1] * std::log (std::max (s[1].*field, 10.0f))
                           + w[2] * std::log (std::max (s[2].*field, 10.0f)) + w[3] * std::log (std::max (s[3].*field, 10.0f)));
    p.cutoff = std::exp (w[0] * std::log (std::max (s[0].cutoff, 10.0f))
                       + w[1] * std::log (std::max (s[1].cutoff, 10.0f))
                       + w[2] * std::log (std::max (s[2].cutoff, 10.0f))
                       + w[3] * std::log (std::max (s[3].cutoff, 10.0f)));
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
        filterUpdateCountdown = 0;
        cachedAttack = cachedRelease = cachedDecay = cachedFilterDecay = cachedMetalDecay = -1.0f;
        lfoPhase = 0.0f;
        delayWrite = 0;
        const auto capacity = static_cast<size_t> (sampleRate * 0.8) + 4;
        delayLeft.assign (capacity, 0.0f);
        delayRight.assign (capacity, 0.0f);
        space.prepare (sampleRate);
        dirt.prepare (sampleRate);
        plate.prepare (sampleRate);
        globalFilter = {};
        random.seed (0x51A7C0DEu);
        heldCount = 0;
        lastPitch = -1.0f;
        dcIn.fill (0.0f);
        dcOut.fill (0.0f);
        bankCache = {};
        current = target;
        oscillatorCurrent = oscillatorTargets;
        oscillatorRamp = 0;
        smoothingRemaining = 0;
        bendPosition.fill (0.0f);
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

    void setVoiceMode (VoiceMode mode) noexcept
    {
        if (mode == voiceMode)
            return;
        voiceMode = mode;
        heldCount = 0;
        for (int i = 0; i < activeCount; ++i)
            voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])].held = false;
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

        if (voiceMode != VoiceMode::poly)
        {
            const bool overlapping = heldCount > 0;
            forgetHeld (midiNote, channel);
            if (heldCount == static_cast<int> (heldNotes.size()))
            {
                std::move (heldNotes.begin() + 1, heldNotes.end(), heldNotes.begin());
                --heldCount;
            }
            heldNotes[static_cast<size_t> (heldCount++)] = { midiNote, channel, velocity };
            const bool legato = voiceMode == VoiceMode::legato;
            // One note at a time: its voices are kept, so phases and filters never jump.
            if (monoGroup != 0 && groupSounds (monoGroup) && (! legato || overlapping))
            {
                retarget (midiNote, channel, velocity, ! legato || ! overlapping, true);
                return;
            }
            releaseAll();
            startNote (midiNote, channel, velocity, ! legato);
            monoGroup = groupSerial;
            return;
        }
        startNote (midiNote, channel, velocity, true);
    }

    void noteOff (int midiNote, int midiChannel = 1) noexcept
    {
        const int channel = std::clamp (midiChannel, 1, 16) - 1;
        if (voiceMode != VoiceMode::poly)
        {
            const bool wasPlaying = heldCount > 0 && heldNotes[static_cast<size_t> (heldCount - 1)].note == midiNote
                                    && heldNotes[static_cast<size_t> (heldCount - 1)].channel == channel;
            forgetHeld (midiNote, channel);
            if (wasPlaying && heldCount > 0)
            {
                const auto& back = heldNotes[static_cast<size_t> (heldCount - 1)];
                retarget (back.note, back.channel, back.velocity, false, true);
                return;
            }
        }
        const Voice* oldest = nullptr;
        for (int i = 0; i < activeCount; ++i)
        {
            const auto& v = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])];
            if (v.held && v.note == midiNote && v.channel == channel
                && (oldest == nullptr || v.group < oldest->group))
                oldest = &v;
        }
        if (oldest != nullptr)
        {
            const auto group = oldest->group;
            for (int i = 0; i < activeCount; ++i)
            {
                auto& v = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])];
                if (v.group == group && v.held)
                {
                    v.held = false;
                    v.sustained = sustainPedal[static_cast<size_t> (channel)];
                }
            }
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
        bendPosition[channel] = (std::clamp (value, 0, 16383) - 8192) / 8192.0f;
        pitchFactor[channel] = std::exp2 (bendPosition[channel] * current.bendRange / 12.0f);
    }

    void setModWheel (int value) noexcept
    {
        wheelTarget = static_cast<float> (std::clamp (value, 0, 127)) / 127.0f;
    }

    void allNotesOff (int midiChannel = 0) noexcept
    {
        heldCount = 0;
        monoGroup = 0;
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
        if (current.metalDecay != cachedMetalDecay)
        {
            cachedMetalDecay = current.metalDecay;
            metalDecayCoef = current.metalDecay >= 7.9f ? 0.0f
                : -std::expm1 (-1.0f / (std::max (0.01f, current.metalDecay) * sampleRate));
        }
        const bool metalActive = current.metalMix > 0.0001f;
        const float metalDry = metalActive ? std::cos (current.metalMix * static_cast<float> (pi) * 0.5f) : 1.0f;
        const float metalWet = metalActive ? std::sin (current.metalMix * static_cast<float> (pi) * 0.5f) : 0.0f;
        updateBankCache (0, current.densityA, current.centerA);
        updateBankCache (1, current.densityB, current.centerB);
        const float lifeAmount = std::max (current.lifeA, current.lifeB);
        const bool oscillatorModulation = activeCount != 0
            && (current.lfoMix != 0.0f || current.lfoShape != 0.0f || current.lfoDetune != 0.0f);
        const float commonLfo = oscillatorModulation ? lfo (lfoPhase) : 0.0f;

        for (int vi = 0; vi < activeCount;)
        {
            const auto index = static_cast<size_t> (activeVoices[static_cast<size_t> (vi)]);
            auto& v = voicePool[index];
            const bool isHeld = v.held || v.sustained;
            const float pace = 1.0f + 0.10f * lifeAmount * v.paceVariation;
            if (isHeld)
            {
                const bool legacy = current.sustain >= 0.99999f;
                const auto level = legacy || v.attacking ? 1.0f : current.sustain;
                v.envelope += (level - v.envelope) * std::min (1.0f, (legacy || v.attacking ? attackCoef : decayCoef) * pace);
                if (v.envelope >= 0.95f)
                    v.attacking = false;
            }
            else
            {
                v.envelope -= v.envelope * std::min (1.0f, releaseCoef * pace);
            }
            const auto tone = toneActive ? v.toneEnvelope : 0.0f;
            v.toneEnvelope -= v.toneEnvelope * std::min (1.0f, filterDecayCoef * pace);
            v.metalEnvelope -= v.metalEnvelope * metalDecayCoef;
            if (lifeAmount > 0.0f && --v.driftCountdown <= 0)
                updateDrift (v);
            if (v.glideRemaining > 0)
            {
                v.baseFrequency *= v.glideRatio;
                if (--v.glideRemaining == 0)
                    v.baseFrequency = v.targetFrequency;
            }
            if (! isHeld && v.envelope < 0.00008f)
            {
                removeActiveVoice (vi);
                continue;
            }

            float mix = current.mix;
            float detuneA = current.detuneA, detuneB = current.detuneB;
            float shapeA = current.shapeA, shapeB = current.shapeB;
            float noteLfo = 0.0f, pulseOffset = 0.0f;
            float cutoffOffset = 0.09f * lifeAmount * v.cutoffVariation;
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

            const float frequency = v.baseFrequency * pitchFactor[static_cast<size_t> (v.channel)] * v.unisonRatio;
            float aL = 0.0f, aR = 0.0f, bL = 0.0f, bR = 0.0f;
            renderBank (v.osc[0], frequency * pitchA, detuneA, current.widthA, current.motionA,
                        current.densityA, clamp01 (shapeA), current.centerA, std::clamp (current.pulseA + pulseOffset, 0.08f, 0.92f),
                        current.spreadA, current.panMotionA, current.ampMotionA, aL, aR, 0, mix < 1.0f || metalActive,
                        current.lifeA, v.commonDrift[0]);
            renderBank (v.osc[1], frequency * pitchB, detuneB, current.widthB, current.motionB,
                        current.densityB, clamp01 (shapeB), current.centerB, std::clamp (current.pulseB + pulseOffset, 0.08f, 0.92f),
                        current.spreadB, current.panMotionB, current.ampMotionB, bL, bR, 1, mix > 0.0f || metalActive,
                        current.lifeB, v.commonDrift[1]);
            const float gain = v.envelope * (1.0f - current.velocityLevel * (1.0f - v.velocity)) * v.unisonGain
                             * (1.0f + 0.06f * lifeAmount * v.levelVariation);
            float left = aL * (1.0f - mix) + bL * mix, right = aR * (1.0f - mix) + bR * mix;
            if (metalActive)
            {
                float metalL = 0.0f, metalR = 0.0f;
                renderMetal (v, frequency, detuneA, detuneB, aL, aR, bL, bR, metalL, metalR);
                left = left * metalDry + metalL * metalWet;
                right = right * metalDry + metalR * metalWet;
            }
            v.lastL = left * gain * v.unisonLeft;
            v.lastR = right * gain * v.unisonRight;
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
        outL *= voiceScale;
        outR *= voiceScale;
        if (filterVoices && current.voiceFilter >= 0.9999f)
        {
            outL = noteOutL * voiceScale;
            outR = noteOutR * voiceScale;
        }
        else
        {
            outL = lowpass (outL, 0);
            outR = lowpass (outR, 1);
            if (filterVoices)
            {
                outL = lerp (outL, noteOutL * voiceScale, current.voiceFilter);
                outR = lerp (outR, noteOutR * voiceScale, current.voiceFilter);
            }
        }

        dirt.process (outL, outR, *tables, smoothedQuality);
        plate.process (outL, outR, current.plateMix, current.plateSize, current.plateDecay);
        // Asymmetric saturation and ring modulation leave a constant offset behind.
        const auto blockDc = [this] (float value, size_t channel)
        {
            const float result = value - dcIn[channel] + dcCoefficient * dcOut[channel];
            dcIn[channel] = value;
            dcOut[channel] = std::abs (result) < 1.0e-15f ? 0.0f : result;
            return dcOut[channel];
        };
        outL = blockDc (outL, 0);
        outR = blockDc (outR, 1);
        space.processChorus (outL, outR, current.chorusMix, current.chorusRate, current.chorusDepth);
        applyDelay (outL, outR);
        space.processRoom (outL, outR, current.reverbMix, current.reverbDecay, current.reverbDamping);
        outputLeft = safety (outL * current.output * finalGain);
        outputRight = safety (outR * current.output * finalGain);
    }

private:
    const BandLimitedTables* tables = nullptr;
    float lfoPhase = 0.0f;
    float wheelCurrent = 0.0f, wheelTarget = 0.0f;
    float pitchA = 1.0f, pitchB = 1.0f;
    float qualityMixTarget = 0.0f, smoothedQuality = 0.0f;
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

    // Transparent up to -1.9 dB, then rounds the last peaks instead of letting the converter clip.
    static float safety (float value) noexcept
    {
        const float size = std::abs (value);
        if (size <= 0.8f)
            return value;
        return std::copysign (0.8f + 0.2f * std::tanh ((size - 0.8f) * 5.0f), value);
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

    struct Oscillator { float phase = 0.0f, motionPhase = 0.0f, drift = 0.0f, driftTarget = 0.0f, driftStep = 0.0f; };
    struct Voice
    {
        bool active = false, held = false, sustained = false, attacking = true;
        float toneEnvelope = 1.0f, variation = 0.0f;
        int filterCountdown = 0;
        FilterCoefficients filter;
        std::array<FilterState, 2> filterState {};
        std::uint64_t group = 0;
        float targetFrequency = 440.0f, glideRatio = 1.0f, unisonRatio = 1.0f;
        float unisonLeft = 1.0f, unisonRight = 1.0f, unisonGain = 1.0f;
        int glideRemaining = 0, driftCountdown = 0;
        float paceVariation = 0.0f, cutoffVariation = 0.0f, levelVariation = 0.0f;
        std::array<float, 2> commonDrift {}, commonTarget {};
        float metalEnvelope = 1.0f;
        std::array<std::array<float, 3>, 2> carrierPhase {}, modulatorPhase {};
        int note = -1, channel = 0;
        std::uint64_t serial = 0;
        float baseFrequency = 440.0f, velocity = 0.0f, envelope = 0.0f;
        float lfoPhase = 0.0f, lastL = 0.0f, lastR = 0.0f;
        Oscillator osc[2][oscillatorsPerSwarm] {};
    };

    struct HeldNote { int note = -1, channel = 0; float velocity = 0.0f; };

    void forgetHeld (int note, int channel) noexcept
    {
        for (int i = 0; i < heldCount; ++i)
            if (heldNotes[static_cast<size_t> (i)].note == note && heldNotes[static_cast<size_t> (i)].channel == channel)
            {
                std::move (heldNotes.begin() + i + 1, heldNotes.begin() + heldCount, heldNotes.begin() + i);
                --heldCount;
                return;
            }
    }

    bool groupSounds (std::uint64_t group) const noexcept
    {
        for (int i = 0; i < activeCount; ++i)
            if (voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])].group == group)
                return true;
        return false;
    }

    void releaseAll() noexcept
    {
        for (int i = 0; i < activeCount; ++i)
        {
            auto& v = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])];
            v.held = v.sustained = false;
        }
    }

    void beginGlide (Voice& v, float destination) noexcept
    {
        v.targetFrequency = destination;
        const int length = static_cast<int> (current.glide * sampleRate);
        if (length < 32 || std::abs (v.baseFrequency / destination - 1.0f) < 0.00001f)
        {
            v.baseFrequency = destination;
            v.glideRemaining = 0;
            return;
        }
        v.glideRemaining = length;
        v.glideRatio = std::exp2 (std::log2 (destination / v.baseFrequency) / static_cast<float> (length));
    }

    static float noteFrequency (int note) noexcept
    {
        return 440.0f * std::exp2 ((static_cast<float> (note) - 69.0f) / 12.0f);
    }

    void retarget (int note, int channel, float velocity, bool retrigger, bool slide) noexcept
    {
        const float destination = noteFrequency (note);
        for (int i = 0; i < activeCount; ++i)
        {
            auto& v = voicePool[static_cast<size_t> (activeVoices[static_cast<size_t> (i)])];
            if (v.group != monoGroup)
                continue;
            v.note = note;
            v.channel = channel;
            v.held = true;
            v.sustained = false;
            if (slide)
                beginGlide (v, destination);
            else
                v.baseFrequency = v.targetFrequency = destination;
            if (retrigger)
            {
                v.velocity = velocity;
                v.attacking = true;
                v.toneEnvelope = v.metalEnvelope = 1.0f;
            }
        }
        lastPitch = destination;
    }

    void startNote (int midiNote, int channel, float velocity, bool slide) noexcept
    {
        const int count = std::clamp (static_cast<int> (target.unison + 0.5f), 1, std::min (4, voiceLimit));
        const auto group = ++groupSerial;
        for (int i = 0; i < count; ++i)
        {
            auto& v = claimVoice (midiNote, channel, velocity);
            v.group = group;
            const float previous = lastPitch;
            if (slide && current.glide > 0.0005f && previous > 0.0f)
            {
                const float destination = v.baseFrequency;
                v.baseFrequency = previous;
                beginGlide (v, destination);
            }
            if (count > 1)
            {
                const float place = 2.0f * static_cast<float> (i) / static_cast<float> (count - 1) - 1.0f;
                v.unisonRatio = std::exp2 (place * target.unisonDetune / 1200.0f);
                v.unisonGain = 1.0f / std::sqrt (static_cast<float> (count));
                const float side = place * target.unisonWidth;
                v.unisonLeft = std::sqrt (1.0f - side);
                v.unisonRight = std::sqrt (1.0f + side);
                // Copies that start together would cancel or boom at random.
                for (int b = 0; b < 2; ++b)
                    for (int o = 0; o < oscillatorsPerSwarm; ++o)
                    {
                        auto& phase = v.osc[b][o].phase;
                        phase += 0.37f * static_cast<float> (i);
                        phase -= std::floor (phase);
                    }
            }
        }
        lastPitch = noteFrequency (midiNote);
    }

    void updateDrift (Voice& v) noexcept
    {
        constexpr int interval = 64;
        v.driftCountdown = interval;
        const float rate = static_cast<float> (interval) / sampleRate;
        // A walk that always returns to the centre, with its own pace for each oscillator.
        const auto walk = [this, rate] (float value, float seconds)
        {
            const float pull = rate / seconds;
            return std::clamp (value + random.bipolar() * std::sqrt (6.0f * pull) - value * pull, -1.8f, 1.8f);
        };
        for (size_t b = 0; b < 2; ++b)
        {
            v.commonDrift[b] = v.commonTarget[b];
            v.commonTarget[b] = walk (v.commonTarget[b], 1.7f);
            for (int o = 0; o < oscillatorsPerSwarm; ++o)
            {
                auto& osc = v.osc[b][o];
                osc.drift = osc.driftTarget;
                osc.driftTarget = walk (osc.driftTarget, 0.5f + 0.17f * static_cast<float> (o));
                osc.driftStep = (osc.driftTarget - osc.drift) / static_cast<float> (interval);
            }
        }
    }

    void renderMetal (Voice& v, float frequency, float detuneA, float detuneB,
                      float aL, float aR, float bL, float bR, float& left, float& right) noexcept
    {
        // Three partials stand for each swarm. Each swarm is modulated by the other one.
        const std::array<float, 2> root { frequency * pitchA / sampleRate, frequency * pitchB / sampleRate };
        const std::array<float, 2> detune { detuneA, detuneB };
        const float strength = v.metalEnvelope;
        std::array<float, 2> modulator {};
        for (size_t b = 0; b < 2; ++b)
            for (size_t i = 0; i < 3; ++i)
            {
                const float offset = static_cast<float> (i) - 1.0f;
                const float step = root[b] * current.metalRatio * (1.0f + 0.00057762265f * offset * detune[b]);
                auto& phase = v.modulatorPhase[b][i];
                advancePhase (phase, std::min (step, 0.49f));
                if (step < 0.46f)
                    modulator[b] += tables->sine (phase);
            }
        const float ring = 1.0f - current.metalMode;
        if (ring > 0.0001f)
        {
            const float amount = ring * strength;
            left  += amount * 0.56f * (aL * modulator[1] + bL * modulator[0]);
            right += amount * 0.56f * (aR * modulator[1] + bR * modulator[0]);
        }
        if (current.metalMode > 0.0001f)
        {
            // Tonal FM on sine partials: brightness falls with the metal envelope.
            const float index = (0.10f + 0.42f * current.metalMix) * strength * std::min (1.0f, 0.03f / root[0]);
            const float level = current.metalMode * strength * 0.085f;
            for (size_t b = 0; b < 2; ++b)
                for (size_t i = 0; i < 3; ++i)
                {
                    const float offset = static_cast<float> (i) - 1.0f;
                    auto& phase = v.carrierPhase[b][i];
                    advancePhase (phase, std::min (root[b] * (1.0f + 0.00057762265f * offset * detune[b]), 0.49f));
                    float read = phase + index * modulator[1 - b];
                    read -= std::floor (read);
                    const float tone = tables->sine (std::min (read, 0.999999f)) * level;
                    const float pan = 0.5f + 0.32f * offset * (b == 0 ? 1.0f : -1.0f);
                    left += tone * (1.0f - pan) * 2.0f;
                    right += tone * pan * 2.0f;
                }
        }
    }

    void filterNote (Voice& voice, float envelope, float offset) noexcept
    {
        if (--voice.filterCountdown <= 0)
        {
            voice.filterCountdown = 16;
            const float octave = current.keyTrack * ((static_cast<float> (voice.note) - 60.0f) / 12.0f);
            const float cutoff = std::clamp (filterCutoff * std::exp2 (octave + 4.0f * current.filterEnv * envelope + offset),
                                              40.0f, sampleRate * 0.44f);
            voice.filter.set (cutoff, sampleRate, current.resonance, current.filterCharacter, current.filterPush);
        }
        voice.lastL = voice.filterState[0].process (voice.lastL, voice.filter, current.filterMode);
        voice.lastR = voice.filterState[1].process (voice.lastR, voice.filter, current.filterMode);
    }

    Voice& claimVoice (int midiNote, int channel, float velocity) noexcept
    {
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
        v.baseFrequency = v.targetFrequency = noteFrequency (midiNote);
        v.velocity = velocity;
        v.lfoPhase = static_cast<float> ((midiNote * 31 + selected * 19) % 127) / 127.0f;
        v.paceVariation = random.bipolar();
        v.cutoffVariation = random.bipolar();
        v.levelVariation = random.bipolar();
        // Stable swarms always start at the same place. Living swarms start somewhere else each time.
        const std::array<float, 2> freedom { clamp01 (target.lifeA * 3.0f), clamp01 (target.lifeB * 3.0f) };
        for (int b = 0; b < 2; ++b)
        {
            v.commonDrift[static_cast<size_t> (b)] = v.commonTarget[static_cast<size_t> (b)] = random.bipolar();
            for (int o = 0; o < oscillatorsPerSwarm; ++o)
            {
                auto& osc = v.osc[b][o];
                const float seed = static_cast<float> ((midiNote * 17 + selected * 29 + b * 37 + o * 71) % 997) / 997.0f;
                osc.phase = seed + random.unipolar() * freedom[static_cast<size_t> (b)];
                osc.phase -= std::floor (osc.phase);
                osc.motionPhase = seed * 0.73f + static_cast<float> (o) / static_cast<float> (oscillatorsPerSwarm)
                                + random.unipolar() * freedom[static_cast<size_t> (b)];
                osc.motionPhase -= std::floor (osc.motionPhase);
                osc.drift = osc.driftTarget = random.bipolar();
            }
            for (size_t i = 0; i < 3; ++i)
            {
                v.modulatorPhase[static_cast<size_t> (b)][i] = 0.31f * static_cast<float> (i) + 0.13f * static_cast<float> (b);
                v.carrierPhase[static_cast<size_t> (b)][i] = 0.27f * static_cast<float> (i) + 0.11f * static_cast<float> (b);
            }
        }
        return v;
    }

    struct BankCache
    {
        float density = -1.0f, center = -1.0f;
        std::array<float, oscillatorsPerSwarm> weights {};
    };

    // Same energy whatever the density: one oscillator or seven play at the same loudness.
    void updateBankCache (size_t bank, float density, float center) noexcept
    {
        auto& cache = bankCache[bank];
        if (cache.density == density && cache.center == center)
            return;
        cache.density = density;
        cache.center = center;
        const float centralGain = swarmCenterGain (center);
        const float outerGain = 2.0f - centralGain;
        float energy = 0.0f;
        for (int i = 0; i < oscillatorsPerSwarm; ++i)
        {
            const float pair = std::abs (static_cast<float> (i - oscillatorsPerSwarm / 2));
            const float weight = pair == 0.0f ? centralGain : outerGain * clamp01 ((density + 1.0f) * 0.5f - pair);
            cache.weights[static_cast<size_t> (i)] = weight;
            energy += weight * weight;
        }
        const float normalizer = 0.62f / std::sqrt (std::max (energy, 0.0001f));
        for (auto& weight : cache.weights)
            weight *= normalizer;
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
                     float detune, float width, float motion, float, float shape, float, float pulse,
                     float spread, float panMotionDepth, float ampMotionDepth,
                     float& left, float& right, size_t bankIndex, bool audible,
                     float life, float commonDrift) noexcept
    {
        const float panDepth = clamp01 (motion + panMotionDepth);
        const float ampDepth = clamp01 (motion + ampMotionDepth);
        // Uneven spacing measured on the original supersaw. A living swarm leans towards it.
        constexpr std::array<float, oscillatorsPerSwarm> uneven { -1.0f, -0.5722f, -0.1778f, 0.0f, 0.1778f, 0.5667f, 0.9778f };
        const float lean = std::min (1.0f, life * 2.5f);
        const float shared = life * 2.4f * commonDrift;
        const auto& weights = bankCache[bankIndex].weights;
        const float level = 1.0f / (1.0f + 0.55f * shape); // A pulse carries more energy than a saw.
        for (int i = 0; i < oscillatorsPerSwarm; ++i)
        {
            auto& o = bank[i];
            const float position = (2.0f * static_cast<float> (i) / static_cast<float> (oscillatorsPerSwarm - 1)) - 1.0f;
            const float movement = triangle (o.motionPhase);
            const float placed = lerp (position, uneven[static_cast<size_t> (i)], lean);
            const float curved = placed + spread * placed * (1.0f - std::abs (placed));
            float cents = std::clamp (detune, 0.0f, 60.0f) * curved + 7.5f * motion * movement;
            if (life > 0.0f)
            {
                cents += shared + life * 3.0f * o.drift;
                o.drift += o.driftStep;
            }
            // Second-order Taylor approx of 2^(cents/1200): avoids millions of exp2 calls.
            const float ratio = 1.0f + 0.00057762265f * cents + 0.000000166825f * cents * cents;
            const auto& edit = oscillatorCurrent[bankIndex][static_cast<size_t> (i)];
            const float delta = std::max (rootFrequency * ratio * edit.semitones / sampleRate, 0.0000001f);
            const float phase = o.phase;
            advancePhase (o.phase, delta);
            advancePhase (o.motionPhase, motionSteps[bankIndex][static_cast<size_t> (i)]);

            // Keep both phases running so reopening a bank or voice pair preserves its trajectory.
            const float weight = weights[static_cast<size_t> (i)];
            if (! audible || weight <= 0.0f || edit.gain <= 0.0f)
                continue;

            const float waveform = sawPulse (phase, delta, shape, smoothedQuality, *tables, pulse);
            const float panMotion = triangle (o.motionPhase + (o.motionPhase > 0.63f ? -0.63f : 0.37f));
            const float pan = clamp01 (0.5f + (bankIndex == 1 ? -1.0f : 1.0f) * position * width * 0.45f
                                         + panMotion * panDepth * 0.12f + edit.pan * 0.5f);
            const float gain = waveform * weight * level * (1.0f + movement * ampDepth * 0.18f) * edit.gain;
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
        for (size_t channel = 0; channel < pitchFactor.size(); ++channel)
            if (bendPosition[channel] != 0.0f)
                pitchFactor[channel] = std::exp2 (bendPosition[channel] * current.bendRange / 12.0f);
        if (current.soundGain != cachedGain)
        {
            cachedGain = current.soundGain;
            finalGain = outputScale * std::pow (10.0f, current.soundGain / 20.0f);
        }
        dcCoefficient = 1.0f - 2.0f * static_cast<float> (pi) * 6.0f / sampleRate;
        dirt.update (current.drive, current.driveShape, current.driveBite, current.driveMix, current.driveTone,
                     current.bassSplit, current.bassLevel);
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
        filterCutoff = fc;
        globalCoefficients.set (fc, sampleRate, current.resonance, current.filterCharacter, current.filterPush);
    }

    float lowpass (float sample, size_t channel) noexcept
    {
        // The shared filter works at the level of a single note, so both paths saturate alike.
        return voiceScale * globalFilter[channel].process (sample / voiceScale, globalCoefficients, 0.0f);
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
    float cachedAttack = -1.0f, cachedRelease = -1.0f, cachedMetalDecay = -1.0f, metalDecayCoef = 0.0f;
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
    FilterCoefficients globalCoefficients;
    std::array<FilterState, 2> globalFilter {};
    DirtStage dirt;
    PlateResonator plate;
    Random random;
    std::array<BankCache, 2> bankCache {};
    std::array<float, 2> dcIn {}, dcOut {};
    float dcCoefficient = 0.9992f, finalGain = outputScale, cachedGain = 0.0f;
    std::array<float, 16> bendPosition {};
    std::array<HeldNote, 16> heldNotes {};
    int heldCount = 0;
    std::uint64_t groupSerial = 0, monoGroup = 0;
    float lastPitch = -1.0f;
    VoiceMode voiceMode = VoiceMode::poly;
    int filterUpdateCountdown = 0;
};
} // namespace anks
