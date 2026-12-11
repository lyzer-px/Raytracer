/*
** EPITECH PROJECT, 2025
** Raytracer
** File description:
** ConfigParser.cpp
*/

#include "SceneBuilder.hpp"

#include <string>

#include "AmbientLight.hpp"
#include "Dielectric.hpp"
#include "DirectionalLight.hpp"
#include "GeometricPrimitive.hpp"
#include "Lambertian.hpp"
#include "Metal.hpp"
#include "PerspectiveCamera.hpp"
#include "Cone.hpp"
#include "Cylinder.hpp"
#include "Disk.hpp"
#include "Emissive.hpp"
#include "AreaLight.hpp"
#include "BvhAggregate.hpp"
#include "PointLight.hpp"
#include "ObjLoader.hpp"
#include "Triangle.hpp"
#include "Plane.hpp"
#include "Serializer.hpp"
#include "Sphere.hpp"
#include "Transform.hpp"

namespace raytracer::scene {
// NOLINTNEXTLINE(readability-function-cognitive-complexity)

SceneBuilder::SceneBuilder()
{
    registerCreators();
}

void SceneBuilder::registerCreators()
{
    _materialFactory.registerCreator<material::Lambertian>("lambertian");
    _materialFactory.registerCreator<material::Metal>("metal");
    _materialFactory.registerCreator<material::Dielectric>("dielectric");
    _materialFactory.registerCreator<material::Emissive>("emissive");
    _shapeFactory.registerCreator<shape::Sphere>("sphere");
    _shapeFactory.registerCreator<shape::Triangle>("triangle");
    _shapeFactory.registerCreator<shape::Plane>("plane");
    _shapeFactory.registerCreator<shape::Disk>("disk");
    _shapeFactory.registerCreator<shape::Cylinder>("cylinder");
    _shapeFactory.registerCreator<shape::Cone>("cone");
    _primitiveFactory.registerCreator<shape::GeometricPrimitive>(
        "geometric_primitive");
    _lightFactory.registerCreator<light::AmbientLight>("ambient");
    _lightFactory.registerCreator<light::DirectionalLight>("directional");
    _lightFactory.registerCreator<light::PointLight>("point");
    _lightFactory.registerCreator<light::AreaLight>("area");
}

void SceneBuilder::buildScene(nlohmann::json &config)
{
    try {
        _scene = std::make_unique<Scene>();
        buildBackground(config);
        buildCamera(config);
        buildMaterials(config);
        buildPrimitives(config);
        buildLights(config);
        _scene->buildAccelerator();
    } catch (const std::exception &e) {
        throw std::runtime_error(
            std::string("Error building scene: ") + e.what());
    }
}

void SceneBuilder::buildBackground(const nlohmann::json &config) const
{
    if (config.contains("background_color"))
        _scene->setBackgroundColor(
            config.at("background_color").get<maths::Color>());
}

void SceneBuilder::buildCamera(const nlohmann::json &config)
{
    if (config.contains("camera"))
        _camera = camera::PerspectiveCamera::create(config.at("camera"));
}

void SceneBuilder::buildMaterials(const nlohmann::json &config)
{
    if (!config.contains("materials"))
        return;
    for (const auto &material: config.at("materials")) {
        auto tmp = _materialFactory.create(
            material.at("type").get<std::string>(), material["config"]);
        _scene->addMaterial(material["id"].get<std::string>(), tmp);
    }
}

void SceneBuilder::buildPrimitives(const nlohmann::json &config)
{
    if (!config.contains("primitives"))
        return;
    for (const auto &primitive: config.at("primitives")) {
        if (primitive["type"] == "mesh") {
            buildMesh(primitive);
            continue;
        }
        const auto &shapeConfig = primitive["shape"]["config"];
        auto objectToWorld      = shapeConfig.contains("position")
            ? maths::Transform::translate(
                shapeConfig.at("position").get<maths::Vector3d>())
            : maths::Transform{};
        if (primitive.contains("transform"))
            objectToWorld = objectToWorld * parseTransform(
                primitive["transform"]);
        auto shapeTmp = _shapeFactory.create(
            primitive.at("shape").at("type").get<std::string>(), shapeConfig);
        auto tmp = _primitiveFactory.create(
            primitive["type"].get<std::string>(),
            maths::Transform::inverse(objectToWorld), objectToWorld, shapeTmp,
            _scene->getMaterial(primitive["material_id"].get<std::string>()));
        _scene->addPrimitive(tmp);
    }
}

void SceneBuilder::buildLights(const nlohmann::json &config)
{
    if (!config.contains("lights"))
        return;
    for (const auto &light: config.at("lights")) {
        auto tmp = _lightFactory.create(
            light.at("type").get<std::string>(), light["config"]);
        _scene->addLight(tmp);
    }
}

const std::unique_ptr<Scene> &SceneBuilder::scene() const
{
    return _scene;
}

const std::unique_ptr<camera::PerspectiveCamera> &SceneBuilder::camera() const
{
    return _camera;
}

shape::ObjMesh SceneBuilder::meshFromJson(const nlohmann::json &cfg)
{
    shape::ObjMesh mesh;

    for (const auto &v: cfg.at("vertices"))
        mesh.vertices.push_back(v.get<maths::Point3d>());

    const auto count = mesh.vertices.size();
    for (const auto &tri: cfg.at("indices")) {
        if (tri.size() != 3)
            throw std::runtime_error("mesh index entry must have 3 vertices");

        std::array<std::size_t, 3> face{};
        for (std::size_t i = 0; i < 3; ++i) {
            const auto index = tri[i].get<long long>();
            // Checked here because the renderer indexes the vector unchecked.
            if (index < 0 || static_cast<std::size_t>(index) >= count)
                throw std::runtime_error("mesh index "
                    + std::to_string(index) + " out of range, only "
                    + std::to_string(count) + " vertices are defined");
            face[i] = static_cast<std::size_t>(index);
        }
        mesh.indices.push_back(face);
    }
    return mesh;
}

void SceneBuilder::buildMesh(const nlohmann::json &primitive)
{
    const auto &cfg          = primitive["config"];
    material::IMaterial *mat =
        _scene->getMaterial(primitive["material_id"].get<std::string>());

    auto mesh = cfg.contains("file")
        ? shape::loadObj(cfg.at("file").get<std::string>())
        : meshFromJson(cfg);

    const auto objectToWorld = primitive.contains("transform")
        ? parseTransform(primitive["transform"])
        : maths::Transform{};

    // Baked into the vertices once rather than stored per triangle: every
    // triangle of a mesh shares the same pair of transforms, so a real .obj
    // would otherwise carry two 4x4 matrices per face and transform every ray
    // again for each face tested.
    for (auto &v: mesh.vertices)
        v = objectToWorld(v);

    std::vector<std::unique_ptr<shape::IPrimitive>> prims;
    prims.reserve(mesh.indices.size());
    for (const auto &tri: mesh.indices) {
        std::unique_ptr<shape::IShape> s = std::make_unique<shape::Triangle>(
            mesh.vertices[tri[0]], mesh.vertices[tri[1]],
            mesh.vertices[tri[2]]);
        prims.push_back(shape::GeometricPrimitive::create(
            maths::Transform{}, maths::Transform{}, s, mat));
    }

    std::unique_ptr<shape::IPrimitive> bvh =
        std::make_unique<accelerator::BvhAggregate>(std::move(prims));
    _scene->addPrimitive(bvh);
}

maths::Transform SceneBuilder::parseTransform(const nlohmann::json &operations)
{
    maths::Transform result;
    for (const auto &op: operations) {
        if (op.contains("translate"))
            result = result * maths::Transform::translate(
                op["translate"].get<maths::Vector3d>());
        else if (op.contains("scale")) {
            const auto s = op["scale"].get<maths::Vector3d>();
            result = result * maths::Transform::scale(s.x(), s.y(), s.z());
        } else if (op.contains("rotateX"))
            result = result * maths::Transform::rotateX(
                op["rotateX"].get<double>());
        else if (op.contains("rotateY"))
            result = result * maths::Transform::rotateY(
                op["rotateY"].get<double>());
        else if (op.contains("rotateZ"))
            result = result * maths::Transform::rotateZ(
                op["rotateZ"].get<double>());
    }
    return result;
}
} // namespace raytracer::scene
