/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** RecursiveIntegrator
*/

#include "RecursiveIntegrator.hpp"
#include "maths.hpp"
#include "Parallel.hpp"

#include <stdexcept>
#include <string>

namespace raytracer {
namespace integrator {
namespace {
// Caps one sample's share of the pixel. A single specular or dielectric path
// returning a huge radiance would otherwise blow the pixel to white (a
// "firefly"), which no spatial filter can recover. Biases very bright
// highlights slightly dark -- raise it if highlights look dull.
constexpr double MAX_SAMPLE_RADIANCE = 4.0;
} // namespace

RecursiveIntegrator::RecursiveIntegrator(
    const int maxDepth, const int samplesPerPixel):
    _maxDepth{maxDepth}, _samplesPerPixel{samplesPerPixel}
{
    // Both failures are silent otherwise: 0 samples divides by zero and writes
    // a black frame, a negative depth never reaches the depth == 0 base case
    // and recurses until the stack dies.
    if (samplesPerPixel < 1)
        throw std::invalid_argument(
            "samples_per_pixel must be at least 1, got "
            + std::to_string(samplesPerPixel));
    if (maxDepth < 0)
        throw std::invalid_argument(
            "max_depth must not be negative, got "
            + std::to_string(maxDepth));
}

maths::Color RecursiveIntegrator::accumulatedRadiance(const maths::Ray &ray,
    const scene::Scene &scene, int depth) const
{
    const auto si = scene.intersect(ray);

    if (!si)
        return scene.backgroundColor();

    const material::IMaterial *material = si->primitive->material();
    const maths::Color emitted          = material->emitted(*si);
    const auto scatter                  = material->scatter(ray, *si);

    if (!scatter)
        return emitted;

    maths::Color direct(0.0, 0.0, 0.0);
    if (!scatter->isSpecular) {
        for (const auto &light: scene.lights()) {
            light::LightSample ls = light->sample(si->hitPoint);

            if (!light->isDelta()) {
                direct = direct + scatter->attenuation * ls.radiance;
                continue;
            }

            const maths::Point3d shadowOrigin =
                si->hitPoint + maths::Vector3d(si->normal) * 0.0001;

            if (scene.isOccluded(shadowOrigin, -ls.wi, ls.distance))
                continue;

            const double cosTheta =
                std::max(-(maths::Vector3d{si->normal}.dot(ls.wi)), 0.0);
            direct = direct + scatter->attenuation * ls.radiance * cosTheta;
        }
    }

    if (depth == 0)
        return emitted + direct;

    const maths::Color indirect =
        scatter->attenuation * accumulatedRadiance(scatter->scattered, scene,
            depth - 1);

    return emitted + direct + indirect;
}

void RecursiveIntegrator::render(const scene::Scene &scene,
    const camera::ICamera &camera, camera::Film &film) const
{
    parallelRows(film.height(), [&](const int y) {
        for (auto x = 0; x < film.width(); ++x) {
            maths::Color accumulated(0.0, 0.0, 0.0);

            for (int s = 0; s < _samplesPerPixel; ++s) {
                const double u =
                    (x + maths::randomNumber<double>()) /
                    static_cast<double>(film.width());
                const double v =
                    (y + maths::randomNumber<double>()) /
                    static_cast<double>(film.height());

                const maths::Ray ray = camera.generateRay(u, v);

                accumulated = accumulated +
                    accumulatedRadiance(ray, scene, _maxDepth)
                        .clampTo(MAX_SAMPLE_RADIANCE)
                    * (1.0 / _samplesPerPixel);
            }

            film.addSample(x, y, accumulated);
        }
    });
}
} // integrator
} // raytracer
