# ABOUTME: Parametric 3D-printable wall-mounted enclosure for the Bindicator (Waveshare ESP32-S3-Matrix + 16mm push button).
# ABOUTME: Builds the body, slide-on wall plate, light guide, PCB spring clip, and two fit tests; exports STL and STEP into out/.
"""
Landscape wall-mounted enclosure: 8x8 LED matrix on the left, 16 mm push button on the right,
straight USB-C cable plugging cleanly into the bottom edge under the display, and a recessed
slide-on wall plate that accepts either 3M Command strips or two countersunk screws.

Coordinates are the body's print orientation (right-handed):
  X = width; when viewed from the front with +Y up, +X is LEFT (display) and -X is RIGHT (button)
  Y = height in use (Y=0 is the bottom edge where the USB-C cable enters)
  Z = depth from the front face (Z=0 is the front face on the build plate; Z=D is the wall face)

All parts print with zero supports and no screws required for enclosure assembly.
All sizes in mm.
"""
from pathlib import Path

from build123d import (
    Axis, Box, Compound, Cone, Cylinder, Plane, Polygon, Pos, RectangleRounded, Rot,
    chamfer, export_step, export_stl, extrude,
)

OUT = Path(__file__).parent / "out"

# --- Overall shape (landscape wall plate) ----------------------------------
W, H, D = 76.0, 42.0, 36.0      # outer width, height, depth (wall to front face)
CORNER_R = 6.0                  # front corner radius (leaves 30 mm straight vertical walls for mount tabs)
EDGE_CHAMFER = 1.0              # 45-degree chamfer on the front face outline
WALL = 2.4                      # outer shell wall thickness

# --- Display board (Waveshare ESP32-S3-Matrix, 25 x 25 mm) -----------------
# Viewed from the front: +X is left, -X is right.
BOARD = 25.0
BOARD_T = 1.6
BOARD_FIT = 0.25                # clearance around the PCB edge (absorbs PCB & FDM tolerance)
BOARD_CX = 17.0                 # display centre (left side when viewed from front)
BOARD_CY = H / 2                # vertically centred on the front face
BEZEL_T = 1.0                   # front bezel rim thickness (retains the light guide from behind)
WINDOW_X, WINDOW_Y = 21.6, 22.4 # open front window over the 8x8 LED grid (clears all 64 cells)
WINDOW_R = 1.0                  # subtle corner radius on the display window opening
GRID_DEPTH = 3.6                # black light guide cell depth (keeps BOARD_FRONT = 5.6 mm)
LED_GAP = 1.0                   # board front face sits this far behind the grid cells
PITCH_X, PITCH_Y = 2.65, 2.75   # LED pitch estimated from Waveshare's drawing: measure your board
LED_OFFSET_X, LED_OFFSET_Y = 0.0, 0.0  # offset of LED grid centre from PCB centre if non-zero
GRID_WALL = 0.6                 # 0.6 mm works with PrusaSlicer Arachne; bump to 0.8 mm for 2 perimeters
GUIDE_FIT = 0.15                # clearance per side around the light guide in its pocket
SEAT_OPEN_X, SEAT_OPEN_Y = 22.0, 22.4   # opening in the guide seat (clears LEDs)
USB_SEAT_W = 10.0               # clearance notch in the guide seat for USB-C shield legs

GRID_FRONT = BEZEL_T
GRID_BACK = BEZEL_T + GRID_DEPTH
BOARD_FRONT = GRID_BACK + LED_GAP
BOARD_BACK = BOARD_FRONT + BOARD_T

# --- Bottom USB-C plug cutout (straight cable drops down along the wall) ---
USB_SLOT_W = 14.5               # fits standard straight USB-C plug overmoulds (11-13.5 mm wide)
USB_SLOT_Z0 = 5.0               # starts ahead of the PCB front so plug body clears easily; open to Z=D

# --- PCB retention (bottom corner pockets + flat-printed top spring clip) --
LOC_T = 1.4                     # corner locator wall thickness
LOC_LEG = 3.0                   # corner locator arm length (leaves 19.5 mm clear for USB-C at bottom)
BOT_LIP_OVER = 0.7              # rigid bottom corner overhang (captures tilted-in PCB, zero flex)
BOT_LIP_GAP = 0.35              # Z clearance behind PCB in bottom corner pockets
CLIP_Y0 = BOARD_CY + BOARD / 2 - 2.0    # Y band along the top rim of the PCB (31.5..33.6, clears top locators)
CLIP_W = 2.1                            # clip width in Y (extrusion thickness when printed flat)
CLIP_POST_Z = BOARD_BACK + 4.0          # top of the two side catch posts
CLIP_BARB_Z = BOARD_BACK + 2.4          # underside of the catch barbs where the flat clip latches
CLIP_BARB_OUT = 0.9                     # outward barb protrusion (45-deg ramp underneath)

# --- Push button (16 mm push-fit, front face right side) -------------------
BUTTON_CX = -18.0               # button centre (right side when viewed from front)
BUTTON_CY = H / 2               # vertically aligned with the display
BUTTON_HOLE = 16.2              # printed flat on the bed: perfect circle, no teardrop needed
BUTTON_PANEL = 1.6              # front wall thinned to 1.6 mm around the hole for spring clips
BUTTON_RECESS_D = 24.0          # inner recess diameter (steps outward in +Z -> zero overhang)

# --- Recessed slide-on wall plate (Command strips or 2x countersunk screws)
WP_T = 3.0                      # wall plate thickness (leaves 31.4 mm behind the 1.6 mm button panel)
WP_Z0 = D - WP_T                # inner face of wall plate (Z=33.0..36.0)
WP_CLEAR_Z = 0.35               # Z sliding clearance in body side slots
WP_RIB_Z1 = WP_Z0 - WP_CLEAR_Z  # back face of body retaining ribs (32.65)
WP_RIB_Z0 = WP_RIB_Z1 - 2.6     # front face of body retaining ribs (30.05)
WP_TAB_DEPTH = 3.0              # tab engagement depth in X per side
WP_FIT_X = 0.25                 # lateral sliding clearance per side
WP_W_INNER = W - 2 * WALL - 2 * WP_TAB_DEPTH - 2 * WP_FIT_X   # main plate width between ribs
WP_Y0, WP_Y1 = 12.5, 31.5       # 19 mm tall: fits a 16 mm 3M Medium Command strip horizontally
SLIDE_TRAVEL = 6.5              # body lifts 6.5 mm to mount/remove
TAB_H = 5.5                     # height of each bayonet tab
TAB_LOW_Y0 = 13.0               # seated Y range of lower tab: 13.0..18.5 (insert: 6.5..12.0)
TAB_HIGH_Y0 = 26.0              # seated Y range of upper tab: 26.0..31.5 (insert: 19.5..25.0)
SCREW_DX = 18.0                 # horizontal half-spacing of screw holes (36 mm centre-to-centre)
SCREW_HOLE_D = 3.8              # clears M3.5 / #6 wall screws
SCREW_CSK_D = 7.4               # 90-degree countersink diameter (flush inside 3.0 mm plate)

# --- Top-rear passive convection vents (hidden against the wall) -----------
VENT_Z0 = 30.0                  # open U-notches from Z=30 to Z=D along top wall above the PCB
VENT_W = 4.5
VENT_XS = (BOARD_CX - 7.0, BOARD_CX, BOARD_CX + 7.0)


def rounded_prism(w, h, r, z0, z1, cx=0.0, cy=H / 2):
    """Rounded rectangle centred on (cx, cy) in XY, extruded from z0 to z1."""
    return Pos(cx, cy, z0) * extrude(RectangleRounded(w, h, r), z1 - z0)


def box(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(x1 - x0, y1 - y0, z1 - z0)


def cavity_outline(grow=0.0):
    return W - 2 * WALL + 2 * grow, H - 2 * WALL + 2 * grow, CORNER_R - WALL + grow


def light_guide():
    """Black 8x8 pixel grid + PCB seat. Drops into the front pocket behind the 0.6 mm white skin."""
    half = BOARD / 2 + BOARD_FIT - GUIDE_FIT
    block = box(BOARD_CX - half, BOARD_CX + half, BOARD_CY - half, BOARD_CY + half, GRID_FRONT, GRID_BACK)
    # Small chamfer on the front perimeter edge defeats first-layer elephant's foot so it drops right in.
    block = chamfer(block.edges().group_by(Axis.Z)[0], 0.3)

    cell_x, cell_y = PITCH_X - GRID_WALL, PITCH_Y - GRID_WALL
    for i in range(8):
        for j in range(8):
            cx = BOARD_CX + LED_OFFSET_X + (i - 3.5) * PITCH_X
            cy = BOARD_CY + LED_OFFSET_Y + (j - 3.5) * PITCH_Y
            block -= box(cx - cell_x / 2, cx + cell_x / 2, cy - cell_y / 2, cy + cell_y / 2,
                         GRID_FRONT - 0.1, GRID_BACK + 0.1)

    seat = box(BOARD_CX - half, BOARD_CX + half, BOARD_CY - half, BOARD_CY + half, GRID_BACK, BOARD_FRONT)
    seat -= box(BOARD_CX - SEAT_OPEN_X / 2, BOARD_CX + SEAT_OPEN_X / 2,
                BOARD_CY - SEAT_OPEN_Y / 2, BOARD_CY + SEAT_OPEN_Y / 2,
                GRID_BACK - 0.1, BOARD_FRONT + 0.1)
    # Relief notch at the bottom of the seat for through-hole USB-C shield legs on the front of the PCB.
    seat -= box(BOARD_CX - USB_SEAT_W / 2, BOARD_CX + USB_SEAT_W / 2,
                BOARD_CY - half - 1.0, BOARD_CY - half + 1.5,
                GRID_BACK - 0.1, BOARD_FRONT + 0.1)
    return block + seat


def board_cradle():
    """Corner locators, rigid bottom corner lips, and upper side posts with 45-deg barbs for pcb_clip."""
    half = BOARD / 2 + BOARD_FIT
    parts = []

    # 1. Four L-shaped corner locators keeping the PCB square in XY.
    loc_z1 = BOARD_BACK + 1.2
    for sx in (-1, 1):
        for sy in (-1, 1):
            x_in = BOARD_CX + sx * half
            y_in = BOARD_CY + sy * half
            x_out = BOARD_CX + sx * (half + LOC_T)
            y_out = BOARD_CY + sy * (half + LOC_T)
            along_x = box(min(x_in - sx * LOC_LEG, x_out), max(x_in - sx * LOC_LEG, x_out),
                          min(y_in, y_out), max(y_in, y_out), WALL, loc_z1)
            along_y = box(min(x_in, x_out), max(x_in, x_out),
                          min(y_in - sy * LOC_LEG, y_out), max(y_in - sy * LOC_LEG, y_out), WALL, loc_z1)
            parts += [along_x, along_y]

    # 2. Two rigid bottom corner pockets (45-deg chamfered undersides, zero flex needed: tilt PCB in).
    lip_z0 = BOARD_BACK + BOT_LIP_GAP
    lip_z1 = lip_z0 + 1.2
    y_bot = BOARD_CY - half
    for sx in (-1, 1):
        # 2.5 mm wide along X at each bottom corner, leaving >19 mm completely clear for the USB-C plug.
        x_a = BOARD_CX + sx * (half - 2.5)
        x_b = BOARD_CX + sx * (half + LOC_T)
        profile = Polygon(
            (y_bot - LOC_T, lip_z0),
            (y_bot, lip_z0),
            (y_bot + BOT_LIP_OVER, lip_z0 + BOT_LIP_OVER),
            (y_bot + BOT_LIP_OVER, lip_z1),
            (y_bot - LOC_T, lip_z1),
            align=None,
        )
        x0, x1 = min(x_a, x_b), max(x_a, x_b)
        lip = Pos(x0, 0, 0) * extrude(Plane.YZ * profile, x1 - x0)
        parts.append(lip)

    # 3. Two sturdy side catch posts near the top of the PCB with outward 45-deg barbs for pcb_clip.
    post_t = 2.0
    post_y0 = CLIP_Y0 - 0.5
    post_y1 = CLIP_Y0 + CLIP_W + 0.5
    for sx in (-1, 1):
        x_in = BOARD_CX + sx * half
        x_out = BOARD_CX + sx * (half + post_t)
        x_barb = BOARD_CX + sx * (half + post_t + CLIP_BARB_OUT)
        # Main vertical post from front wall up to CLIP_POST_Z
        parts.append(box(min(x_in, x_out), max(x_in, x_out), post_y0, post_y1, WALL, CLIP_POST_Z))
        # Outward barb with 45-deg underside ramp (zero overhang)
        if sx > 0:
            pts = [
                (x_out, CLIP_BARB_Z - CLIP_BARB_OUT),
                (x_barb, CLIP_BARB_Z),
                (x_barb, CLIP_POST_Z),
                (x_out, CLIP_POST_Z),
            ]
        else:
            pts = [
                (x_out, CLIP_BARB_Z - CLIP_BARB_OUT),
                (x_out, CLIP_POST_Z),
                (x_barb, CLIP_POST_Z),
                (x_barb, CLIP_BARB_Z),
            ]
        barb = Pos(0, (post_y0 + post_y1) / 2, 0) * extrude(
            Plane.XZ * Polygon(*pts, align=None), (post_y1 - post_y0) / 2, both=True
        )
        parts.append(barb)

    out = parts[0]
    for p in parts[1:]:
        out += p
    return out


def pcb_clip():
    """Flat-printed C-shaped spring clip that snaps over the two upper catch posts and gently preloads
    the top corners of the PCB against the light guide. Flexes along XY extrusion lines."""
    half = BOARD / 2 + BOARD_FIT
    post_out = half + 2.0               # outer face of the catch post (14.75 from BOARD_CX)
    hook_in = post_out + 0.2            # 0.2 mm clearance past post outer face
    barb_tip = post_out + CLIP_BARB_OUT + 0.2
    arm_t = 1.4                         # spring arm thickness
    arm_out = barb_tip + arm_t          # outer X of clip arms (~17.25 from BOARD_CX -> 34.5 total)
    beam_t = 1.4                        # back bridge thickness
    z_top = CLIP_POST_Z + 0.4           # inner face of back bridge (sits 0.4 mm clear of post tops)
    z_back = z_top + beam_t             # backmost Z of clip (~13.0)
    z_ramp_top = CLIP_BARB_Z - 0.15     # catches right under the 45-deg barb with 0.15 mm clearance
    z_ramp_bot = z_ramp_top - CLIP_BARB_OUT  # matches the 45-deg barb ramp angle cleanly
    z_foot = BOARD_BACK - 0.2           # 0.2 mm preload onto the PCB top corners (absorbs tolerance)
    pad_x0, pad_x1 = 6.5, 9.2           # two contact pads near top corners (clear of centre/antenna & locators)

    # 2D profile in XZ (centred on X = BOARD_CX), extruded symmetrically across CLIP_Y0..CLIP_Y0+CLIP_W.
    right_outer = [
        (0.0, z_back),
        (arm_out, z_back),
        (arm_out, z_ramp_bot - 1.2),        # end of spring arm
        (hook_in + 0.6, z_ramp_bot - 1.2),  # lead-in bevel tip
        (hook_in, z_ramp_bot - 0.5),        # inner nose below the barb ramp
        (hook_in, z_ramp_bot),              # 45-deg mating face matching the post barb
        (barb_tip, z_ramp_top),
        (barb_tip, z_top),                  # clears the barb side up to the top bridge
        (pad_x1, z_top),
        (pad_x1, z_foot),                   # right-side corner pressure foot
        (pad_x0, z_foot),
        (pad_x0, z_top),                    # arches over PCB centre (clear of components/antenna)
        (0.0, z_top),
    ]
    left_outer = [(-x, z) for x, z in reversed(right_outer[1:-1])]
    pts = [(BOARD_CX + x, z) for x, z in (right_outer + left_outer)]
    profile = Plane.XZ * Polygon(*pts, align=None)
    return Pos(0, CLIP_Y0 + CLIP_W / 2, 0) * extrude(profile, CLIP_W / 2, both=True)


def wall_mount_ribs():
    """Side bayonet retaining ribs and top seat stops inside the body cavity (45-deg ramps, no supports)."""
    cav_x = W / 2 - WALL
    rib_in = cav_x - WP_TAB_DEPTH
    ramp_z0 = WP_RIB_Z0 - WP_TAB_DEPTH  # 45-degree ramp underneath so it prints support-free
    parts = []

    # Two rib segments per side matching the seated tabs, leaving 6.5 mm open insertion gaps below each.
    rib_spans = [
        (TAB_LOW_Y0 - 0.4, TAB_LOW_Y0 + TAB_H + 0.4),
        (TAB_HIGH_Y0 - 0.4, TAB_HIGH_Y0 + TAB_H + 0.4),
    ]
    for sx in (-1, 1):
        x_wall = sx * cav_x
        x_in = sx * rib_in
        if sx > 0:
            pts = [(x_wall, ramp_z0), (x_wall, WP_RIB_Z1), (x_in, WP_RIB_Z1), (x_in, WP_RIB_Z0)]
        else:
            pts = [(x_wall, ramp_z0), (x_in, WP_RIB_Z0), (x_in, WP_RIB_Z1), (x_wall, WP_RIB_Z1)]
        for y0, y1 in rib_spans:
            rib = Pos(0, (y0 + y1) / 2, 0) * extrude(
                Plane.XZ * Polygon(*pts, align=None), (y1 - y0) / 2, both=True
            )
            parts.append(rib)

        # Solid stop block right above the upper tab (Y = TAB_HIGH_Y0 + TAB_H + 0.25 .. +2.45)
        # so the body rests firmly on top of the wall plate when slid down.
        stop_y0 = TAB_HIGH_Y0 + TAB_H + 0.25
        stop_y1 = stop_y0 + 2.2
        if sx > 0:
            s_pts = [(x_wall, ramp_z0), (x_wall, D), (x_in, D), (x_in, WP_RIB_Z0)]
        else:
            s_pts = [(x_wall, ramp_z0), (x_in, WP_RIB_Z0), (x_in, D), (x_wall, D)]
        stop = Pos(0, (stop_y0 + stop_y1) / 2, 0) * extrude(
            Plane.XZ * Polygon(*s_pts, align=None), (stop_y1 - stop_y0) / 2, both=True
        )
        parts.append(stop)

    out = parts[0]
    for p in parts[1:]:
        out += p
    return out


def button_hole():
    """Circular 16.2 mm front-panel hole + Ø24 mm inner recess thinning the panel to 1.6 mm.
    Prints flat on the build plate: smaller hole at Z=0, wider recess at Z=1.6..2.4 -> zero overhangs."""
    hole = Pos(BUTTON_CX, BUTTON_CY, 0) * Cylinder(BUTTON_HOLE / 2, WALL + 4.0)
    recess = Pos(BUTTON_CX, BUTTON_CY, BUTTON_PANEL + 5.0) * Cylinder(BUTTON_RECESS_D / 2, 10.0)
    return hole + recess


def body():
    outer = rounded_prism(W, H, CORNER_R, 0, D)
    outer = chamfer(outer.edges().group_by(Axis.Z)[0], EDGE_CHAMFER)
    cw, ch, cr = cavity_outline()
    shell = outer - rounded_prism(cw, ch, cr, WALL, D + 1.0)

    # Recessed pocket behind the front bezel for the light guide, plus open display window through the front face.
    half = BOARD / 2 + BOARD_FIT
    shell -= box(BOARD_CX - half, BOARD_CX + half, BOARD_CY - half, BOARD_CY + half, BEZEL_T, WALL + 0.01)
    shell -= rounded_prism(WINDOW_X, WINDOW_Y, WINDOW_R, -1.0, BEZEL_T + 0.5, cx=BOARD_CX, cy=BOARD_CY)

    # Internal board cradle & slide-on wall-mount rails.
    shell += board_cradle()
    shell += wall_mount_ribs()

    # Front-face button cutout & thinning recess.
    shell -= button_hole()

    # Bottom USB-C plug cutout (open to the back edge Z=D -> zero overhangs, doubles as cool-air intake).
    shell -= box(BOARD_CX - USB_SLOT_W / 2, BOARD_CX + USB_SLOT_W / 2,
                 -1.0, WALL + 1.0, USB_SLOT_Z0, D + 1.0)

    # Top-rear passive convection vent slots above the PCB (hidden against the wall, zero overhangs).
    for vx in VENT_XS:
        shell -= box(vx - VENT_W / 2, vx + VENT_W / 2, H - WALL - 1.0, H + 1.0, VENT_Z0, D + 1.0)

    return shell


def wall_plate():
    """Recessed wall-mounting plate (in body coordinates, Z=WP_Z0..D).
    Flat smooth back for 3M Command strips, plus two countersunk holes for 3.5 mm / #6 screws."""
    plate = rounded_prism(WP_W_INNER, WP_Y1 - WP_Y0, 2.0, WP_Z0, D, cx=0.0, cy=(WP_Y0 + WP_Y1) / 2)

    # Four side bayonet tabs that lock behind body's side ribs when the body slides down 6.5 mm.
    tab_x_out = W / 2 - WALL - WP_FIT_X
    for y0 in (TAB_LOW_Y0, TAB_HIGH_Y0):
        plate += box(-tab_x_out, tab_x_out, y0, y0 + TAB_H, WP_Z0, D)

    # Two symmetric countersunk screw holes (countersink opens toward -Z, i.e., UP when printed back-down).
    csk_depth = (SCREW_CSK_D - SCREW_HOLE_D) / 2
    for sx in (-1, 1):
        cx = sx * SCREW_DX
        cy = (WP_Y0 + WP_Y1) / 2
        plate -= Pos(cx, cy, (WP_Z0 + D) / 2) * Cylinder(SCREW_HOLE_D / 2, WP_T + 2.0)
        # 90-deg countersink cone: wide at WP_Z0, narrowing to SCREW_HOLE_D at WP_Z0 + csk_depth
        plate -= Pos(cx, cy, WP_Z0 + csk_depth / 2) * Cone(SCREW_CSK_D / 2, SCREW_HOLE_D / 2, csk_depth)
        plate -= Pos(cx, cy, WP_Z0 - 0.5) * Cylinder(SCREW_CSK_D / 2, 1.0)

    return plate


def main():
    OUT.mkdir(exist_ok=True)
    b = body()
    wp = wall_plate()
    g = light_guide()
    clip = pcb_clip()

    # Print orientations (all Z=0 on build plate, zero supports):
    # - body: front face down (as built)
    # - wall_plate: wall face down (flip 180 deg about X so Z=D sits at Z=0)
    wp_print = Pos(0, 0, D) * Rot(180, 0, 0) * Pos(0, -H, 0) * wp
    # - light_guide: front face down, centred at origin
    g_print = Pos(-BOARD_CX, -BOARD_CY, -GRID_FRONT) * g
    # - pcb_clip: flat on the bed (rotate 90 deg about X so Y width becomes print Z height)
    clip_print = Pos(-BOARD_CX, 0, 0) * Rot(90, 0, 0) * Pos(0, -CLIP_Y0, 0) * clip
    # Shift clip_print so its min Z sits at Z=0
    clip_bb = clip_print.bounding_box()
    clip_print = Pos(0, -clip_bb.center().Y, -clip_bb.min.Z) * clip_print

    # Fit tests (print these first):
    # 1. Display fit test: front skin + pocket + corner locators + catch posts (print in your body white PLA)
    pocket = BOARD / 2 + 5.0
    display_test = b & box(BOARD_CX - pocket, BOARD_CX + pocket,
                           BOARD_CY - pocket, BOARD_CY + pocket, -1.0, CLIP_POST_Z + 1.0)
    display_test = Pos(-BOARD_CX, -BOARD_CY, 0) * display_test

    # 2. Button fit test: flat 28 x 28 x 2.4 mm front panel coupon (prints flat on the bed, won't tip)
    button_test = b & box(BUTTON_CX - 14.0, BUTTON_CX + 14.0,
                          BUTTON_CY - 14.0, BUTTON_CY + 14.0, -1.0, WALL + 1.0)
    button_test = Pos(-BUTTON_CX, -BUTTON_CY, 0) * button_test

    parts = {
        "body": b,
        "wall_plate": wp_print,
        "light_guide": g_print,
        "pcb_clip": clip_print,
        "fit_test_display": display_test,
        "fit_test_button": button_test,
    }
    for name, part in parts.items():
        export_stl(part, OUT / f"{name}.stl", tolerance=0.01, angular_tolerance=0.1)
        export_step(part, OUT / f"{name}.step")
        bb = part.bounding_box()
        print(f"{name:18s}: {bb.size.X:5.1f} x {bb.size.Y:5.1f} x {bb.size.Z:5.1f} mm  "
              f"Z=[{bb.min.Z:.2f}, {bb.max.Z:.2f}]  valid={part.is_valid}")

    # Assembled-coordinate STLs for Blender preview rendering
    export_stl(wp, OUT / "wall_plate_assembled.stl", tolerance=0.01, angular_tolerance=0.1)
    export_stl(g, OUT / "light_guide_assembled.stl", tolerance=0.01, angular_tolerance=0.1)
    export_stl(clip, OUT / "pcb_clip_assembled.stl", tolerance=0.01, angular_tolerance=0.1)
    export_step(Compound([b, wp, g, clip]), OUT / "assembly.step")


if __name__ == "__main__":
    main()
