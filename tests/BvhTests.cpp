/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** BvhTests
*/

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <random>
#include <vector>

#include "BvhAggregate.hpp"
#include "GeometricPrimitive.hpp"
#include "Sphere.hpp"
#include "Transform.hpp"

using raytracer::accelerator::BvhAggregate;
using raytracer::maths::Point3d;
using raytracer::maths::Ray;
using raytracer::maths::Transform;
using raytracer::maths::Vector3d;
using raytracer::shape::GeometricPrimitive;
using raytracer::shape::IPrimitive;
using raytracer::shape::Sphere;

namespace {
constexpr int SPHERE_COUNT = 200;
constexpr int RAY_COUNT    = 500;
constexpr double SPREAD    = 20.0;

// The same spheres every time, and twice over: the BVH takes ownership of the
// primitives it is given, so the brute-force list needs its own copies.
std::vector<std::unique_ptr<IPrimitive>> makeSpheres(unsigned seed)
{
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> pos(-SPREAD, SPREAD);
    std::uniform_real_distribution<double> rad(0.3, 2.5);
    std::vector<std::unique_ptr<IPrimitive>> prims;

    prims.reserve(SPHERE_COUNT);
    for (int i = 0; i < SPHERE_COUNT; ++i) {
        std::unique_ptr<raytracer::shape::IShape> shape =
            std::make_unique<Sphere>(rad(rng));
        const Transform toWorld =
            Transform::translate(Vector3d{pos(rng), pos(rng), pos(rng)});
        prims.push_back(GeometricPrimitive::create(
            Transform::inverse(toWorld), toWorld, shape, nullptr));
    }
    return prims;
}

// Each intersect() shrinks ray.tMax, so after the sweep tMax is the nearest
// hit, or stays infinite when the ray misses everything.
double nearestByBruteForce(
    const std::vector<std::unique_ptr<IPrimitive>> &prims, const Ray &ray)
{
    for (const auto &prim : prims)
        (void) prim->intersect(ray);
    return ray.tMax;
}
} // namespace

TEST(Bvh, FindsTheSameNearestHitAsABruteForceSweep)
{
    const auto bruteForce = makeSpheres(1234);
    const BvhAggregate bvh(makeSpheres(1234));
    std::mt19937 rng(99);
    std::uniform_real_distribution<double> coord(-SPREAD * 1.5, SPREAD * 1.5);
    int hits = 0;

    for (int i = 0; i < RAY_COUNT; ++i) {
        const Point3d origin{coord(rng), coord(rng), coord(rng)};
        const Vector3d direction =
            Vector3d{coord(rng), coord(rng), coord(rng)}.normalize();
        const Ray slow{origin, direction};
        const Ray fast{origin, direction};

        const double expected = nearestByBruteForce(bruteForce, slow);
        (void) bvh.intersect(fast);

        // Both miss: tMax stays infinite on each side, and inf - inf is NaN,
        // so agreement has to be checked before any subtraction.
        if (!std::isfinite(expected)) {
            ASSERT_FALSE(std::isfinite(fast.tMax))
                << "ray " << i << ": the BVH hit something the sweep missed";
            continue;
        }
        ASSERT_NEAR(fast.tMax, expected, 1e-9)
            << "ray " << i << " disagrees: the BVH either missed geometry or "
               "reported a hit that is not the nearest";
        ++hits;
    }
    // Guards the test itself: all-misses would pass every assertion above.
    EXPECT_GT(hits, RAY_COUNT / 10);
}

TEST(Bvh, AnyHitAgreesWithTheNearestHit)
{
    const BvhAggregate bvh(makeSpheres(777));
    std::mt19937 rng(42);
    std::uniform_real_distribution<double> coord(-SPREAD * 1.5, SPREAD * 1.5);

    for (int i = 0; i < RAY_COUNT; ++i) {
        const Point3d origin{coord(rng), coord(rng), coord(rng)};
        const Vector3d direction =
            Vector3d{coord(rng), coord(rng), coord(rng)}.normalize();
        const Ray nearest{origin, direction};
        const Ray any{origin, direction};

        const bool found = bvh.intersect(nearest).has_value();

        ASSERT_EQ(bvh.intersectP(any), found) << "ray " << i
            << ": intersectP and intersect disagree on whether anything is hit";
    }
}

TEST(Bvh, EmptyAggregateHitsNothing)
{
    const BvhAggregate bvh({});
    const Ray ray{Point3d{0.0, 0.0, 0.0}, Vector3d{0.0, 0.0, 1.0}};

    EXPECT_FALSE(bvh.intersect(ray).has_value());
    EXPECT_FALSE(bvh.intersectP(ray));
}
