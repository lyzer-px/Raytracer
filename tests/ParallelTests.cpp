/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** ParallelTests
*/

#include <gtest/gtest.h>

#include <atomic>
#include <vector>

#include "Parallel.hpp"

using raytracer::integrator::parallelRows;

// The only way the helper can be wrong is dispatching a row twice or not at
// all, so count visits per row rather than just the total.
TEST(Parallel, VisitsEveryRowExactlyOnce)
{
    constexpr int HEIGHT = 1000;
    std::vector<std::atomic<int>> visits(HEIGHT);

    parallelRows(HEIGHT, [&](const int y) { ++visits[y]; });

    for (int y = 0; y < HEIGHT; ++y)
        EXPECT_EQ(visits[y].load(), 1) << "row " << y;
}

TEST(Parallel, SumsCorrectlyUnderContention)
{
    constexpr int HEIGHT = 5000;
    std::atomic<long long> total{0};

    parallelRows(HEIGHT, [&](const int y) { total += y; });

    EXPECT_EQ(total.load(),
        static_cast<long long>(HEIGHT) * (HEIGHT - 1) / 2);
}

TEST(Parallel, ZeroHeightRunsNothingAndReturns)
{
    std::atomic<int> calls{0};

    parallelRows(0, [&](int) { ++calls; });

    EXPECT_EQ(calls.load(), 0);
}

TEST(Parallel, SingleRow)
{
    std::atomic<int> calls{0};

    parallelRows(1, [&](const int y) {
        EXPECT_EQ(y, 0);
        ++calls;
    });

    EXPECT_EQ(calls.load(), 1);
}
