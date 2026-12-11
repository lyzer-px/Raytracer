/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** Denoiser
*/

#pragma once

#include <cmath>

#include "Film.hpp"

namespace raytracer::camera {

// Joint bilateral filter: a spatial Gaussian times a colour-range Gaussian, so
// flat areas get averaged while edges keep their own weight and stay sharp.
inline Film denoise(const Film &src, double sigmaSpatial = 2.0,
    double sigmaRange = 0.1)
{
    constexpr int RADIUS = 2; // 5x5 window

    Film out(src.width(), src.height());
    const double spatialFactor = -1.0 / (2.0 * sigmaSpatial * sigmaSpatial);
    const double rangeFactor   = -1.0 / (2.0 * sigmaRange * sigmaRange);

    for (int y = 0; y < src.height(); ++y) {
        for (int x = 0; x < src.width(); ++x) {
            const maths::Color &centre = src.getPixel(x, y);
            maths::Color sum(0.0, 0.0, 0.0);
            double weightSum = 0.0;

            for (int dy = -RADIUS; dy <= RADIUS; ++dy) {
                for (int dx = -RADIUS; dx <= RADIUS; ++dx) {
                    const int sx = x + dx;
                    const int sy = y + dy;

                    // Taps off the image are dropped, not mirrored; the weight
                    // sum only counts the taps actually used, so borders stay
                    // correctly normalised.
                    if (sx < 0 || sx >= src.width() || sy < 0
                        || sy >= src.height())
                        continue;

                    const maths::Color &tap = src.getPixel(sx, sy);
                    const double dr         = tap.r - centre.r;
                    const double dg         = tap.g - centre.g;
                    const double db         = tap.b - centre.b;
                    const double weight     = std::exp(
                        static_cast<double>(dx * dx + dy * dy) * spatialFactor
                        + (dr * dr + dg * dg + db * db) * rangeFactor);

                    sum = sum + tap * weight;
                    weightSum += weight;
                }
            }

            out.addSample(x, y, sum / weightSum);
        }
    }
    return out;
}

} // namespace raytracer::camera
