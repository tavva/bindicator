# ABOUTME: Spring clip that snaps over the case's two posts and holds the top of the display board in place.
# ABOUTME: Prints flat, so its arms bend along the printed lines instead of across the layers.
from nurb import *
from system import (
    BOARD, BOARD_BACK, BOARD_FIT, CLIP_BARB_OUT, CLIP_BARB_Z, CLIP_POST_T, CLIP_POST_Z, CLIP_W, xz_prism,
)


@part
def board_clip(arm_thickness=1.4, bridge_thickness=1.4, board_squeeze=0.2):
    """The clip behind the display board.

    arm_thickness: thickness of the two arms that flex over the posts
    bridge_thickness: thickness of the bar joining the arms
    board_squeeze: how hard the clip's feet press on the board
    """
    post_out = BOARD / 2 + BOARD_FIT + CLIP_POST_T
    hook_in = post_out + 0.2
    barb_tip = post_out + CLIP_BARB_OUT + 0.2
    arm_out = barb_tip + arm_thickness
    z_top = CLIP_POST_Z + 0.4                   # inner face of the bridge, just clear of the posts
    z_back = z_top + bridge_thickness
    z_ramp_top = CLIP_BARB_Z - 0.15             # hooks just under the posts' barbs
    z_ramp_bot = z_ramp_top - CLIP_BARB_OUT
    z_foot = BOARD_BACK - board_squeeze
    foot_x0, foot_x1 = 6.5, 9.2                 # feet sit near the corners, clear of the antenna

    right = [
        (0.0, z_back),
        (arm_out, z_back),
        (arm_out, z_ramp_bot - 1.2),
        (hook_in + 0.6, z_ramp_bot - 1.2),
        (hook_in, z_ramp_bot - 0.5),
        (hook_in, z_ramp_bot),
        (barb_tip, z_ramp_top),
        (barb_tip, z_top),
        (foot_x1, z_top),
        (foot_x1, z_foot),
        (foot_x0, z_foot),
        (foot_x0, z_top),
        (0.0, z_top),
    ]
    left = [(-x, z) for x, z in reversed(right[1:-1])]
    clip = Rot(90, 0, 0) * xz_prism(right + left, 0.0, CLIP_W)
    return Pos(0, -clip.bounding_box().center().Y, 0) * clip
