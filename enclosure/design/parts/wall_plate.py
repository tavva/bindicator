# ABOUTME: Plate that fixes to the wall with a Command strip or two screws; the case slides down onto it.
# ABOUTME: Prints wall face down with no supports.
from nurb import *
from system import D, H, TAB_H, TAB_HIGH_Y0, TAB_LOW_Y0, W, WALL, WP_T, WP_TAB_DEPTH, WP_Z0, rounded_prism, span_box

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

    # Side tabs that lock behind the case's ribs when it slides down.
    tab_x = W / 2 - WALL - side_gap
    for y0 in (TAB_LOW_Y0, TAB_HIGH_Y0):
        plate += span_box(-tab_x, tab_x, y0, y0 + TAB_H, WP_Z0, D)

    # Countersunk screw holes, wide side facing into the case.
    csk_depth = (screw_head - screw_hole) / 2
    for x in (-screw_spacing / 2, screw_spacing / 2):
        plate -= Pos(x, centre_y, (WP_Z0 + D) / 2) * Cylinder(screw_hole / 2, WP_T + 2.0)
        plate -= Pos(x, centre_y, WP_Z0 + csk_depth / 2) * Cone(screw_head / 2, screw_hole / 2, csk_depth)
        plate -= Pos(x, centre_y, WP_Z0 - 0.5) * Cylinder(screw_head / 2, 1.0)

    # Turn it over so the wall face sits on the bed.
    return Pos(0, H, D) * Rot(180, 0, 0) * plate
