#pragma once
#include "Types.h"
#include <array>
#include <cmath>
namespace anks::performance {
class ToneBand {
    std::array<double, 5> coefficients{{1, 0, 0, 0, 0}}, target{{1, 0, 0, 0, 0}}, step{};
    std::array<double, 2> z1{}, z2{};
    double rate = 48000, gainDb = 0;
    int remaining = 0;
    void normalise(double b0, double b1, double b2, double a0, double a1, double a2) {
        target = {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
        remaining = std::max(32, int(rate * .005));
        for (size_t i = 0; i < step.size(); ++i)
            step[i] = (target[i] - coefficients[i]) / remaining;
    }
    void shelf(int kind, double a, double c, double s) {
        const double r = std::sqrt(a) * s * std::sqrt(2.);
        if (kind == 0)
            normalise(a * ((a + 1) - (a - 1) * c + r), 2 * a * ((a - 1) - (a + 1) * c),
                      a * ((a + 1) - (a - 1) * c - r), (a + 1) + (a - 1) * c + r,
                      -2 * ((a - 1) + (a + 1) * c), (a + 1) + (a - 1) * c - r);
        else
            normalise(a * ((a + 1) + (a - 1) * c + r), -2 * a * ((a - 1) + (a + 1) * c),
                      a * ((a + 1) + (a - 1) * c - r), (a + 1) - (a - 1) * c + r,
                      2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - r);
    }
public:
    void prepare(double sr) {
        rate = std::max(8000., sr);
        coefficients = target = {1, 0, 0, 0, 0};
        z1 = z2 = {};
        remaining = 0;
        gainDb = 0;
    }
    void gain(int kind, double db) {
        db = std::isfinite(db) ? std::clamp(db, -12., 12.) : 0;
        if (db == gainDb)
            return;
        gainDb = db;
        if (db == 0) {
            normalise(1, 0, 0, 1, 0, 0);
            return;
        }
        const double hz = std::min(kind == 0 ? 120. : kind == 1 ? 1000. : 6000., rate * .4);
        const double omega = 6.2831853071795864769 * hz / rate, c = std::cos(omega), s = std::sin(omega);
        const double a = std::pow(10., db / 40.);
        if (kind == 1) {
            const double alpha = s / (2 * .8);
            normalise(1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a);
        } else
            shelf(kind, a, c, s);
    }
    Stereo next(Stereo x) {
        if (remaining > 0) {
            for (size_t i = 0; i < coefficients.size(); ++i)
                coefficients[i] += step[i];
            if (--remaining == 0) {
                coefficients = target;
                if (gainDb == 0)
                    z1 = z2 = {};
            }
        }
        if (gainDb == 0 && remaining == 0)
            return x;
        auto run = [&](double v, size_t side) {
            const double y = coefficients[0] * v + z1[side];
            z1[side] = coefficients[1] * v - coefficients[3] * y + z2[side];
            z2[side] = coefficients[2] * v - coefficients[4] * y;
            return y;
        };
        return {run(x.left, 0), run(x.right, 1)};
    }
};
class ChannelTone {
    std::array<ToneBand, 3> bands;
    double trim = 1, target = 1, step = 0, trimDb = 0, rate = 48000;
    int remaining = 0;
public:
    void prepare(double sr) {
        rate = std::max(8000., sr);
        trim = target = 1;
        trimDb = step = 0;
        remaining = 0;
        for (auto& band : bands)
            band.prepare(rate);
    }
    void beginBlock(double input, double bass, double mid, double high) {
        input = std::isfinite(input) ? std::clamp(input, -24., 24.) : 0;
        if (input != trimDb) {
            trimDb = input;
            target = std::pow(10., input / 20.);
            remaining = std::max(32, int(rate * .005));
            step = (target - trim) / remaining;
        }
        bands[0].gain(0, bass);
        bands[1].gain(1, mid);
        bands[2].gain(2, high);
    }
    Stereo next(Stereo x) {
        if (remaining > 0) {
            trim += step;
            if (--remaining == 0)
                trim = target;
        }
        x.left *= trim;
        x.right *= trim;
        for (auto& band : bands)
            x = band.next(x);
        return x;
    }
};
} // namespace anks::performance
