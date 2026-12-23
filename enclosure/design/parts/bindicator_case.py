# ABOUTME: Bindicator case: display window on the left, 16 mm push-fit button on the right, USB-C out of the bottom.
# ABOUTME: Prints front face down with no supports; slides onto the wall plate.
from nurb import *
from system import (
    BEZEL_T, BOARD, BOARD_BACK, BOARD_CX, BOARD_CY, BOARD_FIT, CLIP_BARB_OUT, CLIP_BARB_Z,
    CLIP_POST_T, CLIP_POST_Z, CLIP_W, CLIP_Y0, CORNER_R, D, H, TAB_H, TAB_HIGH_Y0, TAB_LOW_Y0,
    W, WALL, WP_TAB_DEPTH, WP_Z0, rounded_prism, span_box, xz_prism,
)

HALF = BOARD / 2 + BOARD_FIT

LOC_T = 1.4             # corner locator wall thickness
LOC_LEG = 3.0           # corner locator arm length (leaves 19.5 mm clear for USB-C at the bottom)
BOT_LIP_OVER = 0.7      # bottom corner overhang that captures the tilted-in board
BOT_LIP_GAP = 0.35      # clearance behind the board in the bottom corner pockets
USB_SLOT_Z0 = 5.0       # slot starts ahead of the board's front so the plug clears; open to the wall side

WP_CLEAR_Z = 0.35       # sliding clearance between the ribs and the wall plate
WP_RIB_Z1 = WP_Z0 - WP_CLEAR_Z
WP_RIB_Z0 = WP_RIB_Z1 - 2.6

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
    """Side ribs the wall plate's tabs lock behind, and the stops the case rests on."""
    parts = []
    ramp_z0 = WP_RIB_Z0 - WP_TAB_DEPTH  # 45-degree ramp under each rib
    stop_y0 = TAB_HIGH_Y0 + TAB_H + 0.25
    for sx in (-1, 1):
        x_wall = sx * (W / 2 - WALL)
        x_in = x_wall - sx * WP_TAB_DEPTH
        for tab_y0 in (TAB_LOW_Y0, TAB_HIGH_Y0):
            parts.append(xz_prism(
                [(x_wall, ramp_z0), (x_wall, WP_RIB_Z1), (x_in, WP_RIB_Z1), (x_in, WP_RIB_Z0)],
                tab_y0 - 0.4, tab_y0 + TAB_H + 0.4))
        parts.append(xz_prism(
            [(x_wall, ramp_z0), (x_wall, D), (x_in, D), (x_in, WP_RIB_Z0)],
            stop_y0, stop_y0 + 2.2))
    return parts


@part
def bindicator_case(window_width=21.6, window_height=22.4, button_x=18.0, button_hole_gap=0.4,
                    button_panel_thickness=2.4, usb_slot_width=14.5, front_chamfer=1.0):
    """The wall-mounted case.

    window_width: width of the display opening
    window_height: height of the display opening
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

    outer = rounded_prism(W, H, CORNER_R, 0, D)
    outer = chamfer(outer.edges().group_by(Axis.Z)[0], front_chamfer)
    shell = outer - rounded_prism(W - 2 * WALL, H - 2 * WALL, CORNER_R - WALL, WALL, D + 1.0)

    # Pocket behind the front rim for the light guide, and the open display window.
    shell -= span_box(BOARD_CX - HALF, BOARD_CX + HALF, BOARD_CY - HALF, BOARD_CY + HALF, BEZEL_T, WALL + 0.01)
    shell -= rounded_prism(window_width, window_height, 1.0, -1.0, BEZEL_T + 0.5, cx=BOARD_CX, cy=BOARD_CY)

    for piece in board_cradle() + wall_mount_ribs():
        shell += piece

    # Hole for the 16 mm push-fit button (plus an optional inner recess if its clips want a thinner panel).
    button_hole = measured("button_mounting_hole") + button_hole_gap
    shell -= Pos(-button_x, H / 2, 0) * Cylinder(button_hole / 2, WALL + 4.0)
    if button_panel_thickness < WALL:
        recess_d = max(button_hole + 6.0, 24.0)
        recess_h = WALL - button_panel_thickness + 2.0
        shell -= Pos(-button_x, H / 2, button_panel_thickness + recess_h / 2) * Cylinder(recess_d / 2, recess_h)

    # USB-C slot, open to the wall side.
    shell -= span_box(BOARD_CX - usb_slot_width / 2, BOARD_CX + usb_slot_width / 2,
                      -1.0, WALL + 1.0, USB_SLOT_Z0, D + 1.0)

    # Three vents at the top, hidden against the wall.
    for vent_x in (BOARD_CX - 7.0, BOARD_CX, BOARD_CX + 7.0):
        shell -= span_box(vent_x - VENT_W / 2, vent_x + VENT_W / 2, H - WALL - 1.0, H + 1.0, VENT_Z0, D + 1.0)
    return shell
