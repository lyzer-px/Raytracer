#!/usr/bin/env python3
"""Generates the demo scenes in config/.

Conventions taken from the existing configs and the loaders:
  - Z is up; camera "up" is [0, 0, 1].
  - Colours are 0-255 and divided by 255 on load, so a radiance of 510 means
    2.0. Light radiance is deliberately allowed past 255.
  - Plane is the z=0 plane, double sided. Cylinder/Cone run along z between
    z_min and z_max. Disk sits on z=0 and takes inner_radius.
  - "position" in a shape config becomes a translation; "transform" on the
    primitive is applied before it.
  - Area light falloff is radiance * cos * pi * r^2 / dist^2, so a small or
    distant light needs a large radiance to read.
  - Triangle normals come from e1 x e2 with no flip, so face winding must be
    counter-clockwise seen from outside or the face shades black.

Measured eta/k for the metals; IORs are the real ones (water 1.33, glass 1.5,
diamond 2.42) -- that is the physically based part worth showing off.
"""
import json
import math
import os
import random

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                   "config")

# --- measured optical constants -------------------------------------------
METALS = {
    "gold":      ([0.17, 0.35, 1.50], [3.10, 2.70, 1.90]),
    "silver":    ([0.04, 0.05, 0.10], [3.87, 3.50, 3.23]),
    "copper":    ([0.27, 0.68, 1.32], [3.61, 2.62, 2.29]),
    "aluminium": ([1.35, 0.97, 0.62], [7.47, 6.40, 5.30]),
    "iron":      ([2.91, 2.95, 2.58], [3.09, 2.93, 2.77]),
    "titanium":  ([2.74, 2.54, 2.27], [3.84, 3.43, 3.04]),
    "cobalt":    ([2.06, 2.37, 2.56], [4.29, 4.06, 3.72]),
    "chromium":  ([3.13, 3.33, 2.73], [3.30, 3.33, 3.17]),
}


def metal(name, base, fuzz=0.0):
    eta, k = METALS[base]
    return {"id": name, "type": "metal",
            "config": {"eta": eta, "k": k, "fuzz": fuzz}}


def matte(name, rgb):
    return {"id": name, "type": "lambertian", "config": {"albedo": list(rgb)}}


def glass(name, ior):
    return {"id": name, "type": "dielectric", "config": {"ior": ior}}


def glow(name, rgb):
    return {"id": name, "type": "emissive", "config": {"radiance": list(rgb)}}


# --- primitive helpers ----------------------------------------------------
def shape(mat, kind, cfg, transform=None):
    p = {"type": "geometric_primitive", "material_id": mat,
         "shape": {"type": kind, "config": cfg}}
    if transform:
        p["transform"] = transform
    return p


def sphere(mat, centre, radius):
    return shape(mat, "sphere", {"radius": radius, "position": list(centre)})


def plane(mat, z=0.0):
    return shape(mat, "plane", {"position": [0.0, 0.0, z]})


def disk(mat, centre, radius, inner=0.0, transform=None):
    cfg = {"radius": radius, "position": list(centre)}
    if inner:
        cfg["inner_radius"] = inner
    return shape(mat, "disk", cfg, transform)


def cylinder(mat, centre, radius, z0, z1, transform=None):
    return shape(mat, "cylinder",
                 {"radius": radius, "z_min": z0, "z_max": z1,
                  "position": list(centre)}, transform)


def cone(mat, centre, radius, z0, z1, transform=None):
    return shape(mat, "cone",
                 {"radius": radius, "z_min": z0, "z_max": z1,
                  "position": list(centre)}, transform)


def mesh(mat, verts, idx, transform=None):
    p = {"type": "mesh", "material_id": mat,
         "config": {"vertices": [list(v) for v in verts],
                    "indices": [list(i) for i in idx]}}
    if transform:
        p["transform"] = transform
    return p


def box(mat, lo, hi, transform=None):
    """Axis-aligned box as 12 triangles, all normals facing outward."""
    (x0, y0, z0), (x1, y1, z1) = lo, hi
    v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
         (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    i = [(0, 3, 2), (0, 2, 1),   # bottom, -z
         (4, 5, 6), (4, 6, 7),   # top, +z
         (0, 1, 5), (0, 5, 4),   # -y
         (3, 7, 6), (3, 6, 2),   # +y
         (0, 4, 7), (0, 7, 3),   # -x
         (1, 2, 6), (1, 6, 5)]   # +x
    return mesh(mat, v, i, transform)


def quad(mat, a, b, c, d, transform=None):
    """Single-sided quad; a,b,c,d counter-clockwise seen from the front."""
    return mesh(mat, [a, b, c, d], [(0, 1, 2), (0, 2, 3)], transform)


def deg(a):
    """Transform::rotateX/Y/Z take radians, so scene angles are converted."""
    return math.radians(a)


def ambient(rgb):
    return {"type": "ambient", "config": {"radiance": list(rgb)}}


def sun(direction, rgb):
    return {"type": "directional",
            "config": {"direction": list(direction), "radiance": list(rgb)}}


def area(pos, normal, radius, rgb):
    return {"type": "area",
            "config": {"position": list(pos), "normal": list(normal),
                       "radius": radius, "radiance": list(rgb)}}


def point(pos, intensity):
    return {"type": "point",
            "config": {"position": list(pos), "intensity": list(intensity)}}


def camera(pos, target, fov, res=(1920, 1080)):
    return {"resolution": list(res), "position": list(pos),
            "target": list(target), "up": [0.0, 0.0, 1.0], "fov": fov}


def write(name, scene):
    path = os.path.join(OUT, name + ".json")
    with open(path, "w") as f:
        json.dump(scene, f, indent=2)
    n = len(scene["primitives"])
    print("%-22s %3d primitives  %d materials  %d lights"
          % (name + ".json", n, len(scene["materials"]), len(scene["lights"])))


# =========================================================================
# 1. Material study: the direct demonstration of the BRDFs.
#    Row 1 varies roughness only, row 2 varies eta/k only, row 3 varies IOR.
#    The surround is deliberately bright and varied: a dielectric can only
#    show its IOR if there is something for it to refract.
# =========================================================================
def material_study():
    mats = [matte("floor", (168, 164, 158)), matte("backdrop", (222, 218, 210)),
            matte("tile_dark", (96, 93, 90)), matte("wall_l", (176, 92, 72)),
            matte("wall_r", (72, 104, 148)), glow("softbox", (255, 248, 236))]
    prims = [plane("floor"),
             quad("backdrop", (-96, 62, 0), (96, 62, 0), (96, 62, 96),
                  (-96, 62, 96)),
             # Coloured side walls: they bounce colour into the metals and
             # give the glass something recognisable to bend.
             quad("wall_l", (-74, 54, 0), (-74, -40, 0), (-74, -40, 86),
                  (-74, 54, 86)),
             quad("wall_r", (74, -40, 0), (74, 54, 0), (74, 54, 86),
                  (74, -40, 86))]

    # Checker strip under the glass row: refraction is only legible against a
    # pattern, a flat colour hides it entirely.
    for i in range(-10, 11):
        if i % 2 == 0:
            prims.append(box("tile_dark", (i * 9.0, -30, 0.02),
                             (i * 9.0 + 9.0, 4, 0.08)))

    for i, f in enumerate([0.0, 0.06, 0.16, 0.32, 0.55]):
        name = "cu_%d" % i
        mats.append(metal(name, "copper", f))
        prims.append(sphere(name, (-50 + i * 25, 46, 8.0), 8.0))

    for i, m in enumerate(["gold", "silver", "aluminium", "chromium", "iron"]):
        name = "m_" + m
        mats.append(metal(name, m, 0.05))
        prims.append(sphere(name, (-50 + i * 25, 18, 8.0), 8.0))

    for i, (nm, ior) in enumerate([("water", 1.33), ("acrylic", 1.49),
                                   ("crown", 1.52), ("sapphire", 1.77),
                                   ("diamond", 2.42)]):
        name = "g_" + nm
        mats.append(glass(name, ior))
        prims.append(sphere(name, (-50 + i * 25, -12, 8.0), 8.0))

    prims.append(disk("softbox", (0, 20, 84), 30))
    lights = [ambient((44, 46, 52)),
              area((0, 20, 83), (0, 0, -1), 30, (620, 610, 592)),
              area((-52, -24, 40), (0.7, 0.3, -0.2), 14, (300, 290, 280)),
              sun((-0.4, 0.5, -0.75), (120, 118, 114))]
    # Camera lifted and pulled back so the three rows read as three rows.
    return {"background_color": (18, 20, 26),
            "samples_per_pixel": 500, "max_depth": 14,
            "camera": camera((0, -104, 62), (0, 16, 2), 48),
            "materials": mats, "primitives": prims, "lights": lights}


# =========================================================================
# 2. Living room: indirect light and colour bleeding off the walls.
#    The room encloses the camera (walls and ceiling run past it to y=-96),
#    otherwise rays leaving steeply upward escape and show background.
# =========================================================================
def living_room():
    mats = [matte("oak", (134, 96, 58)), matte("wall", (214, 208, 196)),
            matte("wall_warm", (206, 176, 150)), matte("ceiling", (238, 236, 232)),
            matte("rug", (150, 68, 58)), matte("sofa", (92, 104, 118)),
            matte("cushion", (196, 150, 96)), matte("wood_dark", (74, 52, 36)),
            matte("book_a", (152, 60, 52)), matte("book_b", (58, 86, 120)),
            matte("book_c", (206, 190, 140)), matte("plant", (62, 102, 58)),
            metal("lamp_brass", "gold", 0.08),
            metal("frame_steel", "aluminium", 0.12),
            glass("vase_glass", 1.52), glass("tumbler", 1.49),
            glow("daylight", (255, 250, 242)), glow("bulb", (255, 216, 156))]

    W, D, H, N = 86.0, 96.0, 52.0, -96.0
    prims = [
        plane("oak"),
        quad("ceiling", (-W, N, H), (-W, D, H), (W, D, H), (W, N, H)),
        quad("wall_warm", (-W, D, 0), (W, D, 0), (W, D, H), (-W, D, H)),
        quad("wall", (W, N, 0), (W, D, 0), (W, D, H), (W, N, H)),
        quad("wall", (-W, D, 0), (-W, N, 0), (-W, N, H), (-W, D, H)),
        box("rug", (-50, 2, 0.05), (50, 64, 0.45)),
    ]
    prims += [
        quad("daylight", (W - 0.4, 14, 11), (W - 0.4, 58, 11),
             (W - 0.4, 58, 44), (W - 0.4, 14, 44)),
        box("wall", (W - 2.6, 12, 9), (W - 0.4, 14, 46)),
        box("wall", (W - 2.6, 58, 9), (W - 0.4, 60, 46)),
        box("wall", (W - 2.6, 12, 44), (W - 0.4, 60, 46)),
    ]
    # Sofa, scaled up so it reads as furniture rather than a crate.
    prims += [
        box("sofa", (-52, 46, 0.45), (20, 76, 15)),
        box("sofa", (-52, 68, 15), (20, 76, 37)),
        box("sofa", (-52, 46, 15), (-42, 76, 27)),
        box("sofa", (10, 46, 15), (20, 76, 27)),
        box("cushion", (-38, 52, 15), (-22, 68, 22)),
        box("cushion", (-14, 52, 15), (2, 68, 22)),
    ]
    top = 15.0
    prims.append(box("wood_dark", (-28, 12, top), (18, 38, top + 1.6)))
    for lx, ly in [(-26, 14), (14, 14), (-26, 34), (14, 34)]:
        prims.append(box("wood_dark", (lx, ly, 0.45), (lx + 2.2, ly + 2.2, top)))
    # Glass on the table, sized so refraction is actually visible.
    prims += [
        sphere("vase_glass", (-16, 25, top + 7.2), 5.6),
        cylinder("tumbler", (4, 19, 0), 3.2, top + 1.6, top + 9.5),
        cylinder("tumbler", (12, 30, 0), 3.2, top + 1.6, top + 9.5),
        box("book_a", (-6, 28, top + 1.6), (8, 37, top + 3.0)),
        box("book_b", (-5, 29, top + 3.0), (7, 36, top + 4.2)),
    ]
    prims += [
        cylinder("lamp_brass", (34, 78, 0), 1.0, 0.0, 42.0),
        disk("lamp_brass", (34, 78, 0.1), 5.6),
        cone("lamp_brass", (34, 78, 0), 9.0, 42.0, 53.0),
        sphere("bulb", (34, 78, 45.5), 2.6),
    ]
    prims.append(box("wood_dark", (-74, D - 7, 22), (-32, D - 0.5, 23.4)))
    for i in range(8):
        bid = ["book_a", "book_b", "book_c"][i % 3]
        prims.append(box(bid, (-72 + i * 5.0, D - 6, 23.4),
                         (-68.6 + i * 5.0, D - 1.5, 31.5)))
    prims.append(box("frame_steel", (-26, D - 0.8, 28), (-4, D - 0.4, 44)))
    # Potted plant in the far corner to break up the empty wall.
    prims.append(cylinder("wood_dark", (-66, 70, 0), 6.0, 0.0, 9.0))
    for k, (dx, dy, r) in enumerate([(0, 0, 9.0), (-5, 3, 6.5), (6, -3, 6.0),
                                     (2, 6, 5.5), (-4, -5, 5.0)]):
        prims.append(sphere("plant", (-66 + dx, 70 + dy, 14 + k * 3.4), r))

    lights = [
        ambient((30, 33, 40)),
        area((W - 3.2, 36, 27), (-1, -0.12, -0.16), 16.0, (980, 990, 1010)),
        point((34, 78, 45.5), (2900, 2250, 1450)),
        area((-10, 8, H - 2), (0, 0.1, -1), 22.0, (130, 128, 122)),
    ]
    return {"background_color": (120, 140, 170),
            "samples_per_pixel": 420, "max_depth": 14,
            "camera": camera((-6, -52, 27), (-6, 46, 16), 56),
            "materials": mats, "primitives": prims, "lights": lights}


# =========================================================================
# 3. Beach: flat water is a mirror at grazing incidence. The sun's glitter
#    path is a genuine specular reflection -- a dielectric gets no direct
#    light, so the sea can only show the sun by a bounce ray actually
#    hitting the sun's disc.
# =========================================================================
def beach():
    mats = [matte("sand", (208, 186, 148)), matte("wet_sand", (142, 120, 90)),
            glass("water", 1.33), matte("deep", (14, 34, 44)),
            matte("rock", (88, 84, 80)), matte("rock_pale", (132, 126, 116)),
            matte("ball_red", (198, 62, 54)), matte("ball_white", (238, 236, 230)),
            metal("can", "aluminium", 0.2), glass("bottle", 1.52),
            matte("wood", (112, 88, 62)), matte("rope", (176, 156, 120)),
            glow("sundisc", (255, 226, 176))]

    prims = [plane("sand")]
    # Damp strip, then the sea. The dark bed under the water is what gives
    # the sea its colour; the dielectric sheet only reflects and refracts.
    prims.append(box("wet_sand", (-1400, 46, 0.02), (1400, 96, 0.12)))
    # Wet apron: a thin sheet of water left by the last wave. Being a
    # dielectric it mirrors the posts and the sky at grazing angles, which is
    # what actually sells wet sand.
    prims.append(quad("water", (-1400, 48, 0.30), (1400, 48, 0.30),
                      (1400, 93, 0.30), (-1400, 93, 0.30)))
    prims.append(box("deep", (-1400, 92, -22.0), (1400, 4200, 0.9)))
    prims.append(quad("water", (-1400, 92, 1.2), (1400, 92, 1.2),
                      (1400, 4200, 1.2), (-1400, 4200, 1.2)))

    # Low sun: large and close to the horizon so its reflection runs back
    # toward the camera as a glitter path across the water.
    prims.append(sphere("sundisc", (-70, 2600, 165), 92))

    rng = random.Random(7)
    for _ in range(40):
        x, y = rng.uniform(-220, 220), rng.uniform(-50, 60)
        r = rng.uniform(0.8, 3.6)
        prims.append(sphere("rock" if rng.random() < 0.6 else "rock_pale",
                            (x, y, r * 0.55), r))
    for _ in range(9):
        x, y = rng.uniform(-260, 260), rng.uniform(64, 110)
        r = rng.uniform(4.5, 11.0)
        prims.append(sphere("rock", (x, y, r * 0.5), r))

    prims += [
        sphere("ball_red", (30, 8, 7.5), 7.5),
        sphere("ball_white", (46, 22, 3.4), 3.4),
        cylinder("can", (-18, 2, 0), 2.2, 0.0, 6.6),
        disk("can", (-18, 2, 6.6), 2.2),
        cylinder("bottle", (-34, 16, 0), 2.8, 0.0, 9.5),
        sphere("bottle", (-34, 16, 11.0), 2.1),
    ]
    # Leaning windbreak posts with a rope line: gives the eye a near-field
    # reference so the sea reads as distant.
    for i in range(11):
        px = -140 + i * 26
        prims.append(cylinder("wood", (px, 44, 0), 1.3, 0.0,
                              rng.uniform(11.0, 17.0),
                              [{"rotateY": deg(rng.uniform(-9, 9))}]))
    prims.append(box("rope", (-142, 43.6, 12.5), (122, 44.4, 13.1)))

    lights = [
        ambient((62, 80, 112)),
        sun((0.02, -1.0, -0.14), (330, 252, 182)),
        sun((0.0, 0.2, -1.0), (60, 78, 106)),
    ]
    # Raised and tilted down so the waterline sits around the middle third.
    return {"background_color": (170, 198, 228),
            "samples_per_pixel": 420, "max_depth": 12,
            "camera": camera((2, -26, 11), (0, 300, 26), 64),
            "materials": mats, "primitives": prims, "lights": lights}


# =========================================================================
# 4. Solar system: strict inverse-square falloff from a single star.
#    The sun's body is opaque and casts shadows, so a point light at the
#    centre would be occluded by its own surface and every planet would sit
#    in shadow. The star is therefore sampled by a ring of point lights just
#    outside its surface -- each planet sees the near half of the ring.
# =========================================================================
def solar_system():
    mats = [glow("sun_surface", (255, 242, 206)),
            matte("mercury", (126, 120, 112)), matte("venus", (218, 192, 150)),
            matte("earth_land", (66, 108, 74)), matte("earth_sea", (42, 74, 132)),
            glass("earth_air", 1.06),
            matte("mars", (182, 94, 58)), matte("jupiter", (202, 176, 140)),
            matte("jupiter_belt", (166, 134, 102)),
            matte("saturn", (210, 192, 150)), matte("ring", (182, 168, 138)),
            matte("moon", (166, 162, 158)), metal("probe", "titanium", 0.06),
            glow("star", (255, 255, 255))]

    R_SUN = 24.0
    prims = [sphere("sun_surface", (0, 0, 0), R_SUN)]

    # Radii chosen so the whole set stays inside roughly one stop of each
    # other after inverse-square: 70 -> 2.5x, 250 -> 0.19x of unity at 110.
    # A near-alignment: the planets sit within a narrow spread of headings so
    # one perpendicular viewpoint catches the whole chain. Real alignments are
    # rarer than this, but nothing here is physically impossible.
    BASE = 1.0

    def at(d, off):
        a = BASE + off
        return d * math.cos(a), d * math.sin(a)

    for name, d, r, off in [("mercury", 74, 4.4, -0.16), ("venus", 104, 7.6, 0.13),
                            ("mars", 158, 6.2, -0.10), ("jupiter", 208, 17.5, 0.09)]:
        px, py = at(d, off)
        prims.append(sphere(name, (px, py, 0), r))
    jx, jy = at(208, 0.09)
    prims.append(sphere("jupiter_belt", (jx, jy, 6.0), 14.2))

    ex, ey = at(132, 0.015)
    prims += [sphere("earth_sea", (ex, ey, 0), 7.2),
              sphere("earth_land", (ex + 2.6, ey - 1.9, 3.8), 4.4),
              sphere("earth_air", (ex, ey, 0), 7.8),
              sphere("moon", (ex + 16, ey + 6, 2.4), 2.1)]

    sx, sy = at(272, -0.05)
    prims += [sphere("saturn", (sx, sy, 0), 13.5),
              disk("ring", (sx, sy, 0), 31.0, inner=17.0,
                   transform=[{"rotateX": deg(24.0)}])]
    prims.append(sphere("probe", (64, 4, 16), 2.6))

    rng = random.Random(11)
    for _ in range(190):
        t, p = rng.uniform(0, 2 * math.pi), math.acos(rng.uniform(-1, 1))
        R = rng.uniform(1600, 2200)
        prims.append(sphere("star", (R * math.sin(p) * math.cos(t),
                                     R * math.sin(p) * math.sin(t),
                                     R * math.cos(p)), rng.uniform(1.8, 4.6)))

    # 12 lights on a ring just clear of the photosphere. A planet sees about
    # half of them, so each carries ~1/6 of the star's output.
    lights = [ambient((5, 6, 10))]
    for i in range(12):
        a = 2 * math.pi * i / 12.0
        lights.append(point(((R_SUN + 1.6) * math.cos(a),
                             (R_SUN + 1.6) * math.sin(a), 0.0),
                            (3150, 2960, 2560)))
    return {"background_color": (2, 3, 6),
            "samples_per_pixel": 320, "max_depth": 8,
            "camera": camera((352, -74, 96), (74, 112, 6), 54),
            "materials": mats, "primitives": prims, "lights": lights}


# =========================================================================
# 5. Forest: heavy geometry for the BVH and the thread pool. Ambient is kept
#    low on purpose -- a strong flat fill is what makes CG foliage look like
#    cardboard, the contrast has to come from the sun.
# =========================================================================
def forest():
    mats = [matte("soil", (68, 56, 42)), matte("moss", (66, 88, 46)),
            matte("moss_dry", (96, 102, 58)), matte("bark", (68, 52, 38)),
            matte("bark_pale", (118, 104, 84)),
            matte("needle_dark", (26, 50, 32)), matte("needle", (42, 72, 40)),
            matte("needle_light", (72, 102, 54)),
            matte("rock", (92, 88, 82)), glass("pond", 1.33),
            matte("pond_bed", (34, 32, 24)), matte("mushroom", (186, 82, 62)),
            matte("fern", (58, 92, 48))]

    prims = [plane("soil"),
             box("moss", (-460, -460, 0.01), (460, 460, 0.12))]
    prims += [box("pond_bed", (-74, 92, -9.0), (36, 182, 0.9)),
              quad("pond", (-74, 92, 1.0), (36, 92, 1.0),
                   (36, 182, 1.0), (-74, 182, 1.0))]

    rng = random.Random(3)
    for gx in range(-9, 10):
        for gy in range(-4, 13):
            x = gx * 44 + rng.uniform(-15, 15)
            y = gy * 44 + rng.uniform(-15, 15)
            if -90 < x < 52 and 78 < y < 196:
                continue
            if abs(x) < 28 and y < 44:
                continue
            if rng.random() < 0.14:
                continue
            h = rng.uniform(30, 86)
            tr = h * rng.uniform(0.020, 0.032)
            lean = [{"rotateY": deg(rng.uniform(-4.0, 4.0))}]
            prims.append(cylinder("bark" if rng.random() < 0.72 else "bark_pale",
                                  (x, y, 0), tr, 0.0, h * 0.46, lean))
            tiers = 4 if h > 64 else (3 if h > 46 else 2)
            for t in range(tiers):
                frac = t / float(tiers)
                z0 = h * (0.26 + 0.52 * frac / max(1.0, 1.0))
                z0 = h * (0.26 + 0.17 * t)
                z1 = z0 + h * rng.uniform(0.30, 0.40)
                rad = h * (0.23 - 0.042 * t) * rng.uniform(0.88, 1.08)
                shade = ["needle_dark", "needle", "needle_light"][t % 3]
                prims.append(cone(shade, (x, y, 0), rad, z0, z1, lean))

    for _ in range(52):
        x, y = rng.uniform(-260, 260), rng.uniform(-80, 320)
        r = rng.uniform(1.2, 6.0)
        prims.append(sphere("rock", (x, y, r * 0.45), r))
    for _ in range(34):
        x, y = rng.uniform(-100, 100), rng.uniform(-60, 130)
        prims.append(sphere("mushroom", (x, y, 1.0), rng.uniform(0.6, 1.4)))
    # Low ferns and dry patches so the floor is not a flat green sheet.
    for _ in range(70):
        x, y = rng.uniform(-220, 220), rng.uniform(-70, 260)
        prims.append(cone("fern", (x, y, 0), rng.uniform(2.0, 5.0), 0.1,
                          rng.uniform(3.0, 7.0)))

    lights = [
        ambient((16, 22, 20)),
        sun((0.34, 0.76, -0.56), (392, 362, 282)),
        sun((0.0, 0.0, -1.0), (34, 44, 40)),
    ]
    return {"background_color": (150, 172, 178),
            "samples_per_pixel": 380, "max_depth": 10,
            "camera": camera((16, -124, 26), (-6, 140, 20), 60),
            "materials": mats, "primitives": prims, "lights": lights}


if __name__ == "__main__":
    write("material_study", material_study())
    write("living_room", living_room())
    write("beach", beach())
    write("solar_system", solar_system())
    write("forest", forest())
