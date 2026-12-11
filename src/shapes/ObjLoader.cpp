/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** ObjLoader
*/

#include "ObjLoader.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace raytracer::shape {
namespace {

[[noreturn]] void fail(
    const std::string &path, std::size_t line, const std::string &what)
{
    throw std::runtime_error(
        path + ":" + std::to_string(line) + ": " + what);
}

// An .obj face reference is "v", "v/vt", "v//vn" or "v/vt/vn": the vertex
// index is always the token before the first slash, so one path handles all
// four. Indices are 1-based; a negative one counts back from the newest
// vertex, which some exporters emit.
std::size_t parseRef(const std::string &token, std::size_t vertexCount,
    const std::string &path, std::size_t line)
{
    const std::string head = token.substr(0, token.find('/'));
    long long raw          = 0;

    if (head.empty())
        fail(path, line, "face vertex reference is empty");
    try {
        std::size_t consumed = 0;
        raw                  = std::stoll(head, &consumed);
        if (consumed != head.size())
            fail(path, line, "malformed face vertex reference '" + head + "'");
    } catch (const std::invalid_argument &) {
        fail(path, line, "malformed face vertex reference '" + head + "'");
    } catch (const std::out_of_range &) {
        fail(path, line, "face vertex reference out of range '" + head + "'");
    }

    const long long resolved = raw < 0
        ? static_cast<long long>(vertexCount) + raw
        : raw - 1;

    // An .obj is untrusted input, so every index is checked before it is
    // stored -- the renderer indexes the vector unchecked later.
    if (resolved < 0
        || static_cast<std::size_t>(resolved) >= vertexCount)
        fail(path, line,
            "face references vertex " + std::to_string(raw) + " but only "
                + std::to_string(vertexCount) + " vertices are defined");
    return static_cast<std::size_t>(resolved);
}

maths::Point3d parseVertex(
    std::istringstream &iss, const std::string &path, std::size_t line)
{
    double x = 0;
    double y = 0;
    double z = 0;

    if (!(iss >> x >> y >> z))
        fail(path, line, "vertex needs three coordinates");
    return maths::Point3d{x, y, z};
}

} // namespace

ObjMesh loadObj(const std::string &path)
{
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("cannot open .obj file: " + path);

    ObjMesh mesh;
    std::string text;
    std::size_t line = 0;

    while (std::getline(file, text)) {
        ++line;
        std::istringstream iss(text);
        std::string keyword;

        // Anything that is not a vertex or a face -- vn, vt, g, o, s,
        // usemtl, mtllib, comments, blank lines -- is ignored.
        if (!(iss >> keyword))
            continue;
        if (keyword == "v") {
            mesh.vertices.push_back(parseVertex(iss, path, line));
            continue;
        }
        if (keyword != "f")
            continue;

        std::vector<std::size_t> face;
        std::string token;
        while (iss >> token)
            face.push_back(parseRef(token, mesh.vertices.size(), path, line));
        if (face.size() < 3)
            fail(path, line,
                "face needs at least three vertices, got "
                    + std::to_string(face.size()));

        // Fan-triangulate: covers the quads and n-gons exporters emit.
        for (std::size_t i = 1; i + 1 < face.size(); ++i)
            mesh.indices.push_back({face[0], face[i], face[i + 1]});
    }

    if (mesh.indices.empty())
        throw std::runtime_error("no faces found in .obj file: " + path);
    return mesh;
}

} // namespace raytracer::shape
