/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** Parallel
*/

#pragma once

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

namespace raytracer::integrator {

// Dynamic row scheduling: a row of background costs far less than a row of
// geometry, so fixed bands would leave cores idle waiting on the slowest one.
template <typename F> void parallelRows(int height, F &&renderRow)
{
    std::atomic<int> next{0};
    const unsigned count = std::max(1U, std::thread::hardware_concurrency());
    std::vector<std::jthread> workers;

    workers.reserve(count);
    for (unsigned i = 0; i < count; ++i)
        workers.emplace_back([&] {
            for (int y = next++; y < height; y = next++)
                renderRow(y);
        });
} // jthread destructors join

} // namespace raytracer::integrator
