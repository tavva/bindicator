# ABOUTME: Plate that fixes to the wall with a Command strip or two screws; the case slides down and clicks onto it.
# ABOUTME: Prints wall face down with no supports; 45-degree flared wings lock behind the case's ribs.
from nurb import *
from system import (
    D, H, SNAP_LEN, SNAP_T, SNAP_W, SNAP_X, SNAP_Y0, TAB_H, TAB_HIGH_Y0, TAB_LOW_Y0,
    W, WALL, WP_T, WP_TAB_DEPTH, WP_WING_Z0, WP_Z0, rounded_prism, span_box, xz_prism,
)

PLATE_Y0, PLATE_Y1 = 12.5, 31.5     # 19 mm tall: fits a 16 mm Command strip laid horizontally


@part
def wall_plate(side_gap=0.25, screw_spacing=36.0, screw_hole=3.8, screw_head=7.4):
    """The plate that stays on the wall.

    side_gap: sliding gap between the plate and the case on each side
    screw_spacing: distance between the two screw holes
    screw_hole: diameter of the screw holes
    screw_head: diameter of the countersink for the screw heads
    """
    centre_y = (PLATE_Y0 + PLATE_Y1) / 2
    plate_w = W - 2 * WALL - 2 * WP_TAB_DEPTH - 2 * side_gap
    plate = rounded_prism(plate_w, PLATE_Y1 - PLATE_Y0, 2.0, WP_Z0, D, cy=centre_y)

    # Four 45-degree flared wings that sit in front of the case's ribs once slid down,
    # locking the case against being pulled forward off the wall.
    z_flare_top = WP_Z0 - WP_TAB_DEPTH
    for sx in (-1, 1):
        x_base = sx * (plate_w / 2)
        x_tip = sx * (W / 2 - WALL - side_gap)
        x_stem = sx * (plate_w / 2 - 2.6)
        wing_pts = [
            (x_stem, D),
            (x_base, D),
            (x_base, WP_Z0),
            (x_tip, z_flare_top),
            (x_tip, WP_WING_Z0),
            (x_stem, WP_WING_Z0),
        ]
        for y0 in (TAB_LOW_Y0, TAB_HIGH_Y0):
            plate += xz_prism(wing_pts, y0, y0 + TAB_H)

    # Countersunk screw holes, wide side facing into the case.
    csk_depth = (screw_head - screw_hole) / 2
    for x in (-screw_spacing / 2, screw_spacing / 2):
        plate -= Pos(x, centre_y, (WP_Z0 + D) / 2) * Cylinder(screw_hole / 2, WP_T + 2.0)
        plate -= Pos(x, centre_y, WP_Z0 + csk_depth / 2) * Cone(screw_head / 2, screw_hole / 2, csk_depth)
        plate -= Pos(x, centre_y, WP_Z0 - 0.5) * Cylinder(screw_head / 2, 1.0)

    # Turn it over so the wall face sits on the bed (Z=0 is wall, +Z builds into the case).
    plate = Pos(0, H, D) * Rot(180, 0, 0) * plate

    # Cantilever snap detent in the bed plane (flexes along continuous strands, clear of the Command strip).
    snap_yp0 = H - SNAP_Y0
    # Cut flex clearance slots either side of the arm where it passes through the upper half of the plate.
    plate -= span_box(SNAP_X - 1.8, SNAP_X + SNAP_T + 1.4, H - PLATE_Y1 - 1.0, snap_yp0, -1.0, SNAP_W + 1.0)
    # Full-height root pad so the 5 mm tall snap arm is grounded cleanly into the plate.
    plate += span_box(SNAP_X - 1.3, SNAP_X + SNAP_T + 1.2, snap_yp0, snap_yp0 + 3.5, 0.0, SNAP_W)
    at_plate = Plane((SNAP_X, snap_yp0, 0.0), x_dir=(0, -1, 0), z_dir=(0, 0, 1))
    arm, _ = snap_arm(SNAP_LEN, SNAP_T, SNAP_W, at=at_plate, material="pla",
                      often=True, release=True, taper=False)
    plate += arm
    return plate
