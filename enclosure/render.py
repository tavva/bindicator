# ABOUTME: Blender script that renders preview images of the enclosure from the exported STLs.
# ABOUTME: Run: Blender -b -P render.py  (writes PNGs into out/renders/).
import math
from pathlib import Path

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
RENDERS = OUT / "renders"
MM = 0.001

# Must match enclosure.py
W, H, D = 44.0, 52.0, 42.0
COVER_T = 2.4
BODY_D = D - COVER_T
BOARD_TOP_Y = H - 2.4 - 2.1
BOARD_CY = BOARD_TOP_Y - 12.5
BOARD_FRONT = 0.6 + 4.0 + 1.0
PITCH_X, PITCH_Y = 2.65, 2.75
BUTTON_Z = 22.0


def to_blender(x, y, z):
    """Enclosure coordinates (Y up, Z back from the front face) to Blender (Z up, front facing -Y)."""
    return Vector((x * MM, z * MM, y * MM))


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


def material(name, colour, rough=0.45, emission=None, strength=0.0, alpha=1.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*colour, 1)
    p.inputs["Roughness"].default_value = rough
    if emission:
        p.inputs["Emission Color"].default_value = (*emission, 1)
        p.inputs["Emission Strength"].default_value = strength
    if alpha < 1:
        p.inputs["Alpha"].default_value = alpha
    return m


def import_stl(name, mat, offset=(0, 0, 0)):
    bpy.ops.wm.stl_import(filepath=str(OUT / f"{name}.stl"))
    ob = bpy.context.selected_objects[0]
    ob.name = name
    # Scaling Z by -1 then rotating 90 degrees about X maps STL (x, y, z) to Blender (x, z, y).
    ob.scale = (MM, MM, -MM)
    ob.rotation_euler = (math.radians(90), 0, 0)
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
    ob.scale = ((x1 - x0) * MM / 2, (z1 - z0) * MM / 2, (y1 - y0) * MM / 2)
    ob.data.materials.append(mat)
    return ob


def cylinder(name, mat, r, x, y0, y1, z, vertices=96):
    bpy.ops.mesh.primitive_cylinder_add(radius=r * MM, depth=(y1 - y0) * MM, vertices=vertices,
                                        location=to_blender(x, (y0 + y1) / 2, z))
    ob = bpy.context.active_object
    ob.name = name
    ob.data.materials.append(mat)
    bpy.ops.object.shade_smooth()
    return ob


def button(mats):
    cylinder("bezel", mats["black"], 9.8, 0, H, H + 1.2, BUTTON_Z)
    cylinder("cap", mats["black_matte"], 7.2, 0, H + 1.2, H + 4.0, BUTTON_Z)


def switch_body(mats):
    # Rough stand-in for the switch body behind the panel, to check clearance.
    cylinder("switch_body", mats["grey"], 10.0, 0, H - 2.4 - 25, H - 2.4, BUTTON_Z)


def board(mats):
    block("board", mats["pcb"], -12.5, 12.5, BOARD_CY - 12.5, BOARD_CY + 12.5, BOARD_FRONT, BOARD_FRONT + 1.6)
    block("usb_receptacle", mats["grey"], -4.5, 4.5, BOARD_CY - 13.5, BOARD_CY - 6, BOARD_FRONT + 1.6, BOARD_FRONT + 4.8)
    # Right-angle USB-C plug head (plugged in from below, cable leaving towards the back) and its cable.
    head_bottom = BOARD_CY - 13.5 - 13
    block("usb_plug", mats["cable"], -6.2, 6.2, head_bottom, BOARD_CY - 13.5, BOARD_FRONT + 1.6 - 1.9, BOARD_FRONT + 1.6 + 9)
    cable_y = head_bottom + 4
    bpy.ops.mesh.primitive_cylinder_add(radius=1.8 * MM, depth=60 * MM, vertices=32,
                                        location=to_blender(0, cable_y, BOARD_FRONT + 1.6 + 9 + 30),
                                        rotation=(math.radians(90), 0, 0))
    bpy.context.active_object.data.materials.append(mats["cable"])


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
    """Emissive squares on the front face showing how a lit icon reads through the skin."""
    for j, row in enumerate(BIN_PATTERN):
        for i, ch in enumerate(row):
            if ch != "#":
                continue
            x = (i - 3.5) * PITCH_X
            y = BOARD_CY + (3.5 - j) * PITCH_Y
            bpy.ops.mesh.primitive_plane_add(size=1, location=to_blender(x, y, -0.02))
            ob = bpy.context.active_object
            ob.rotation_euler = (math.radians(90), 0, 0)
            ob.scale = ((PITCH_X - 0.6) * MM, (PITCH_Y - 0.6) * MM, 1)
            ob.data.materials.append(mats["led"])


def section(ob):
    """Cut away the +X half of an object to show the inside."""
    bpy.ops.mesh.primitive_cube_add(size=0.2, location=(0.1, 0, 0))
    cutter = bpy.context.active_object
    mod = ob.modifiers.new("cut", "BOOLEAN")
    mod.operation = "DIFFERENCE"
    mod.solver = "EXACT"
    mod.object = cutter
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(cutter)


def lights(scene):
    def area(name, loc, energy, size):
        data = bpy.data.lights.new(name, "AREA")
        data.energy = energy
        data.size = size
        ob = bpy.data.objects.new(name, data)
        scene.collection.objects.link(ob)
        ob.location = loc
        direction = Vector((0, 0, 0.03)) - Vector(loc)
        ob.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    area("key", (-0.25, -0.3, 0.35), 5, 0.3)
    area("fill", (0.35, -0.2, 0.1), 1.5, 0.4)
    area("rim", (0.1, 0.35, 0.3), 3, 0.3)
    bpy.ops.mesh.primitive_plane_add(size=3, location=(0, 0, 0))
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
        "shell": material("shell", (0.92, 0.91, 0.88), rough=0.55),
        "cover": material("cover", (0.92, 0.91, 0.88), rough=0.55),
        "black": material("black", (0.02, 0.02, 0.02), rough=0.3),
        "black_matte": material("black_matte", (0.03, 0.03, 0.03), rough=0.6),
        "grey": material("grey", (0.5, 0.5, 0.52), rough=0.3),
        "pcb": material("pcb", (0.02, 0.02, 0.03), rough=0.4),
        "cable": material("cable", (0.15, 0.15, 0.16), rough=0.5),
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
    import_stl("back_cover_assembled", m["cover"])
    button(m)
    pixels(m)
    lights(scene)
    camera(scene, (-0.17, -0.27, 0.13), (0, 0, 0.027), lens=90)
    render(scene, "hero")


def shot_back():
    scene = reset()
    m = mats()
    import_stl("body", m["shell"])
    import_stl("back_cover_assembled", m["cover"])
    button(m)
    lights(scene)
    camera(scene, (0.2, 0.25, 0.12), (0, 0.02, 0.025))
    render(scene, "back")


def shot_section():
    scene = reset()
    m = mats()
    body = import_stl("body", m["shell"])
    cover = import_stl("back_cover_assembled", m["cover"])
    guide = import_stl("light_guide_assembled", m["guide"])
    for ob in (body, cover, guide):
        section(ob)
    button(m)
    switch_body(m)
    board(m)
    lights(scene)
    camera(scene, (0.3, 0.0, 0.03), (0, 0.025, 0.026), lens=75)
    render(scene, "section")


def shot_exploded():
    scene = reset()
    m = mats()
    import_stl("body", m["shell"])
    import_stl("light_guide_assembled", m["guide"], offset=(0, 0, 45))
    import_stl("back_cover_assembled", m["cover"], offset=(0, 0, 60))
    lights(scene)
    camera(scene, (-0.3, 0.32, 0.17), (0, 0.055, 0.022), lens=55)
    render(scene, "exploded")


def shot_inside():
    scene = reset()
    m = mats()
    import_stl("body", m["shell"])
    lights(scene)
    camera(scene, (0.05, 0.22, 0.09), (0, 0, 0.028), lens=70)
    render(scene, "inside")


for shot in (shot_hero, shot_back, shot_section, shot_exploded, shot_inside):
    shot()
