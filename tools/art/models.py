"""Create original tabletop pieces. Run in Blender's background mode, with -- and optional piece names."""
from math import cos, pi, radians, sin
from pathlib import Path
import sys

import bpy
from mathutils import Vector

OUTPUT = Path(__file__).resolve().parents[2] / "assets/models"
OUTPUT.mkdir(exist_ok=True, parents=True)
targets = set(sys.argv[sys.argv.index("--") + 1:]) if "--" in sys.argv else set()
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 32
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 4
scene.cycles.seed = 17
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.render.film_transparent = True
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.world = bpy.data.worlds.new("Studio")
scene.world.color = (.61, .62, .66)
scene.view_settings.exposure = .32
bpy.ops.object.camera_add(location=(0, 0, 16))
scene.camera = bpy.context.object
scene.camera.data.type = "ORTHO"


def lamp(pos, strength, size, color):
    bpy.ops.object.light_add(type="AREA", location=pos)
    light = bpy.context.object
    light.data.energy = strength
    light.data.color = color
    light.data.size = size[0]
    light.data.shape = "RECTANGLE"
    light.data.size_y = size[1]
    light.rotation_euler = (-Vector(pos)).to_track_quat("-Z", "Y").to_euler()


lamp((-4, 5, 5), 560, (4.3, 3), (1, .97, .91))
lamp((4, 1, 4), 210, (2, 5), (.82, .93, 1))
lamp((1, 4, -4), 680, (4, 3), (1, .99, .96))
lamp((-4, -2, 0), 70, (1, 3.5), (.83, .87, 1))


def paint(name, hex_color, metal=0, rough=.32):
    mat = bpy.data.materials.new(name)
    shader = mat.node_tree.nodes.get("Principled BSDF")
    rgb = [(int(hex_color[i:i+2], 16) / 255) ** 2.2 for i in (0, 2, 4)]
    shader.inputs["Base Color"].default_value = (*rgb, 1)
    shader.inputs["Metallic"].default_value = metal
    shader.inputs["Roughness"].default_value = rough
    if name in ("Pips", "One"):
        shader.inputs["Specular IOR Level"].default_value = .05
    if name not in ("Pips", "One"):
        shader.inputs["Coat Weight"].default_value = .26
        shader.inputs["Coat Roughness"].default_value = .18
    return mat


ivory = paint("Porcelain", "f7f9ff")
ink = paint("Pips", "101326", rough=.43)
ruby = paint("One", "dc082e")
gold = paint("Gilt", "ffb002", .58, .22)
lemon = paint("Polished rim", "ffcf24", .54, .22)
umber = paint("Stamp", "a44800", .34, .33)
silver = paint("Silver", "bbd3f3", .62, .27)
bronze = paint("Copper", "f58241", .49, .25)
pink = paint("Raspberry", "ef166a", rough=.34)
grape = paint("Purple", "8236bd")
pear = paint("Green", "88d621")
butter = paint("Yellow", "ffe13a")
cream = paint("Cream", "ffefa3")


def piece():
    for obj in list(scene.objects):
        if obj.type not in ("LIGHT", "CAMERA"):
            bpy.data.objects.remove(obj, do_unlink=True)
    return group()


def group(parent=None, xyz=(0, 0, 0), angles=(0, 0, 0), scale=1):
    obj = bpy.data.objects.new("Pivot", None)
    scene.collection.objects.link(obj)
    obj.parent = parent
    obj.location = xyz
    obj.rotation_euler = [radians(d) for d in angles]
    obj.scale = (scale, scale, scale)
    return obj


def finish(parent, mat, bevel=0):
    obj = bpy.context.object
    obj.parent = parent
    obj.data.materials.append(mat)
    if obj.type == "MESH":
        for face in obj.data.polygons:
            face.use_smooth = True
    if bevel:
        b = obj.modifiers.new("Rounded edges", "BEVEL")
        b.width, b.segments, b.harden_normals = bevel, 7, True
        obj.modifiers.new("Polished faces", "WEIGHTED_NORMAL")
    return obj


def box(parent, mat, xyz, dims, bevel):
    bpy.ops.mesh.primitive_cube_add(location=xyz)
    bpy.context.object.dimensions = dims
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(parent, mat, bevel)


def oval(parent, mat, xyz, dims):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=24, location=xyz)
    obj = finish(parent, mat)
    obj.scale = dims
    return obj


def disc(parent, mat, r, z, depth, bevel):
    bpy.ops.mesh.primitive_cylinder_add(vertices=96, radius=r, depth=depth, location=(0, 0, z))
    return finish(parent, mat, bevel)


def tube(parent, mat, points, radius):
    data = bpy.data.curves.new("Stroke", "CURVE")
    data.dimensions = "3D"
    data.bevel_depth, data.bevel_resolution = radius, 4
    path = data.splines.new("POLY")
    path.points.add(len(points) - 1)
    for point, coords in zip(path.points, points):
        point.co = (*coords, 1)
    obj = bpy.data.objects.new("Stroke", data)
    scene.collection.objects.link(obj)
    obj.parent = parent
    data.materials.append(mat)
    for end in (points[0], points[-1]):
        oval(parent, mat, end, (radius,) * 3)


def render(name, width, resolution=256):
    scene.camera.data.ortho_scale = width
    scene.render.resolution_x = scene.render.resolution_y = resolution
    scene.render.resolution_percentage = 100
    scene.render.filepath = str(OUTPUT / (name + ".png"))
    bpy.ops.render.render(write_still=True)


def dice(root, xyz, rotation, mat, front, scale=1):
    # The six sides are arranged as opposing pairs. Each dot has a domed inlay.
    die = group(root, xyz, rotation, scale)
    box(die, mat, (0, 0, 0), (2, 2, 2), .285)
    patterns = [[], [(0, 0)], [(-1, 1), (1, -1)], [(-1, 1), (0, 0), (1, -1)],
                [(-1, -1), (1, -1), (1, 1), (-1, 1)]]
    patterns += [patterns[4] + [(0, 0)], patterns[4] + [(-1, 0), (1, 0)]]
    faces = [front, 7-front, 2, 5, 3, 4]
    if front in (2, 5):
        faces[2:4] = [6, 1]
    if front in (3, 4):
        faces[4:] = [1, 6]
    for angle, n in zip([(0, 0, 0), (0, 180, 0), (-90, 0, 0), (90, 0, 0),
                         (0, 90, 0), (0, -90, 0)], faces):
        side = group(die, angles=angle)
        for u, v in patterns[n]:
            r = .31 if n == 1 else .178
            rim = lemon if mat == gold else (cream if mat == bronze else silver)
            oval(side, rim, (u*.51, v*.51, .991), (r+.033, r+.033, .027))
            oval(side, ruby if n == 1 else ink, (u*.51, v*.51, 1.009), (r, r, .029))


if not targets or "double" in targets:
    root = piece()
    dice(root, (-1.03, .31, -.34), (29, 27, 14), ivory, 3)
    dice(root, (.98, -.29, .61), (22, -25, -17), ivory, 5)
    render("double", 5.25)

if not targets or "triple" in targets:
    root = piece()
    dice(root, (0, 1, -.86), (23, 27, -7), gold, 6)
    dice(root, (-1.19, -.82, .6), (19, 22, 16), silver, 4)
    dice(root, (1.18, -.78, .9), (20, -32, -11), bronze, 3)
    render("triple", 5.52)

if not targets or "lucky" in targets:
    root = piece()
    dice(root, (0, 0, 0), (25, 29, 13), gold, 6)
    render("lucky", 3.32)

if not targets or "snail" in targets:
    root = piece()
    snail = group(root, angles=(12, -14, 0))
    # A wooden snail toy with a raised spiral on the shell.
    oval(snail, pear, (0, -.76, 0), (1.5, .35, .54))
    oval(snail, cream, (.03, -.925, 0), (1.38, .23, .49))
    oval(snail, pear, (.91, -.44, 0), (.51, .69, .48))
    oval(snail, pear, (1, .05, 0), (.63, .60, .59))
    oval(snail, grape, (-.53, .23, 0), (1.03, 1, .78))
    turns = [i * pi / 30 for i in range(100)]
    points = []
    for t in turns:
        r = .055 + t*.078
        points.append((-.53 + r*cos(t + 1), .23 + r*sin(t + 1), .775*(1-r*r)**.5))
    tube(snail, cream, points, .092)
    for s in (-1, 1):
        tube(snail, pear, [(1 + s*.21, .41, .04), (1 + s*.37, .94, 0)], .072)
        oval(snail, butter, (1+s*.37, .985, 0), (.154,) * 3)
        oval(snail, ink, (1+s*.21, .126, .532), (.065, .131, .052))
        oval(snail, ivory, (1+s*.21-.014, .174, .58), (.023, .032, .013))
        oval(snail, pink, (1+s*.36, -.016, .459), (.084,.044,.033))
    tube(snail, ink, [(1+.155*u/10, -.127+.082*(u/10)**2, .571) for u in range(-10, 11)], .025)
    render("snail", 3.56)

if not targets or "shop" in targets:
    root = piece()
    bag = group(root, angles=(13, -17, -7))
    box(bag, pink, (0, -.32, 0), (2.08, 1.78, .80), .13)
    box(bag, grape, (0, .548, 0), (1.94, .07, .67), .03)
    for z in (-.23, .23):
        tube(bag, butter, [(.515*cos(i*pi/48), .55+.74*sin(i*pi/48), z) for i in range(49)], .089)
    box(bag, pink, (0,.495,0), (2.13,.17,.86), .065)
    for x in (-.52,.52):
        oval(bag, gold, (x,.49,.437), (.089,.089,.037))
    tube(bag, butter, [(-.91,.28,.407),(-.91,-1.03,.407),(.91,-1.03,.407),(.91,.28,.407)],.022)
    pts = [(0, .1), (.14, -.20), (.475, -.242), (.235, -.479), (.29, -.807),
           (0, -.653), (-.29, -.807), (-.235, -.479), (-.475, -.242), (-.14, -.20)]
    data = bpy.data.meshes.new("Star")
    data.from_pydata([(x, y, .405) for x, y in pts], [], [list(reversed(range(10)))])
    star = bpy.data.objects.new("Star", data)
    scene.collection.objects.link(star)
    star.parent = bag
    data.materials.append(ivory)
    relief = star.modifiers.new("Enamel", "SOLIDIFY")
    relief.thickness = .065
    relief.offset = 1
    rounding = star.modifiers.new("Round", "BEVEL")
    rounding.width, rounding.segments = .02, 3
    render("shop", 2.96)

if not targets or "coin" in targets:
    root = piece()
    lamp((-1.8, 1.2, 6), 85, (1.6, 4), (1, .94, .85))
    outline = [(-.54, .49), (-.21, .49), (0, .20), (.21, .49), (.54, .49), (.18, 0),
               (.54, -.49), (.21, -.49), (0, -.20), (-.21, -.49), (-.54, -.49), (-.18, 0)]
    outline.reverse()
    disc(root, gold, 1, 0, .235, .04)
    # Mill the edge and stamp both sides, so a half turn loops seamlessly.
    for i in range(52):
        pivot = group(root, angles=(0, 0, i*360/52))
        box(pivot, lemon, (0, .998, 0), (.045, .017, .144), .008)
    for rotation in (0, 180):
        side = group(root, angles=(0, rotation, 0))
        disc(side, lemon, .926, .12, .07, .034)
        disc(side, umber, .827, .14, .036, .014)
        disc(side, gold, .777, .15, .043, .019)
        for j in range(16):
            a=pi*j/8
            oval(side, cream, (.854*cos(a),.854*sin(a),.166), (.024,.024,.016))
        # A single extruded contour avoids coplanar seams where the arms meet.
        for mat, size, z in ((umber, 1.08, .202), (cream, 1, .25)):
            data = bpy.data.meshes.new("Stamp")
            verts = [(x*size, y*size, d) for d in (.162, z) for x, y in outline]
            faces = [list(reversed(range(12))), list(range(12, 24))]
            for i in range(12):
                j = (i + 1) % 12
                faces.append([i, j, j+12, i+12])
            data.from_pydata(verts, [], faces)
            stamp = bpy.data.objects.new("X", data)
            scene.collection.objects.link(stamp)
            bpy.context.view_layer.objects.active = stamp
            finish(side, mat, .018)
    for i in range(16):
        root.rotation_euler = (0, pi*i/16, 0)
        render("turn%02d" % i, 2.14, 128)
    root.rotation_euler = (radians(12), radians(-23), radians(-12))
    render("coin", 2.15)
