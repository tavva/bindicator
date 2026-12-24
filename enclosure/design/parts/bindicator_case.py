# ABOUTME: Bindicator case: open display window on the left, 16 mm push-fit button on the right, USB-C out of the bottom.
# ABOUTME: Prints front face down with no supports; slides onto the wall plate.
from nurb import *
from system import (
    BOARD, BOARD_BACK, BOARD_CX, BOARD_CY, BOARD_FIT, BOARD_FRONT, CLIP_BARB_OUT, CLIP_BARB_Z,
    CLIP_POST_T, CLIP_POST_Z, CLIP_W, CLIP_Y0, CORNER_R, D, H, SNAP_LEN, SNAP_T, SNAP_W,
    SNAP_X, SNAP_Y0, TAB_H, TAB_HIGH_Y0, TAB_LOW_Y0, W, WALL, WP_LOCK_GAP, WP_TAB_DEPTH,
    WP_WING_Z0, WP_Z0, rounded_prism, span_box, xz_prism,
)

HALF = BOARD / 2 + BOARD_FIT

LOC_T = 1.4             # corner locator wall thickness
LOC_LEG = 3.0           # corner locator arm length (leaves 19.5 mm clear for USB-C at the bottom)
BOT_LIP_OVER = 0.7      # bottom corner overhang that captures the tilted-in board
BOT_LIP_GAP = 0.35      # clearance behind the board in the bottom corner pockets
USB_SEAT_W = 10.0       # relief notch behind the front wall for the USB-C socket's through-hole legs
USB_SLOT_Z0 = BOARD_FRONT - 0.6  # clears a max-spec 7 mm USB-C plug while leaving 1.8 mm of front wall

WP_SIDE_GAP = 0.25      # matches wall_plate's default side_gap
WP_RIB_Z_WALL = WP_Z0 - WP_TAB_DEPTH - WP_SIDE_GAP + WP_LOCK_GAP
WP_RIB_Z_IN = WP_RIB_Z_WALL + WP_TAB_DEPTH

VENT_Z0 = D - 6.0          # vents run from here to the wall side, along the top above the board
VENT_W = 4.5


def board_cradle():
    """Corner locators, rigid bottom corner lips, and two barbed posts for the board clip."""
    parts = []

    # Four L-shaped corner locators keep the board square.
    loc_z1 = BOARD_BACK + 1.2
    for sx in (-1, 1):
        for sy in (-1, 1):
            x_in, y_in = BOARD_CX + sx * HALF, BOARD_CY + sy * HALF
            x_out, y_out = x_in + sx * LOC_T, y_in + sy * LOC_T
            parts.append(span_box(x_in - sx * LOC_LEG, x_out, y_in, y_out, WALL, loc_z1))
            parts.append(span_box(x_in, x_out, y_in - sy * LOC_LEG, y_out, WALL, loc_z1))

    # Two rigid bottom corner pockets with 45-degree undersides: the board tilts in, nothing flexes.
    lip_z0 = BOARD_BACK + BOT_LIP_GAP
    lip_z1 = lip_z0 + 1.2
    y_bot = BOARD_CY - HALF
    lip_profile = Plane.YZ * Polygon(
        (y_bot - LOC_T, lip_z0),
        (y_bot, lip_z0),
        (y_bot + BOT_LIP_OVER, lip_z0 + BOT_LIP_OVER),
        (y_bot + BOT_LIP_OVER, lip_z1),
        (y_bot - LOC_T, lip_z1),
        align=None,
    )
    lip_w = 2.5 + LOC_T
    for x0 in (BOARD_CX - HALF - LOC_T, BOARD_CX + HALF - 2.5):
        parts.append(Pos(x0, 0, 0) * extrude(lip_profile, lip_w))

    # Two posts near the top of the board, with outward 45-degree barbs for the clip.
    post_y0, post_y1 = CLIP_Y0 - 0.5, CLIP_Y0 + CLIP_W + 0.5
    for sx in (-1, 1):
        x_in = BOARD_CX + sx * HALF
        x_out = x_in + sx * CLIP_POST_T
        x_barb = x_out + sx * CLIP_BARB_OUT
        parts.append(span_box(x_in, x_out, post_y0, post_y1, WALL, CLIP_POST_Z))
        parts.append(xz_prism([
            (x_out, CLIP_BARB_Z - CLIP_BARB_OUT),
            (x_barb, CLIP_BARB_Z),
            (x_barb, CLIP_POST_Z),
            (x_out, CLIP_POST_Z),
        ], post_y0, post_y1))
    return parts


def wall_mount_ribs():
    """Side 45-degree locking ribs at the back rim that hook behind the wall plate's flared wings, plus top stops."""
    parts = []
    stop_y0 = TAB_HIGH_Y0 + TAB_H + 0.25
    for sx in (-1, 1):
        x_wall = sx * (W / 2 - WALL)
        x_in = x_wall - sx * WP_TAB_DEPTH
        for tab_y0 in (TAB_LOW_Y0, TAB_HIGH_Y0):
            parts.append(xz_prism(
                [(x_wall, WP_RIB_Z_WALL), (x_in, WP_RIB_Z_IN), (x_in, D), (x_wall, D)],
                tab_y0 - 0.4, tab_y0 + TAB_H + 0.4))
        parts.append(xz_prism(
            [(x_wall, WP_WING_Z0 - WP_TAB_DEPTH), (x_in, WP_WING_Z0), (x_in, D), (x_wall, D)],
            stop_y0, stop_y0 + 2.2))
    return parts


def snap_catch_block():
    """Corbelled catch block on the top inner wall that receives the wall plate's snap detent arm."""
    y_top = H - WALL
    y_bot = SNAP_Y0 + SNAP_LEN - 4.5       # 33.0 mm: sturdy lip below the hook pocket
    x_in = SNAP_X + SNAP_T + 0.15          # clears the arm shaft while engaging the hook
    x_out = x_in + 3.4
    z_front = D - SNAP_W
    z_corbel = z_front - (y_top - y_bot)   # 45-degree corbel back to the top inner wall
    profile = Plane.YZ * Polygon(
        (y_top + 0.5, z_corbel),
        (y_top, z_corbel),
        (y_bot, z_front),
        (y_bot, D),
        (y_top + 0.5, D),
        align=None,
    )
    return Pos((x_in + x_out) / 2, 0, 0) * extrude(profile, (x_out - x_in) / 2, both=True)


@part
def bindicator_case(window_width=22.0, window_height=22.4, window_chamfer=1.0, button_x=18.0,
                    button_hole_gap=0.2, button_panel_thickness=2.4, usb_slot_width=14.5,
                    front_chamfer=1.0):
    """The wall-mounted case.

    window_width: inner width of the display opening where the board seats
    window_height: inner height of the display opening where the board seats
    window_chamfer: 45-degree front flare on the display opening for wider viewing angles
    button_x: button centre, distance right of the case centre
    button_hole_gap: extra width in the 16 mm button hole, as printed holes come out small
    button_panel_thickness: front wall thickness around the button (lower to thin an inner recess for snap clips)
    usb_slot_width: width of the cable slot in the bottom edge
    front_chamfer: size of the bevel around the front face
    """
    if button_panel_thickness < 1.0:
        reject("button_panel_thickness must be at least 1.0 mm so the front wall prints cleanly",
               param="button_panel_thickness")
    if button_panel_thickness > WALL:
        reject(f"button_panel_thickness cannot exceed the {WALL:g} mm front wall",
               param="button_panel_thickness")
    if window_chamfer < 0 or window_chamfer > WALL - 0.8:
        reject(f"window_chamfer must be between 0 and {WALL - 0.8:g} mm",
               param="window_chamfer")

    outer = rounded_prism(W, H, CORNER_R, 0, D)
    outer = chamfer(outer.edges().group_by(Axis.Z)[0], front_chamfer)
    shell = outer - rounded_prism(W - 2 * WALL, H - 2 * WALL, CORNER_R - WALL, WALL, D + 1.0)

    # Open display window right through the front wall, flared 45 degrees towards the front for wide viewing angles.
    shell -= rounded_prism(window_width, window_height, 1.0, -1.0, WALL + 0.5, cx=BOARD_CX, cy=BOARD_CY)
    if window_chamfer > 0:
        c = window_chamfer
        front_profile = Pos(BOARD_CX, BOARD_CY, -0.1) * RectangleRounded(
            window_width + 2 * (c + 0.1), window_height + 2 * (c + 0.1), 1.0 + c + 0.1)
        inner_profile = Pos(BOARD_CX, BOARD_CY, c) * RectangleRounded(window_width, window_height, 1.0)
        shell -= loft([front_profile, inner_profile])

    # Internal relief notch along the bottom of the board seat for the USB-C socket's through-hole legs.
    shell -= span_box(BOARD_CX - USB_SEAT_W / 2, BOARD_CX + USB_SEAT_W / 2,
                      BOARD_CY - HALF - 0.1, BOARD_CY - window_height / 2 + 0.1,
                      WALL - 0.8, WALL + 0.1)

    for piece in board_cradle() + wall_mount_ribs() + [snap_catch_block()]:
        shell += piece

    # Cut the relaxed catch pocket for the wall plate's snap detent arm.
    at_case = Plane((SNAP_X, SNAP_Y0, D), x_dir=(0, 1, 0), z_dir=(0, 0, -1))
    _, catch = snap_arm(SNAP_LEN, SNAP_T, SNAP_W, at=at_case, material="pla",
                        often=True, release=True, taper=False, on_this_part=False)
    shell -= catch

    # Hole for the 16 mm push-fit button (plus an optional inner recess if its clips want a thinner panel).
    button_hole = measured("button_mounting_hole") + button_hole_gap
    shell -= Pos(-button_x, H / 2, 0) * Cylinder(button_hole / 2, WALL + 4.0)
    if button_panel_thickness < WALL:
        recess_d = max(button_hole + 6.0, 24.0)
        recess_h = WALL - button_panel_thickness + 2.0
        shell -= Pos(-button_x, H / 2, button_panel_thickness + recess_h / 2) * Cylinder(recess_d / 2, recess_h)

    # USB-C slot (open to the wall side) plus a shallow inside relief channel so a 7 mm plug clears the front wall.
    shell -= span_box(BOARD_CX - usb_slot_width / 2, BOARD_CX + usb_slot_width / 2,
                      -1.0, WALL + 1.0, USB_SLOT_Z0, D + 1.0)
    shell -= span_box(BOARD_CX - usb_slot_width / 2, BOARD_CX + usb_slot_width / 2,
                      -1.0, BOARD_CY - HALF + 0.1, USB_SLOT_Z0, WALL + 0.1)

    # Three vents at the top, hidden against the wall.
    for vent_x in (BOARD_CX - 7.0, BOARD_CX, BOARD_CX + 7.0):
        shell -= span_box(vent_x - VENT_W / 2, vent_x + VENT_W / 2, H - WALL - 1.0, H + 1.0, VENT_Z0, D + 1.0)
    return shell
