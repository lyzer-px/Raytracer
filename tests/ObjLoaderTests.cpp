/*
** EPITECH PROJECT, 2026
** raytracer
** File description:
** ObjLoaderTests
*/

#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unistd.h>

#include "ObjLoader.hpp"

using raytracer::shape::loadObj;

namespace {
// Writes an .obj to a unique temp path and removes it on destruction.
class TempObj {
public:
    explicit TempObj(const std::string &contents)
    {
        // mkstemp rather than tmpnam: tmpnam races between the name and the
        // open, and the linker warns about it.
        std::string tmpl = "/tmp/raytracer_objtest_XXXXXX";
        const int fd     = ::mkstemp(tmpl.data());

        if (fd < 0)
            throw std::runtime_error("cannot create temp .obj");
        ::close(fd);
        _path = tmpl;

        std::ofstream out(_path);
        out << contents;
    }

    ~TempObj()
    {
        std::remove(_path.c_str());
    }

    TempObj(const TempObj &)            = delete;
    TempObj &operator=(const TempObj &) = delete;

    [[nodiscard]] const std::string &path() const
    {
        return _path;
    }

private:
    std::string _path;
};
} // namespace

TEST(ObjLoader, ParsesVerticesAndTriangle)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");

    const auto mesh = loadObj(obj.path());

    ASSERT_EQ(mesh.vertices.size(), 3U);
    ASSERT_EQ(mesh.indices.size(), 1U);
    EXPECT_EQ(mesh.indices[0][0], 0U);
    EXPECT_EQ(mesh.indices[0][1], 1U);
    EXPECT_EQ(mesh.indices[0][2], 2U);
    EXPECT_DOUBLE_EQ(mesh.vertices[1].x(), 1.0);
    EXPECT_DOUBLE_EQ(mesh.vertices[2].y(), 1.0);
}

TEST(ObjLoader, FanTriangulatesQuad)
{
    const TempObj obj(
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n");

    const auto mesh = loadObj(obj.path());

    ASSERT_EQ(mesh.indices.size(), 2U);
    EXPECT_EQ(mesh.indices[0], (std::array<std::size_t, 3>{0, 1, 2}));
    EXPECT_EQ(mesh.indices[1], (std::array<std::size_t, 3>{0, 2, 3}));
}

TEST(ObjLoader, AcceptsAllFourReferenceForms)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\n"
                      "vt 0 0\nvn 0 0 1\n"
                      "f 1 2 3\nf 1/1 2/1 3/1\n"
                      "f 1//1 2//1 3//1\nf 1/1/1 2/1/1 3/1/1\n");

    const auto mesh = loadObj(obj.path());

    ASSERT_EQ(mesh.indices.size(), 4U);
    for (const auto &tri: mesh.indices)
        EXPECT_EQ(tri, (std::array<std::size_t, 3>{0, 1, 2}));
}

TEST(ObjLoader, ResolvesNegativeIndicesRelativeToEnd)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n");

    const auto mesh = loadObj(obj.path());

    ASSERT_EQ(mesh.indices.size(), 1U);
    EXPECT_EQ(mesh.indices[0], (std::array<std::size_t, 3>{0, 1, 2}));
}

TEST(ObjLoader, IgnoresCommentsGroupsAndMaterials)
{
    const TempObj obj("# a comment\nmtllib x.mtl\no thing\ng grp\ns off\n"
                      "usemtl red\nv 0 0 0\nv 1 0 0\nv 0 1 0\n\nf 1 2 3\n");

    const auto mesh = loadObj(obj.path());

    EXPECT_EQ(mesh.vertices.size(), 3U);
    EXPECT_EQ(mesh.indices.size(), 1U);
}

TEST(ObjLoader, ThrowsOnMissingFile)
{
    EXPECT_THROW(loadObj("/nonexistent/path/to/file.obj"), std::runtime_error);
}

TEST(ObjLoader, ThrowsOnOutOfRangeIndex)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 9\n");

    EXPECT_THROW(loadObj(obj.path()), std::runtime_error);
}

TEST(ObjLoader, ThrowsOnZeroIndexBecauseObjIsOneBased)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 1 2\n");

    EXPECT_THROW(loadObj(obj.path()), std::runtime_error);
}

TEST(ObjLoader, ThrowsOnDegenerateFace)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2\n");

    EXPECT_THROW(loadObj(obj.path()), std::runtime_error);
}

TEST(ObjLoader, ThrowsOnShortVertex)
{
    const TempObj obj("v 0 0\nf 1 1 1\n");

    EXPECT_THROW(loadObj(obj.path()), std::runtime_error);
}

TEST(ObjLoader, ThrowsOnGarbageReference)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 abc\n");

    EXPECT_THROW(loadObj(obj.path()), std::runtime_error);
}

TEST(ObjLoader, ThrowsWhenNoFaces)
{
    const TempObj obj("v 0 0 0\nv 1 0 0\nv 0 1 0\n");

    EXPECT_THROW(loadObj(obj.path()), std::runtime_error);
}
