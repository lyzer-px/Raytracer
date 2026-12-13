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

void start(const std::string configPath)
{
    std::ifstream ifs(configPath);
    if (!ifs)
        throw std::runtime_error(
            std::string("Failed to open config file: ") + configPath);

    nlohmann::json config;
    ifs >> config;

    // The film used to be hardcoded while camera.resolution set only the
    // aspect ratio, so a 4:3 scene came out stretched.
    auto width  = 1920;
    auto height = 1080;
    if (config.contains("camera") && config["camera"].contains("resolution")) {
        width  = config["camera"]["resolution"].at(0).get<int>();
        height = config["camera"]["resolution"].at(1).get<int>();
    }
    // Checked here because Film only asserts, and asserts are off in Release.
    if (width <= 0 || height <= 0)
        throw std::runtime_error("camera resolution must be positive, got "
            + std::to_string(width) + "x" + std::to_string(height));

    raytracer::camera::Film film(width, height);
    raytracer::scene::SceneBuilder builder;
    raytracer::integrator::RecursiveIntegrator integrator(
        config.value("max_depth", 5), config.value("samples_per_pixel", 32));

    builder.buildScene(config);
    integrator.render(*builder.scene(), *builder.camera(), film);

    // The image is named after the scene: config/cube.json -> renders/cube.ppm.
    const std::string stem = std::filesystem::path(configPath).stem().string();
    const std::string outputPath = "renders/" + (stem.empty() ? "output" : stem) + ".ppm";
    // Nothing else creates this: it is gitignored, so a fresh clone has none
    // and the whole render would be thrown away at the write.
    std::filesystem::create_directories("renders");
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
