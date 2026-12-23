# ABOUTME: Blender script that renders preview images of the wall-mounted enclosure from the exported STLs.
# ABOUTME: Run by `make enclosure`, after update_from_nurb.py; writes PNGs into out/renders/.
import json
import math
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
ASSEMBLED = OUT / "assembled"
RENDERS = OUT / "renders"
MM = 0.001

# Sizes written by update_from_nurb.py, in case coordinates: front face Z=0, wall at Z=D, +X left seen from the front
SIZES = json.loads((ASSEMBLED / "sizes.json").read_text())
W, H, D, WALL = (SIZES[name] for name in ("W", "H", "D", "WALL"))
BOARD_CX, BOARD_CY = SIZES["BOARD_CX"], SIZES["BOARD_CY"]
BOARD_FRONT, BOARD_BACK = SIZES["BOARD_FRONT"], SIZES["BOARD_BACK"]
PITCH_X, PITCH_Y = SIZES["PITCH_X"], SIZES["PITCH_Y"]
BUTTON_CX, BUTTON_CY = SIZES["BUTTON_CX"], H / 2


def to_blender(x, y, z):
    """Proper right-handed rotation (det=+1) from case coords (front Z=0, +Y up, +X left when viewed from front)
    to Blender world coords (+Z up, front facing -Y, wall at +Y=D, left=-X_blender, right=+X_blender)."""
    return Vector((-x * MM, z * MM, y * MM))


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1400, 1050
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.93, 0.93, 0.92, 1)
    bg.inputs["Strength"].default_value = 0.25
    return scene


def material(name, colour, rough=0.45, emission=None, strength=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*colour, 1)
    p.inputs["Roughness"].default_value = rough
    if emission:
        p.inputs["Emission Color"].default_value = (*emission, 1)
        p.inputs["Emission Strength"].default_value = strength
    return m


def import_stl(name, mat, offset=(0, 0, 0)):
    bpy.ops.wm.stl_import(filepath=str(ASSEMBLED / f"{name}.stl"))
    ob = bpy.context.selected_objects[0]
    ob.name = name
    # The assembled parts already stand upright facing -Y, as to_blender() places everything else.
    ob.scale = (MM, MM, MM)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    ob.location = to_blender(*offset)
    ob.data.materials.append(mat)
    bpy.ops.object.shade_auto_smooth(angle=math.radians(35))
    return ob


def block(name, mat, x0, x1, y0, y1, z0, z1):
    c = to_blender((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
    bpy.ops.mesh.primitive_cube_add(location=c)
    ob = bpy.context.active_object
    ob.name = name
    ob.scale = (abs(x1 - x0) * MM / 2, abs(z1 - z0) * MM / 2, abs(y1 - y0) * MM / 2)
    ob.data.materials.append(mat)
    return ob


def cyl_z(name, mat, r, x, y, z0, z1, vertices=96):
    """Cylinder aligned with enclosure Z (Blender Y) from z0 to z1."""
    bpy.ops.mesh.primitive_cylinder_add(
        radius=r * MM, depth=abs(z1 - z0) * MM, vertices=vertices,
        location=to_blender(x, y, (z0 + z1) / 2),
        rotation=(math.radians(90), 0, 0),
    )
    ob = bpy.context.active_object
    ob.name = name
    ob.data.materials.append(mat)
    bpy.ops.object.shade_smooth()
    return ob


def button(mats, include_body=False):
    # Black 16 mm push-fit switch (Switch Electronics SKU 482790): Ø19 mm bezel + Ø13 mm cap ahead of Z=0
    cyl_z("button_bezel", mats["black"], 9.5, BUTTON_CX, BUTTON_CY, -2.0, 0.0)
    cyl_z("button_cap", mats["black_matte"], 6.5, BUTTON_CX, BUTTON_CY, -6.5, -2.0)
    if include_body:
        # Ø15 mm cylindrical body (15.5 mm) and solder lugs extending to 20 mm behind the front face
        cyl_z("button_body", mats["grey"], 7.5, BUTTON_CX, BUTTON_CY, 0.0, 15.5)
        for x in (BUTTON_CX - 3.5, BUTTON_CX + 3.5):
            block("button_lug", mats["metal"], x - 0.4, x + 0.4, BUTTON_CY - 2.0, BUTTON_CY + 2.0, 15.5, 20.0)


def board_and_cable(mats, include_pcb=True):
    if include_pcb:
        block("board", mats["pcb"], BOARD_CX - 12.5, BOARD_CX + 12.5,
              BOARD_CY - 12.5, BOARD_CY + 12.5, BOARD_FRONT, BOARD_BACK)
        block("usb_receptacle", mats["metal"], BOARD_CX - 4.5, BOARD_CX + 4.5,
              BOARD_CY - 13.3, BOARD_CY - 6.0, BOARD_BACK, BOARD_BACK + 3.2)
    # Straight USB-C plug entering from below + cable dropping down along the wall
    plug_top = BOARD_CY - 13.3
    plug_bot = plug_top - 16.0
    block("usb_plug", mats["cable"], BOARD_CX - 6.0, BOARD_CX + 6.0,
          plug_bot, plug_top, BOARD_BACK - 1.5, BOARD_BACK + 5.0)
    # Strain relief + cable dropping straight down
    bpy.ops.mesh.primitive_cylinder_add(
        radius=1.9 * MM, depth=70 * MM, vertices=32,
        location=to_blender(BOARD_CX, plug_bot - 35.0, BOARD_BACK + 1.75),
    )
    ob = bpy.context.active_object
    ob.name = "usb_cable"
    ob.data.materials.append(mats["cable"])
    bpy.ops.object.shade_smooth()


BIN_PATTERN = [
    "..####..",
    ".######.",
    "........",
    ".######.",
    ".#.##.#.",
    ".#.##.#.",
    ".#.##.#.",
    "..####..",
]


def pixels(mats):
    """Emissive LED squares sitting inside the black light guide cells behind the open front window."""
    for j, row in enumerate(BIN_PATTERN):
        for i, ch in enumerate(row):
            if ch != "#":
                continue
            # Viewed from front: left-to-right is +X to -X
            x = BOARD_CX + (3.5 - i) * PITCH_X
            y = BOARD_CY + (3.5 - j) * PITCH_Y
            bpy.ops.mesh.primitive_plane_add(size=1, location=to_blender(x, y, BOARD_FRONT - 0.5))
            ob = bpy.context.active_object
            ob.rotation_euler = (math.radians(90), 0, 0)
            ob.scale = ((PITCH_X - 0.8) * MM, (PITCH_Y - 0.8) * MM, 1)
            ob.data.materials.append(mats["led"])


def cut_top_half(ob):
    """Cut away the upper half (Y > H/2, i.e., Blender Z > H/2) to reveal a horizontal cross-section."""
    bpy.ops.mesh.primitive_cube_add(size=0.3, location=(0, 0, H * MM / 2 + 0.15))
    cutter = bpy.context.active_object
    mod = ob.modifiers.new("cut", "BOOLEAN")
    mod.operation = "DIFFERENCE"
    mod.solver = "EXACT"
    mod.object = cutter
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(cutter)


def lights(scene, with_wall=False):
    def area(name, loc, energy, size, target=(0, 0.018, 0.021)):
        data = bpy.data.lights.new(name, "AREA")
        data.energy = energy
        data.size = size
        ob = bpy.data.objects.new(name, data)
        scene.collection.objects.link(ob)
        ob.location = loc
        direction = Vector(target) - Vector(loc)
        ob.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()

    area("key", (-0.25, -0.35, 0.30), 6, 0.35)
    area("fill", (0.35, -0.20, 0.10), 2.0, 0.4)
    area("rim", (0.10, 0.35, 0.30), 3.0, 0.3)

    if with_wall:
        # Matte mustard yellow painted wall behind the enclosure at Y = D * MM (linear RGB)
        bpy.ops.mesh.primitive_plane_add(size=2.0, location=(0, D * MM + 0.0002, 0.02),
                                         rotation=(math.radians(90), 0, 0))
        wall = bpy.context.active_object
        wall.name = "wall"
        wall.data.materials.append(material("wall", (0.58, 0.32, 0.025), rough=0.82))
    else:
        bpy.ops.mesh.primitive_plane_add(size=3, location=(0, 0, -0.001))
        floor = bpy.context.active_object
        floor.data.materials.append(material("floor", (0.9, 0.9, 0.88), rough=0.8))


def camera(scene, loc, target, lens=70):
    data = bpy.data.cameras.new("cam")
    data.lens = lens
    ob = bpy.data.objects.new("cam", data)
    scene.collection.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    scene.camera = ob


def mats():
    return {
        "shell": material("shell", (0.92, 0.91, 0.88), rough=0.52),
        "plate": material("plate", (0.86, 0.85, 0.82), rough=0.55),
        "clip": material("clip", (0.20, 0.48, 0.72), rough=0.45),
        "black": material("black", (0.03, 0.03, 0.03), rough=0.35),
        "black_matte": material("black_matte", (0.04, 0.04, 0.04), rough=0.58),
        "grey": material("grey", (0.26, 0.26, 0.28), rough=0.45),
        "metal": material("metal", (0.72, 0.72, 0.74), rough=0.25),
        "pcb": material("pcb", (0.02, 0.03, 0.05), rough=0.4),
        "cable": material("cable", (0.14, 0.14, 0.15), rough=0.5),
        "guide": material("guide", (0.02, 0.02, 0.02), rough=0.7),
        "led": material("led", (0.1, 0.6, 0.2), emission=(0.05, 1.0, 0.2), strength=8),
    }


def render(scene, name):
    RENDERS.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(RENDERS / f"{name}.png")
    bpy.ops.render.render(write_still=True)


def shot_hero():
    scene = reset()
    m = mats()
    import_stl("bindicator_case", m["shell"])
    import_stl("light_guide", m["guide"])
    import_stl("wall_plate", m["plate"])
    button(m, include_body=False)
    board_and_cable(m, include_pcb=True)
    pixels(m)
    lights(scene, with_wall=True)
    camera(scene, (-0.11, -0.26, 0.08), (0, 0.015, 0.016), lens=85)
    render(scene, "hero")


def shot_back():
    scene = reset()
    m = mats()
    import_stl("bindicator_case", m["shell"])
    import_stl("wall_plate", m["plate"])
    button(m, include_body=False)
    lights(scene, with_wall=False)
    camera(scene, (0.16, 0.26, 0.11), (0, 0.025, 0.021), lens=70)
    render(scene, "back")


def shot_section():
    scene = reset()
    m = mats()
    body = import_stl("bindicator_case", m["shell"])
    plate = import_stl("wall_plate", m["plate"])
    guide = import_stl("light_guide", m["guide"])
    for ob in (body, plate, guide):
        cut_top_half(ob)
    button(m, include_body=True)
    board_and_cable(m, include_pcb=True)
    lights(scene, with_wall=False)
    camera(scene, (0.0, -0.02, 0.26), (0, 0.018, 0.010), lens=75)
    render(scene, "section")


def shot_exploded():
    scene = reset()
    m = mats()
    import_stl("bindicator_case", m["shell"])
    import_stl("light_guide", m["guide"], offset=(0, 0, 42))
    import_stl("board_clip", m["clip"], offset=(0, 0, 56))
    import_stl("wall_plate", m["plate"], offset=(0, 0, 52))
    button(m, include_body=False)
    lights(scene, with_wall=False)
    camera(scene, (-0.28, 0.30, 0.18), (0, 0.048, 0.021), lens=58)
    render(scene, "exploded")


def shot_inside():
    scene = reset()
    m = mats()
    import_stl("bindicator_case", m["shell"])
    import_stl("board_clip", m["clip"])
    lights(scene, with_wall=False)
    camera(scene, (0.04, 0.25, 0.09), (0, 0.010, 0.022), lens=70)
    render(scene, "inside")


import sys

SHOTS = {
    "hero": shot_hero,
    "back": shot_back,
    "section": shot_section,
    "exploded": shot_exploded,
    "inside": shot_inside,
}

requested = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(SHOTS)
for name in requested:
    SHOTS[name]()
