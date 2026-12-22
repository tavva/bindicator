# ABOUTME: Blender script that renders preview images of the wall-mounted enclosure from the exported STLs.
# ABOUTME: Run: /Applications/Blender.app/Contents/MacOS/Blender -b -P render.py  (writes PNGs into out/renders/).
import math
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
RENDERS = OUT / "renders"
MM = 0.001

# Must match enclosure.py
W, H, D = 76.0, 42.0, 36.0
BOARD_CX, BOARD_CY = 17.0, H / 2
BOARD_FRONT = 0.6 + 4.0 + 1.0
BOARD_BACK = BOARD_FRONT + 1.6
PITCH_X, PITCH_Y = 2.65, 2.75
BUTTON_CX, BUTTON_CY = -18.0, H / 2
BUTTON_PANEL = 1.6


def to_blender(x, y, z):
    """Proper right-handed rotation (det=+1) from body STL coords (front Z=0, +Y up, +X left when viewed from front)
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
    bpy.ops.wm.stl_import(filepath=str(OUT / f"{name}.stl"))
    ob = bpy.context.selected_objects[0]
    ob.name = name
    # Pure rigid rotation (no negative scale): RotX(+90) then RotZ(180) maps (x, y, z) -> (-x, z, y).
    ob.scale = (MM, MM, MM)
    ob.rotation_euler = (math.radians(90), 0, math.radians(180))
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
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
    # Front bezel & plunger cap protruding forward (-Z) from the front face (Z=0)
    cyl_z("bezel", mats["black"], 9.5, BUTTON_CX, BUTTON_CY, -1.2, 0.0)
    cyl_z("cap", mats["black_matte"], 7.0, BUTTON_CX, BUTTON_CY, -4.0, -1.2)
    if include_body:
        # Stand-in for a Ø20 x 25 mm switch body + 4 mm solder lugs behind the 1.6 mm panel
        cyl_z("switch_body", mats["grey"], 10.0, BUTTON_CX, BUTTON_CY, BUTTON_PANEL, BUTTON_PANEL + 25.0)
        block("lug_1", mats["metal"], BUTTON_CX - 3.5, BUTTON_CX - 2.5, BUTTON_CY - 2.0, BUTTON_CY + 2.0,
              BUTTON_PANEL + 25.0, BUTTON_PANEL + 29.5)
        block("lug_2", mats["metal"], BUTTON_CX + 2.5, BUTTON_CX + 3.5, BUTTON_CY - 2.0, BUTTON_CY + 2.0,
              BUTTON_PANEL + 25.0, BUTTON_PANEL + 29.5)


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
        "black": material("black", (0.02, 0.02, 0.02), rough=0.3),
        "black_matte": material("black_matte", (0.03, 0.03, 0.03), rough=0.6),
        "grey": material("grey", (0.5, 0.5, 0.52), rough=0.35),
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
    import_stl("body", m["shell"])
    import_stl("light_guide_assembled", m["guide"])
    import_stl("wall_plate_assembled", m["plate"])
    button(m, include_body=False)
    board_and_cable(m, include_pcb=True)
    pixels(m)
    lights(scene, with_wall=True)
    camera(scene, (-0.11, -0.26, 0.08), (0, 0.015, 0.016), lens=85)
    render(scene, "hero")


def shot_back():
    scene = reset()
    m = mats()
    import_stl("body", m["shell"])
    import_stl("wall_plate_assembled", m["plate"])
    button(m, include_body=False)
    lights(scene, with_wall=False)
    camera(scene, (0.16, 0.26, 0.11), (0, 0.025, 0.021), lens=70)
    render(scene, "back")


def shot_section():
    scene = reset()
    m = mats()
    body = import_stl("body", m["shell"])
    plate = import_stl("wall_plate_assembled", m["plate"])
    guide = import_stl("light_guide_assembled", m["guide"])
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
    import_stl("body", m["shell"])
    import_stl("light_guide_assembled", m["guide"], offset=(0, 0, 42))
    import_stl("pcb_clip_assembled", m["clip"], offset=(0, 0, 56))
    import_stl("wall_plate_assembled", m["plate"], offset=(0, 0, 52))
    button(m, include_body=False)
    lights(scene, with_wall=False)
    camera(scene, (-0.28, 0.30, 0.18), (0, 0.048, 0.021), lens=58)
    render(scene, "exploded")


def shot_inside():
    scene = reset()
    m = mats()
    import_stl("body", m["shell"])
    import_stl("pcb_clip_assembled", m["clip"])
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
