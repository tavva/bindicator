# ABOUTME: Parametric 3D-printable enclosure for the Bindicator (Waveshare ESP32-S3-Matrix + 16mm push button).
# ABOUTME: Builds the body, back cover and two fit-test pieces, and exports them as STL and STEP into out/.
"""
Coordinates are the body's print orientation: X = width, Y = height when in use
(Y=0 is the bottom the device stands on), Z = depth from the front face (Z=0).
The body prints front face down; the back cover prints outer face down.
All sizes in mm.
"""
from pathlib import Path

from build123d import (
    Align, Box, Cylinder, Polygon, Pos, RectangleRounded, Rot, extrude, chamfer,
    Plane, Axis, export_stl, export_step, Compound,
)

OUT = Path(__file__).parent / "out"

# --- Overall shape ---------------------------------------------------------
# Height is set for a right-angle ("up/down angle") USB-C cable whose cable leaves towards the back.
# A straight USB-C plug (30-35mm with strain relief) needs about H = 78.
W, H, D = 44.0, 52.0, 42.0      # outer width, height, depth
CORNER_R = 8.0                  # radius of the rounded corners seen from the front
EDGE_CHAMFER = 1.0              # chamfer on the front and back outline edges
WALL = 2.4
COVER_T = 2.4                   # back cover plate thickness
BODY_D = D - COVER_T

# --- Display board (Waveshare ESP32-S3-Matrix, 25 x 25 mm) -----------------
BOARD = 25.0
BOARD_T = 1.6
BOARD_FIT = 0.2                 # clearance around the board edge
BOARD_TOP_Y = H - WALL - 2.1    # top edge of the board, in use (leaves room for the top clip to flex)
BOARD_CY = BOARD_TOP_Y - BOARD / 2
SKIN = 0.6                      # front skin over the LEDs; light shines through it
GRID_DEPTH = 4.0                # light guide depth (skin to just above the LEDs)
LED_GAP = 1.0                   # board front face sits this far behind the guide
PITCH_X, PITCH_Y = 2.65, 2.75   # LED pitch, estimated from Waveshare's drawing: measure your board
GRID_WALL = 0.6
GUIDE_FIT = 0.1                 # clearance around the light guide insert in its pocket
SEAT_OPEN_X, SEAT_OPEN_Y = 22.0, 22.4   # opening in the seat the board rests on (clears the LEDs)
USB_W = 10.0                    # USB-C receptacle clearance on the board's lower edge

GRID_FRONT = SKIN
GRID_BACK = SKIN + GRID_DEPTH
BOARD_FRONT = GRID_BACK + LED_GAP
BOARD_BACK = BOARD_FRONT + BOARD_T

# --- Board retaining clips -------------------------------------------------
CLIP_T = 1.0
CLIP_HOOK = 0.4                 # how far the hook reaches over the board's back face
CLIP_HOOK_H = 1.0

# --- Push button (16mm push-fit, mounted in the top wall) ------------------
BUTTON_HOLE = 16.2
BUTTON_Z = 22.0                 # depth position of the button centre
BUTTON_PANEL = 1.6              # top wall is thinned to this around the hole for the spring clips
BUTTON_RECESS_D = 24.0
BUTTON_TIP_R = 9.0              # teardrop tip for printing the hole sideways; hidden under the bezel

# --- Back cover snap fit ---------------------------------------------------
LIP_DEPTH = 7.0
LIP_T = 1.6
LIP_FIT = 0.15
SNAP_FROM_BACK = 4.0            # depth of the snap ridge/groove from the body's back opening
GROOVE_DEPTH, GROOVE_H = 0.5, 1.2
RIDGE_OUT, RIDGE_H = 0.45, 1.0

# --- Cable exit ------------------------------------------------------------
CABLE_W = 6.0                   # slot in the back cover, open at the bottom so the cable slides in
CABLE_TOP_Y = 16.0


def rounded_prism(w, h, r, z0, z1, cy=H / 2):
    """Rounded rectangle centred on (0, cy) in XY, extruded from z0 to z1."""
    return Pos(0, cy, z0) * extrude(RectangleRounded(w, h, r), z1 - z0)


def box(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)


def cavity_outline(grow=0.0):
    return W - 2 * WALL + 2 * grow, H - 2 * WALL + 2 * grow, CORNER_R - WALL + grow


def light_guide():
    """Separate insert, printed in black: one cell per LED so each pixel stays crisp behind the skin,
    plus the seat the board rests on. Drops into the pocket behind the skin; the board holds it in."""
    half = BOARD / 2 + BOARD_FIT - GUIDE_FIT
    block = box(-half, half, BOARD_CY - half, BOARD_CY + half, GRID_FRONT, GRID_BACK)
    cell_x, cell_y = PITCH_X - GRID_WALL, PITCH_Y - GRID_WALL
    for i in range(8):
        for j in range(8):
            cx = (i - 3.5) * PITCH_X
            cy = BOARD_CY + (j - 3.5) * PITCH_Y
            block -= box(cx - cell_x / 2, cx + cell_x / 2, cy - cell_y / 2, cy + cell_y / 2,
                         GRID_FRONT - 0.1, GRID_BACK + 0.1)
    seat = box(-half, half, BOARD_CY - half, BOARD_CY + half, GRID_BACK, BOARD_FRONT)
    seat -= box(-SEAT_OPEN_X / 2, SEAT_OPEN_X / 2, BOARD_CY - SEAT_OPEN_Y / 2,
                BOARD_CY + SEAT_OPEN_Y / 2, GRID_BACK - 0.1, BOARD_FRONT + 0.1)
    seat -= box(-USB_W / 2, USB_W / 2, BOARD_CY - half - 1, BOARD_CY - half + 1.5,
                GRID_BACK - 0.1, BOARD_FRONT + 0.1)
    return block + seat


def corner_locators():
    """L-shaped posts at the board corners that keep it square in the pocket."""
    half = BOARD / 2 + BOARD_FIT
    leg, t = 4.0, 1.2
    parts = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            x_in, y_in = sx * half, BOARD_CY + sy * half
            x_out, y_out = sx * (half + t), BOARD_CY + sy * (half + t)
            along_x = box(min(x_in - sx * leg, x_out), max(x_in - sx * leg, x_out),
                          min(y_in, y_out), max(y_in, y_out), WALL, BOARD_BACK)
            along_y = box(min(x_in, x_out), max(x_in, x_out),
                          min(y_in - sy * leg, y_out), max(y_in - sy * leg, y_out), WALL, BOARD_BACK)
            parts += [along_x, along_y]
    out = parts[0]
    for p in parts[1:]:
        out += p
    return out


def clip(x_centre, width, edge_y, direction):
    """Springy finger beside the board edge with a hook over the board's back face.
    direction is +1 for the top edge, -1 for the bottom edge."""
    inner = edge_y + direction * BOARD_FIT
    outer = inner + direction * CLIP_T
    x0, x1 = x_centre - width / 2, x_centre + width / 2
    finger = box(x0, x1, min(inner, outer), max(inner, outer), WALL, BOARD_BACK + 0.1 + CLIP_HOOK_H)
    hook_y0 = inner - direction * CLIP_HOOK
    hook = box(x0, x1, min(hook_y0, outer), max(hook_y0, outer),
               BOARD_BACK + 0.1, BOARD_BACK + 0.1 + CLIP_HOOK_H)
    # Lead-in: slope the hook's back face so the board pushes the finger aside on the way in.
    lead = Pos(0, hook_y0, BOARD_BACK + 0.1 + CLIP_HOOK_H) * Rot(-direction * 45, 0, 0) * \
        Box(width + 1, CLIP_HOOK * 2.2, CLIP_HOOK * 2.2)
    lead = Pos((x0 + x1) / 2, 0, 0) * lead
    return finger + hook - lead


def button_hole():
    """Hole for the push button through the top wall, with a teardrop tip pointing up in print (+Z)."""
    r = BUTTON_HOLE / 2
    pts = [(r * -0.7071, r * 0.7071), (-(2 * r * 0.7071 - BUTTON_TIP_R), BUTTON_TIP_R),
           (2 * r * 0.7071 - BUTTON_TIP_R, BUTTON_TIP_R), (r * 0.7071, r * 0.7071)]
    tip = Polygon(*pts, align=None)
    sketch = Plane.XZ * tip
    tip_solid = extrude(sketch, amount=10, both=True)
    hole = Pos(0, H, BUTTON_Z) * (Rot(90, 0, 0) * Cylinder(r, 20) + tip_solid)
    recess = Pos(0, H - BUTTON_PANEL - 5, BUTTON_Z) * Rot(90, 0, 0) * Cylinder(BUTTON_RECESS_D / 2, 10)
    return hole + recess


def body():
    outer = rounded_prism(W, H, CORNER_R, 0, BODY_D)
    outer = chamfer(outer.edges().group_by(Axis.Z)[0], EDGE_CHAMFER)
    cw, ch, cr = cavity_outline()
    shell = outer - rounded_prism(cw, ch, cr, WALL, BODY_D + 1)

    # Thin the front wall to a skin over the board pocket so the LEDs show through.
    half = BOARD / 2 + BOARD_FIT
    shell -= box(-half, half, BOARD_CY - half, BOARD_CY + half, SKIN, WALL + 0.01)
    shell += corner_locators()
    board_bottom = BOARD_CY - BOARD / 2
    shell += clip(0, 6, BOARD_TOP_Y, +1)
    shell += clip(-8, 4, board_bottom, -1)
    shell += clip(8, 4, board_bottom, -1)

    shell -= button_hole()

    # Groove the back cover's ridge snaps into.
    gw, gh, gr = cavity_outline(GROOVE_DEPTH)
    gz = BODY_D - SNAP_FROM_BACK
    shell -= rounded_prism(gw, gh, gr, gz - GROOVE_H / 2, gz + GROOVE_H / 2)
    return shell


def back_cover():
    """Back plate with a lip that plugs into the body and snaps into its groove (in body coordinates)."""
    plate = rounded_prism(W, H, CORNER_R, BODY_D, D)
    plate = chamfer(plate.edges().group_by(Axis.Z)[-1], EDGE_CHAMFER)
    lw, lh, lr = cavity_outline(-LIP_FIT)
    lip = rounded_prism(lw, lh, lr, BODY_D - LIP_DEPTH, BODY_D + 0.01)
    lip -= rounded_prism(lw - 2 * LIP_T, lh - 2 * LIP_T, lr - LIP_T, BODY_D - LIP_DEPTH - 1, BODY_D + 1)
    lip = chamfer(lip.edges().group_by(Axis.Z)[0], 0.5)

    rz = BODY_D - SNAP_FROM_BACK
    ridge = rounded_prism(lw + 2 * RIDGE_OUT, lh + 2 * RIDGE_OUT, lr + RIDGE_OUT, rz - RIDGE_H / 2, rz + RIDGE_H / 2)
    ridge -= rounded_prism(lw - 1.2, lh - 1.2, lr - 0.6, rz - 1, rz + 1)
    ridge = chamfer(ridge.edges(), 0.3)

    cover = plate + lip + ridge
    slot_r = CABLE_W / 2
    slot = box(-slot_r, slot_r, -1, CABLE_TOP_Y - slot_r, BODY_D - LIP_DEPTH - 1, D + 1)
    slot += Pos(0, CABLE_TOP_Y - slot_r, D) * Cylinder(slot_r, 2 * (LIP_DEPTH + COVER_T + 1))
    cover -= slot
    return cover


def main():
    OUT.mkdir(exist_ok=True)
    b = body()
    c = back_cover()
    g = light_guide()
    # The cover prints outer face down: flip it so its back face sits on Z=0.
    c_print = Pos(0, 0, D) * Rot(180, 0, 0) * Pos(0, -H, 0) * c

    pocket = BOARD / 2 + 4
    display_test = b & box(-pocket, pocket, BOARD_CY - pocket, BOARD_CY + pocket, -1, BOARD_BACK + 2)
    # The guide prints front side down, cells vertical.
    g_print = Pos(0, -BOARD_CY, -GRID_FRONT) * g
    button_test = b & box(-13, 13, H - 6, H + 1, BUTTON_Z - 13, BUTTON_Z + 13)

    parts = {
        "body": b,
        "back_cover": c_print,
        "light_guide": g_print,
        "fit_test_display": display_test,
        "fit_test_button": button_test,
    }
    for name, part in parts.items():
        export_stl(part, OUT / f"{name}.stl", tolerance=0.01, angular_tolerance=0.1)
        export_step(part, OUT / f"{name}.step")
        bb = part.bounding_box()
        print(f"{name}: {bb.size.X:.1f} x {bb.size.Y:.1f} x {bb.size.Z:.1f} mm, valid={part.is_valid}")
    export_stl(c, OUT / "back_cover_assembled.stl", tolerance=0.01, angular_tolerance=0.1)
    export_stl(g, OUT / "light_guide_assembled.stl", tolerance=0.01, angular_tolerance=0.1)
    export_step(Compound([b, c, g]), OUT / "assembly.step")


if __name__ == "__main__":
    main()
