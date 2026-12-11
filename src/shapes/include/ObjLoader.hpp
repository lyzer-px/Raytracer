/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** ObjLoader
*/

#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "Vector.hpp"

namespace raytracer::shape {

// Triangle soup: exactly what SceneBuilder::buildMesh already consumes.
struct ObjMesh {
    std::vector<maths::Point3d> vertices;
    std::vector<std::array<std::size_t, 3>> indices;
};

// Reads the "v" and "f" records of a Wavefront .obj. Vertex normals, texture
// coordinates, groups and materials are ignored: Triangle has no slot for
// them and materials come from the scene's material_id.
// Throws std::runtime_error, naming the line, on anything malformed.
ObjMesh loadObj(const std::string &path);

} // namespace raytracer::shape
