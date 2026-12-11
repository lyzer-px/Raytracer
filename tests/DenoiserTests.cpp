/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** DenoiserTests
*/

#include <gtest/gtest.h>

#include <cmath>

#include "Denoiser.hpp"

using raytracer::camera::denoise;
using raytracer::camera::Film;
using raytracer::maths::Color;

namespace {
Film flatFilm(int w, int h, const Color &c)
{
    Film film(w, h);

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            film.addSample(x, y, c);
    return film;
}
} // namespace

// Catches both un-normalised weights and a mishandled border window: if either
// is wrong a constant image stops being constant.
TEST(Denoiser, ConstantImageIsUnchangedIncludingBorders)
{
    const Color grey{0.42, 0.37, 0.61};
    const Film out = denoise(flatFilm(16, 9, grey));

    for (int y = 0; y < 9; ++y) {
        for (int x = 0; x < 16; ++x) {
            EXPECT_NEAR(out.getPixel(x, y).r, grey.r, 1e-9) << x << "," << y;
            EXPECT_NEAR(out.getPixel(x, y).g, grey.g, 1e-9) << x << "," << y;
            EXPECT_NEAR(out.getPixel(x, y).b, grey.b, 1e-9) << x << "," << y;
        }
    }
}

// The actual job: low-amplitude speckle within sigmaRange gets averaged away.
TEST(Denoiser, ReducesLowAmplitudeNoise)
{
    constexpr double BASE = 0.5;
    Film film(16, 16);

    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const double n = ((x + y) % 2 == 0) ? 0.03 : -0.03;
            film.addSample(x, y, Color{BASE + n, BASE + n, BASE + n});
        }

    const Film out = denoise(film);

    double before = 0.0;
    double after  = 0.0;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            before += std::abs(film.getPixel(x, y).r - BASE);
            after += std::abs(out.getPixel(x, y).r - BASE);
        }

    EXPECT_LT(after, before * 0.5) << "noise " << before << " -> " << after;
}

// Documents a real limit: a lone sample far beyond sigmaRange reads as an edge
// and is preserved, not smoothed. Fireflies are handled by the integrator's
// MAX_SAMPLE_RADIANCE clamp instead, not here.
TEST(Denoiser, LeavesOutliersBeyondRangeSigmaAlone)
{
    Film film = flatFilm(16, 16, Color{0.2, 0.2, 0.2});
    film.addSample(8, 8, Color{1.0, 1.0, 1.0});

    const Film out = denoise(film);

    EXPECT_NEAR(out.getPixel(8, 8).r, 1.0, 1e-6);
}

// A real edge must survive: that is the whole point of the range term.
TEST(Denoiser, PreservesHighContrastEdge)
{
    Film film(16, 16);

    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            film.addSample(x, y, x < 8 ? Color{0.0, 0.0, 0.0}
                                       : Color{1.0, 1.0, 1.0});

    const Film out = denoise(film);

    EXPECT_LT(out.getPixel(7, 8).r, 0.1);
    EXPECT_GT(out.getPixel(8, 8).r, 0.9);
}

TEST(Denoiser, PreservesDimensions)
{
    const Film out = denoise(flatFilm(7, 3, Color{0.5, 0.5, 0.5}));

    EXPECT_EQ(out.width(), 7);
    EXPECT_EQ(out.height(), 3);
}
