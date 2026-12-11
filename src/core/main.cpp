/*
** EPITECH PROJECT, 2026
** OOP
** File description:
**
*/

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>

#include "Denoiser.hpp"
#include "RecursiveIntegrator.hpp"
#include "Scene.hpp"
#include "SceneBuilder.hpp"
#include "SimpleIntegrator.hpp"

void start(const std::string configPath)
{
    constexpr auto width  = 1920;
    constexpr auto height = 1080;

    std::ifstream ifs(configPath);
    if (!ifs)
        throw std::runtime_error(
            std::string("Failed to open config file: ") + configPath);

    nlohmann::json config;
    ifs >> config;

    raytracer::camera::Film film(width, height);
    raytracer::scene::SceneBuilder builder;
    raytracer::integrator::RecursiveIntegrator integrator(
        config.value("max_depth", 5), config.value("samples_per_pixel", 32));

    builder.buildScene(config);
    integrator.render(*builder.scene(), *builder.camera(), film);

    // The image is named after the scene: config/cube.json -> cube.ppm.
    const std::string stem = std::filesystem::path(configPath).stem().string();
    const std::string outputPath = (stem.empty() ? "output" : stem) + ".ppm";
    raytracer::camera::Film::write(raytracer::camera::denoise(film),
        outputPath);

    std::cout << "Rendered: " << outputPath << "\n";
}

int main(const int ac, char **av)
{
    try {
        if (ac != 2) {
            std::cerr << "Usage: " << av[0] << " <config.json>" << std::endl;
            return 84;
        }
        start(av[1]);

    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 84;
    }

    return 0;
}
