#pragma once
// Audio types shared by the studio pages (loops, mixer, bounce).
#include <vector>
namespace anks
{
struct Stereo
{
    double left = 0, right = 0;
};

struct Sample
{
    std::vector<float> mono;
    double rate = 48000;
    std::vector<float> left, right;
};
}
