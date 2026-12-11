# Raytracer

A physically-based raytracer written in C++20. Scenes are described in JSON and
rendered to a PPM image, on all your cores.

![Copper cube loaded from assets/cube.obj](docs/images/cube.png)

*`config/cube.json` — a Wavefront `.obj` mesh with a measured-copper conductor
material, lit by an area light. 1920×1080, 128 samples per pixel, 8.6s on 16
cores.*

## Features

- **Shapes:** sphere, plane, disk, cylinder, cone, triangle, triangle mesh
- **Meshes:** inline vertices/indices, or a Wavefront `.obj` file
- **Materials:** Lambertian, metal (conductor eta/k with roughness), dielectric, emissive
- **Lights:** ambient, directional, point, area (soft shadows)
- **Camera:** perspective with look-at transform
- **Acceleration:** BVH aggregate, with a second BVH per mesh
- **Integrators:** simple (direct lighting), recursive (multi-bounce)
- **Parallel:** scanlines are pulled from an atomic cursor by `std::jthread` workers
- **Post:** 5×5 joint bilateral denoise before writing

## Build

Requires CMake 3.28+ and clang++.

```bash
cmake -S . -B build
cmake --build build -j
```

Release is the default build type (`-O3 -march=native` plus LTO). The binary
lands in the repository root as `raytracer`.

## Usage

```bash
./raytracer config/cube.json
```

The image is written to `output7.ppm` in the current directory.

> The film is fixed at 1920×1080 in `src/core/main.cpp`; the scene's
> `resolution` only sets the camera's aspect ratio.

### Sample scenes

| Scene | What it shows |
|-------|---------------|
| `config/cube.json` | `.obj` loading, conductor material, area light (the image above) |
| `config/material_study.json` | roughness sweep, measured conductors, IOR sweep |
| `config/living_room.json` | indirect light and colour bleed |
| `config/beach.json` | Fresnel on water |
| `config/solar_system.json` | inverse-square falloff |
| `config/forest.json` | 1279 primitives — the BVH and the thread pool under load |

The five generated scenes come from `tools/make_scenes.py`.

## Scene format

```json
{
  "samples_per_pixel": 128,
  "max_depth": 5,
  "background_color": [8, 10, 18],

  "camera": {
    "resolution": [1920, 1080],
    "position":   [50.0, -65.0, 30.0],
    "target":     [0.0,   0.0,  10.0],
    "up":         [0.0,   0.0,   1.0],
    "fov":        50.0
  },

  "materials": [
    { "id": "copper", "type": "metal",
      "config": { "eta": [0.27, 0.83, 1.08], "k": [3.61, 2.57, 2.32], "fuzz": 0.0 } }
  ],

  "primitives": [
    { "type": "mesh", "material_id": "copper",
      "config": { "file": "assets/cube.obj" } }
  ],

  "lights": [
    { "type": "area",
      "config": { "position": [0, 0, 50], "normal": [0, 0, -1],
                  "radius": 20.0, "radiance": [3000, 2500, 2000] } }
  ]
}
```

`samples_per_pixel` defaults to 32 and `max_depth` to 5.

### Meshes

A mesh primitive takes either a path to a `.obj` file:

```json
{ "type": "mesh", "material_id": "copper",
  "transform": [{ "rotateZ": 45.0 }, { "translate": [0, 0, 5] }],
  "config": { "file": "assets/cube.obj" } }
```

or the geometry inline:

```json
{ "type": "mesh", "material_id": "copper",
  "config": {
    "vertices": [[-10, -10, 0], [10, -10, 0], [10, 10, 0]],
    "indices":  [[0, 1, 2]]
  } }
```

The loader handles the `v`, `v/vt`, `v//vn` and `v/vt/vn` face forms, negative
indices and n-gon fans; everything else (normals, UVs, materials) is ignored.
The mesh transform is baked into the vertices once, at load.

### Shapes

Every shape takes an optional `reverse_orientation`. A shape is placed by
`position` in its config, by a `transform` list on the primitive, or both.

| Type       | Config fields                          |
|------------|----------------------------------------|
| `sphere`   | `radius`                               |
| `plane`    | *(none — the z=0 plane, then transform it)* |
| `disk`     | `radius`, `inner_radius`               |
| `cylinder` | `radius`, `z_min`, `z_max`             |
| `cone`     | `radius`, `z_min`, `z_max`             |
| `triangle` | `v0`, `v1`, `v2`                       |

### Materials

| Type         | Config fields                                  |
|--------------|------------------------------------------------|
| `lambertian` | `albedo` (RGB 0–255)                           |
| `metal`      | `eta`, `k` (per-channel conductor IOR), `fuzz` |
| `dielectric` | `ior`                                          |
| `emissive`   | `radiance`                                     |

### Lights

| Type          | Config fields                                 |
|---------------|-----------------------------------------------|
| `ambient`     | `radiance`                                    |
| `directional` | `direction`, `radiance`                       |
| `point`       | `position`, `intensity`                       |
| `area`        | `position`, `normal`, `radius`, `radiance`    |

### Transforms

A `transform` is a list of operations applied in order: `translate`, `scale`
(both vectors), and `rotateX` / `rotateY` / `rotateZ` (degrees).

## Tests

The test target is excluded from the default build, so name it:

```bash
cmake --build build --target unit_tests -j && ctest --test-dir build
```

143 tests.

## License

See [LICENCE](LICENCE).
