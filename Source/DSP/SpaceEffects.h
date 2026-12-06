#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace anks
{
class SpaceEffects
{
public:
    void prepare (float rate)
    {
        sampleRate = rate;
        const auto chorusSize = static_cast<size_t> (rate * 0.032f) + 4;
        for (auto& channel : chorus)
            channel.assign (chorusSize, 0.0f);
        constexpr std::array<float, 4> seconds { 0.0297f, 0.0371f, 0.0411f, 0.0531f };
        for (size_t i = 0; i < room.size(); ++i)
        {
            room[i].data.assign (static_cast<size_t> (rate * seconds[i]) + 1, 0.0f);
            room[i].write = 0;
            room[i].low = 0.0f;
        }
        chorusWrite = roomAge = 0;
        chorusPhase = 0.0f;
        cachedDecay = -1.0f;
        roomCountdown = 0;
    }

    void processChorus (float& left, float& right, float mix, float rate, float depth) noexcept
    {
        const auto size = chorus[0].size();
        if (size == 0)
            return;
        if (mix > 0.0f)
        {
            const auto tri = [] (float p) { return 1.0f - 4.0f * std::abs (p - 0.5f); };
            const auto offset = chorusPhase < 0.75f ? chorusPhase + 0.25f : chorusPhase - 0.75f;
            const auto leftTap = (0.014f + 0.009f * depth * tri (chorusPhase)) * sampleRate;
            const auto rightTap = (0.016f + 0.009f * depth * tri (offset)) * sampleRate;
            const auto tap = [this, size] (size_t channel, float delay)
            {
                const auto whole = static_cast<size_t> (delay);
                const auto at = chorusWrite + (chorusWrite < whole ? size : 0u) - whole;
                const auto older = at == 0 ? size - 1 : at - 1;
                return chorus[channel][at] + (chorus[channel][older] - chorus[channel][at])
                    * (delay - static_cast<float> (whole));
            };
            const float echoL = tap (0, leftTap), echoR = tap (1, rightTap);
            chorus[0][chorusWrite] = left;
            chorus[1][chorusWrite] = right;
            left += mix * (0.84f * echoL + 0.16f * echoR - left);
            right += mix * (0.84f * echoR + 0.16f * echoL - right);
            chorusPhase += rate / sampleRate;
            if (chorusPhase >= 1.0f)
                chorusPhase -= 1.0f;
        }
        else
        {
            chorus[0][chorusWrite] = left;
            chorus[1][chorusWrite] = right;
        }
        if (++chorusWrite == size)
            chorusWrite = 0;
    }

    void processRoom (float& left, float& right, float mix, float decay, float damping) noexcept
    {
        if (room[0].data.empty())
            return;
        if (mix <= 0.0f)
        {
            if (roomAge != 0)
            {
                roomAge = 0;
                for (auto& line : room)
                    line.low = 0.0f;
            }
            return;
        }

        // RT60 is recalculated at control rate. Feedback is an orthogonal
        // four-line mix, with independent time and filtering on each delay.
        if (--roomCountdown <= 0)
        {
            roomCountdown = 32;
            if (decay != cachedDecay)
            {
                cachedDecay = decay;
                for (auto& line : room)
                    line.feedback = std::exp (-6.907755f * static_cast<float> (line.data.size())
                                              / (sampleRate * std::max (0.25f, decay)));
            }
        }
        const float tone = 0.83f - 0.74f * damping;
        std::array<float, 4> taps {}, feedback {};
        for (size_t i = 0; i < room.size(); ++i)
        {
            auto& line = room[i];
            taps[i] = roomAge >= line.data.size() ? line.data[line.write] : 0.0f;
            line.low += tone * (taps[i] - line.low);
            if (std::abs (line.low) < 1.0e-20f)
                line.low = 0.0f;
            feedback[i] = line.low * line.feedback;
        }
        const float even = feedback[0] + feedback[1], odd = feedback[2] + feedback[3];
        const float side1 = feedback[0] - feedback[1], side2 = feedback[2] - feedback[3];
        const std::array<float, 4> input { 0.42f * left + 0.5f * (even + odd),
                                           0.42f * right + 0.5f * (side1 + side2),
                                          -0.42f * right + 0.5f * (even - odd),
                                           0.42f * left + 0.5f * (side1 - side2) };
        for (size_t i = 0; i < room.size(); ++i)
        {
            auto& line = room[i];
            line.data[line.write] = input[i];
            if (++line.write == line.data.size())
                line.write = 0;
        }
        if (roomAge < room.back().data.size())
            ++roomAge;

        const auto limit = [] (float wet) { return wet / (1.0f + std::abs (wet)); };
        left += mix * (limit (0.65f * (taps[0] - taps[2] + taps[3])) - left);
        right += mix * (limit (0.65f * (taps[1] - taps[2] - taps[3])) - right);
    }

private:
    struct Line
    {
        std::vector<float> data;
        size_t write = 0;
        float low = 0.0f, feedback = 0.0f;
    };

    std::array<std::vector<float>, 2> chorus;
    std::array<Line, 4> room;
    size_t chorusWrite = 0, roomAge = 0;
    float sampleRate = 48000.0f, chorusPhase = 0.0f, cachedDecay = -1.0f;
    int roomCountdown = 0;
};
} // namespace anks
